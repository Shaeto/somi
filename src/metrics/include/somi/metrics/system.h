#ifndef NSSOMI_METRICS_SYSTEM_H
#define NSSOMI_METRICS_SYSTEM_H

#include <fstream>
#include <string_view>

namespace somi
{

namespace metrics
{

class System
{
public:
    System() noexcept;

    ~System() noexcept;

    // Запрещаем копирование, так как класс владеет файловыми потоками
    System(const System&) = delete;
    System& operator=(const System&) = delete;

    // Получение текущей памяти процесса
    [[nodiscard]] std::pair<size_t, size_t> get_memory_usage() noexcept;

    // Глобальная общая нагрузка на всю систему
    [[nodiscard]] double get_cpu_load() noexcept;

    // Метод получения нагрузки, создаваемой ТОЛЬКО этим процессом
    [[nodiscard]] double get_process_cpu_load() noexcept;

private:
    struct CpuTime
    {
        size_t user = 0;
        size_t nice = 0;
        size_t system = 0;
        size_t idle = 0;

        [[nodiscard]] size_t total() const noexcept
        {
            return user + nice + system + idle;
        }
    };

    size_t num_cores_ = 1;
    size_t page_size_ = 4096;

    int statm_fd_ = -1;
    int stat_fd_ = -1;
    int process_stat_fd_ = -1;

    CpuTime last_global_cpu_;
    size_t last_system_total_ = 0;
    size_t last_process_time_ = 0;

    // Вспомогательный метод для чтения первой строки /proc/stat
    [[nodiscard]] CpuTime read_raw_global_cpu_time() noexcept;

    // Вспомогательный метод для чтения тиков процесса из /proc/self/stat
    [[nodiscard]] size_t read_raw_process_time() noexcept;

    std::string_view parse_next_num(std::string_view sv, size_t& value) const noexcept;
};

}  // namespace metrics
}  // namespace somi

#endif
