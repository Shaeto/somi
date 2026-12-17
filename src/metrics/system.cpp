#include <somi/metrics/system.h>

#include <string>
#include <charconv>
#include <thread>
#include <chrono>
#include <unistd.h>
#include <fcntl.h>

namespace somi
{

namespace metrics
{

System::System() noexcept
{
    // Кэшируем размер страницы памяти (обычно 4096 байт)
    long page_size = sysconf(_SC_PAGESIZE);
    page_size_ = (page_size <= 0) ? 4096U : static_cast<size_t>(page_size);

    // Открываем файловые дескрипторы в режиме "только чтение"
    statm_fd_ = open("/proc/self/statm", O_RDONLY | O_CLOEXEC);
    stat_fd_ = open("/proc/stat", O_RDONLY | O_CLOEXEC);
    process_stat_fd_ = open("/proc/self/stat", O_RDONLY | O_CLOEXEC);

    // Инициализируем начальные точки отсчета для обоих методов CPU
    last_global_cpu_ = read_raw_global_cpu_time();
    last_system_total_ = last_global_cpu_.total();
    last_process_time_ = read_raw_process_time();
}

System::~System() noexcept
{
    if (statm_fd_ != -1)
        ::close(statm_fd_);
    if (stat_fd_ != -1)
        ::close(stat_fd_);
    if (process_stat_fd_ != -1)
        ::close(process_stat_fd_);
}

[[nodiscard]] std::pair<size_t, size_t> System::get_memory_usage() noexcept
{
    if (statm_fd_ == -1)
        return { 0, 0 };

    char buffer[128];
    // pread читает данные строго с позиции 0, не сдвигая внутренний указатель дескриптора
    ssize_t bytes_read = pread(statm_fd_, buffer, sizeof(buffer) - 1, 0);
    if (bytes_read <= 0)
        return { 0, 0 };

    buffer[bytes_read] = '\0';  // Гарантируем null-terminated строку для string_view
    std::string_view sv(buffer, static_cast<size_t>(bytes_read));

    size_t size_pages = 0;
    size_t resident_pages = 0;

    if (auto pos1 = sv.find(' '); pos1 != std::string_view::npos)
    {
        std::from_chars(sv.data(), sv.data() + pos1, size_pages);

        auto sub_sv = sv.substr(pos1 + 1);
        if (auto pos2 = sub_sv.find(' '); pos2 != std::string_view::npos)
        {
            std::from_chars(sub_sv.data(), sub_sv.data() + pos2, resident_pages);
        }
    }

    return { size_pages * page_size_, resident_pages * page_size_ };
}

[[nodiscard]] double System::get_cpu_load() noexcept
{
    CpuTime current_global_cpu = read_raw_global_cpu_time();

    size_t total_diff = current_global_cpu.total() - last_global_cpu_.total();
    if (total_diff == 0)
        return 0.0;

    size_t idle_diff = current_global_cpu.idle - last_global_cpu_.idle;
    size_t active_diff = total_diff - idle_diff;

    double load_percent = (static_cast<double>(active_diff) / static_cast<double>(total_diff)) * 100.0;

    last_global_cpu_ = current_global_cpu;
    return load_percent;
}

[[nodiscard]] double System::get_process_cpu_load() noexcept
{
    // Для точности синхронизируем глобальное системное время с /proc/stat
    CpuTime current_global_cpu = read_raw_global_cpu_time();
    size_t current_system_total = current_global_cpu.total();
    size_t current_process_time = read_raw_process_time();

    size_t system_diff = current_system_total - last_system_total_;
    if (system_diff == 0)
        return 0.0;

    size_t process_diff = current_process_time - last_process_time_;

    // Возвращает шкалу htop (100% = полная загрузка 1 ядра, 400% = 4 ядра на максимум)
    double load_percent
        = (static_cast<double>(process_diff) / static_cast<double>(system_diff)) * 100.0 * static_cast<double>(num_cores_);

    // Обновляем базовые точки
    last_system_total_ = current_system_total;
    last_process_time_ = current_process_time;

    // Попутно обновляем точку для глобального метода, чтобы они не ломали метрики друг другу
    last_global_cpu_ = current_global_cpu;

    return load_percent;
}

[[nodiscard]] System::CpuTime System::read_raw_global_cpu_time() noexcept
{
    if (stat_fd_ == -1)
        return {};

    char buffer[1024];
    ssize_t bytes_read = pread(stat_fd_, buffer, sizeof(buffer) - 1, 0);
    if (bytes_read <= 0)
        return {};

    buffer[bytes_read] = '\0';
    std::string_view sv(buffer, static_cast<size_t>(bytes_read));

    if (auto eol = sv.find('\n'); eol != std::string_view::npos)
    {
        sv = sv.substr(0, eol);
    }

    if (!sv.starts_with("cpu "))
        return {};
    sv.remove_prefix(4);

    CpuTime t;
    sv = parse_next_num(sv, t.user);
    sv = parse_next_num(sv, t.nice);
    sv = parse_next_num(sv, t.system);
    sv = parse_next_num(sv, t.idle);

    return t;
}

[[nodiscard]] size_t System::read_raw_process_time() noexcept
{
    if (process_stat_fd_ == -1)
        return 0;

    char buffer[1024];
    ssize_t bytes_read = pread(process_stat_fd_, buffer, sizeof(buffer) - 1, 0);
    if (bytes_read <= 0)
        return 0;

    buffer[bytes_read] = '\0';
    std::string_view sv(buffer, static_cast<size_t>(bytes_read));

    auto last_paren = sv.rfind(')');
    if (last_paren == std::string_view::npos)
        return 0;
    sv = sv.substr(last_paren + 1);

    for (int i = 0; i < 11; ++i)
    {
        while (!sv.empty() && sv.front() == ' ')
            sv.remove_prefix(1);
        auto space = sv.find(' ');
        if (space == std::string_view::npos)
            return 0;
        sv = sv.substr(space);
    }

    size_t utime = 0;
    size_t stime = 0;

    sv = parse_next_num(sv, utime);
    sv = parse_next_num(sv, stime);

    return utime + stime;
}

std::string_view System::parse_next_num(std::string_view sv, size_t& value) const noexcept
{
    while (!sv.empty() && sv.front() == ' ')
    {
        sv.remove_prefix(1);
    }
    if (sv.empty())
        return sv;

    auto space_pos = sv.find(' ');
    std::string_view num_sv = (space_pos == std::string_view::npos) ? sv : sv.substr(0, space_pos);

    std::from_chars(num_sv.data(), num_sv.data() + num_sv.size(), value);

    if (space_pos == std::string_view::npos)
        return {};
    return sv.substr(space_pos);
}

}  // namespace metrics
}  // namespace somi
