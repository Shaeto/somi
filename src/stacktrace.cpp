#include <somi/config.h>
#include <somi/vendor.h>
#include <somi/utils/utils.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <tuple>

#include <dlfcn.h>
#include <elf.h>
#include <execinfo.h>
#include <fcntl.h>
#include <link.h>
#include <pthread.h>
#include <signal.h>
#include <unistd.h>

void show_backtrace(void);

namespace
{

constexpr size_t kMaxStackFrames = 256;
constexpr size_t kInitLineBufSize = 128;

struct FileMatch
{
    const char* file = nullptr;
    void* address = nullptr;
    void* base = nullptr;
};

int find_matching_file(struct dl_phdr_info* info, [[maybe_unused]] size_t size, void* data)
{
    auto* match = reinterpret_cast<FileMatch*>(data);
    const ElfW(Addr) load_base = info->dlpi_addr;
    const ElfW(Phdr)* phdr = info->dlpi_phdr;

    for (long n = info->dlpi_phnum; --n >= 0; ++phdr)
    {
        if (phdr->p_type == PT_LOAD)
        {
            const std::uintptr_t seg_start = phdr->p_vaddr + load_base;
            const std::uintptr_t seg_end = seg_start + phdr->p_memsz;
            const auto target = reinterpret_cast<std::uintptr_t>(match->address);
            if (target >= seg_start && target < seg_end)
            {
                match->file = info->dlpi_name;
                match->base = reinterpret_cast<void*>(info->dlpi_addr);
                break;
            }
        }
    }
    return 0;
}

char* read_line(FILE* fp)
{
    size_t buf_size = kInitLineBufSize;
    auto* buf = reinterpret_cast<char*>(calloc(buf_size, sizeof(char)));
    if (buf == nullptr)
        return nullptr;

    size_t tail_size = buf_size;
    char* tail = buf;

    while (!feof(fp))
    {
        if (fgets(tail, static_cast<int>(tail_size), fp) == nullptr)
        {
            if (tail == buf)
            {
                free(buf);
                return nullptr;
            }
            break;
        }

        const size_t tlen = strlen(tail);
        if (tlen > 0 && tail[tlen - 1] == '\n')
            break;

        tail_size = buf_size + 1;
        buf_size *= 2;
        auto* new_buf = reinterpret_cast<char*>(realloc(buf, buf_size * sizeof(char)));
        if (new_buf == nullptr)
        {
            free(buf);
            return nullptr;
        }
        buf = new_buf;
        tail = buf + buf_size - tail_size;
    }

    size_t len = strlen(buf);
    if (len > 0 && buf[len - 1] == '\n')
        buf[--len] = '\0';
    if (len > 0 && buf[len - 1] == '\r')
        buf[--len] = '\0';

    return buf;
}

char* read_line_from_file(const char* filename, unsigned int line_number)
{
    if (filename == nullptr || *filename == '\0' || line_number == 0)
        return nullptr;

    FILE* in = fopen(filename, "r");
    if (in == nullptr)
        return nullptr;

    unsigned int current_line = 0;
    char* line = nullptr;
    while (current_line < line_number)
    {
        free(line);
        ++current_line;
        line = read_line(in);
        if (line == nullptr)
        {
            fclose(in);
            return nullptr;
        }
    }

    fclose(in);
    return line;
}

void format_fallback_frame(void* raw_addr, const char* module_path, char* out, size_t out_size)
{
    const auto pc = static_cast<unsigned long long>(reinterpret_cast<std::uintptr_t>(raw_addr));
    Dl_info dl_info{};
    if (dladdr(raw_addr, &dl_info) != 0 && dl_info.dli_sname != nullptr)
    {
        const auto sym_addr = reinterpret_cast<std::uintptr_t>(dl_info.dli_saddr);
        const auto cur_addr = reinterpret_cast<std::uintptr_t>(raw_addr);
        const auto offset = (cur_addr >= sym_addr) ? static_cast<unsigned long long>(cur_addr - sym_addr) : 0ULL;
        const char* fname = (dl_info.dli_fname != nullptr && dl_info.dli_fname[0] != '\0')
            ? dl_info.dli_fname
            : ((module_path != nullptr && module_path[0] != '\0') ? module_path : "??");

        snprintf(out, out_size, "  [0x%llx] %s (+0x%llx) in %s", pc, dl_info.dli_sname, offset, fname);
    }
    else if (module_path != nullptr && module_path[0] != '\0')
    {
        snprintf(out, out_size, "  [0x%llx] \?\?() in %s", pc, module_path);
    }
    else
    {
        snprintf(out, out_size, "  [0x%llx] \?\?() \?\?:0", pc);
    }
}

char** somi_backtrace_symbols(void* const* buffer, int size)
{
    if (size <= 0)
        return nullptr;

    const auto count = static_cast<size_t>(size);
    auto* matches = reinterpret_cast<FileMatch*>(calloc(count, sizeof(FileMatch)));
    auto* rel_addrs = reinterpret_cast<std::uintptr_t*>(calloc(count, sizeof(std::uintptr_t)));
    auto* is_main_exe = reinterpret_cast<bool*>(calloc(count, sizeof(bool)));
    auto** frame_strings = reinterpret_cast<char**>(calloc(count, sizeof(char*)));

    if (matches == nullptr || rel_addrs == nullptr || is_main_exe == nullptr || frame_strings == nullptr)
    {
        free(matches);
        free(rel_addrs);
        free(is_main_exe);
        free(frame_strings);
        return nullptr;
    }

    size_t main_exe_frames = 0;
    for (size_t i = 0; i < count; ++i)
    {
        matches[i].address = buffer[i];
        dl_iterate_phdr(find_matching_file, &matches[i]);

        const auto pc = reinterpret_cast<std::uintptr_t>(buffer[i]);
        const auto base = reinterpret_cast<std::uintptr_t>(matches[i].base);
        rel_addrs[i] = (pc >= base) ? (pc - base) : pc;

        if (matches[i].file == nullptr || matches[i].file[0] == '\0')
        {
            is_main_exe[i] = true;
            ++main_exe_frames;
        }
    }

    if (main_exe_frames > 0)
    {
        char exe_path[1024] = { 0 };
        const ssize_t exe_len = readlink("/proc/self/exe", exe_path, sizeof(exe_path) - 1);
        if (exe_len > 0)
        {
            exe_path[exe_len] = '\0';
            const size_t cmd_cap = 128 + static_cast<size_t>(exe_len) + main_exe_frames * 24;
            auto* cmd = reinterpret_cast<char*>(malloc(cmd_cap));
            if (cmd != nullptr)
            {
                int pos = snprintf(cmd, cmd_cap, "addr2line -f -C -e \"%s\"", exe_path);
                for (size_t i = 0; i < count && pos > 0 && static_cast<size_t>(pos) < cmd_cap; ++i)
                {
                    if (is_main_exe[i])
                    {
                        pos += snprintf(cmd + pos,
                            cmd_cap - static_cast<size_t>(pos),
                            " 0x%llx",
                            static_cast<unsigned long long>(rel_addrs[i]));
                    }
                }

                if (pos > 0 && static_cast<size_t>(pos) + 16 < cmd_cap)
                {
                    snprintf(cmd + pos, cmd_cap - static_cast<size_t>(pos), " 2>/dev/null");

                    FILE* pipe = popen(cmd, "r");
                    if (pipe != nullptr)
                    {
                        for (size_t i = 0; i < count; ++i)
                        {
                            if (!is_main_exe[i])
                                continue;

                            char* func_name = read_line(pipe);
                            char* file_line = read_line(pipe);

                            if (func_name != nullptr && file_line != nullptr
                                && !(strcmp(func_name, "??") == 0 && strncmp(file_line, "??:", 3) == 0))
                            {
                                unsigned int line_num = 0;
                                char* colon = strrchr(file_line, ':');
                                if (colon != nullptr)
                                {
                                    *colon = '\0';
                                    line_num = static_cast<unsigned int>(strtoul(colon + 1, nullptr, 10));
                                }

                                char* src_line = (line_num > 0) ? read_line_from_file(file_line, line_num) : nullptr;
                                const size_t out_len = strlen(file_line) + strlen(func_name)
                                    + (src_line != nullptr ? strlen(src_line) : 0) + 128;

                                auto* formatted = reinterpret_cast<char*>(malloc(out_len));
                                if (formatted != nullptr)
                                {
                                    if (src_line != nullptr)
                                    {
                                        snprintf(formatted,
                                            out_len,
                                            "  File \"%s\", line %u, in %s\n    %s",
                                            file_line,
                                            line_num,
                                            func_name,
                                            src_line);
                                    }
                                    else
                                    {
                                        snprintf(formatted,
                                            out_len,
                                            "  File \"%s\", line %u, in %s",
                                            file_line,
                                            line_num,
                                            func_name);
                                    }
                                    frame_strings[i] = formatted;
                                }

                                free(src_line);
                            }

                            free(func_name);
                            free(file_line);
                        }
                        pclose(pipe);
                    }
                }
                free(cmd);
            }
        }
    }

    size_t total_chars = 0;
    for (size_t i = 0; i < count; ++i)
    {
        if (frame_strings[i] == nullptr)
        {
            auto* fallback = reinterpret_cast<char*>(malloc(512));
            if (fallback != nullptr)
            {
                format_fallback_frame(buffer[i], matches[i].file, fallback, 512);
                frame_strings[i] = fallback;
            }
        }
        total_chars += (frame_strings[i] != nullptr) ? (strlen(frame_strings[i]) + 1) : 1;
    }

    auto** result = reinterpret_cast<char**>(malloc(count * sizeof(char*) + total_chars));
    if (result != nullptr)
    {
        char* dst = reinterpret_cast<char*>(result + count);
        for (size_t i = 0; i < count; ++i)
        {
            if (frame_strings[i] != nullptr)
            {
                const size_t slen = strlen(frame_strings[i]) + 1;
                memcpy(dst, frame_strings[i], slen);
                result[i] = dst;
                dst += slen;
            }
            else
            {
                result[i] = dst;
                *dst++ = '\0';
            }
        }
    }

    for (size_t i = 0; i < count; ++i)
        free(frame_strings[i]);

    free(frame_strings);
    free(is_main_exe);
    free(rel_addrs);
    free(matches);

    return result;
}

int exit_is_normal = 0;

void handle_fatal_signal(int sig_num, const char* message)
{
    signal(sig_num, SIG_DFL);

    printf("\n%s Printing stacktrace:\n\n", message);
    show_backtrace();
    printf("\nDone. Exiting the program.\n");

    kill(getpid(), sig_num);
    abort();
}

void _segfault_callback_print_stack([[maybe_unused]] int sig_num)
{
    handle_fatal_signal(SIGSEGV, "Segfault caught.");
}

void _abort_callback_print_stack([[maybe_unused]] int sig_num)
{
    handle_fatal_signal(SIGABRT, "Abort caught.");
}

void _ill_callback_print_stack([[maybe_unused]] int sig_num)
{
    handle_fatal_signal(SIGILL, "Illegal instruction.");
}

void _fpe_callback_print_stack([[maybe_unused]] int sig_num)
{
    handle_fatal_signal(SIGFPE, "Floating-Point arithmetic Exception.");
}

void exithandler()
{
    if (!exit_is_normal)
    {
        printf("\nApplication is exiting. Printing stacktrace:\n\n");
        show_backtrace();
        printf("\nDone.\n");
    }
}

}  // namespace

void show_backtrace(void)
{
    alarm(5);

    void* array[kMaxStackFrames];
    char str[512];

    const int fd = open("/var/log/" VENDOR_SPECIFIC_PATH "/backtrace.log",
        O_APPEND | O_CREAT | O_WRONLY,
        S_IWUSR | S_IRUSR | S_IWGRP | S_IRGRP);
    if (fd < 0)
        return;

    const int size = backtrace(array, static_cast<int>(kMaxStackFrames));

    char tm_buf[64];
    {
        const uint64_t good_now = getTimeMilliseconds();
        const auto now = static_cast<time_t>(good_now / 1000);
        const auto short_now = static_cast<unsigned int>(good_now % 1000);

        struct tm t
        {
        };
#ifdef _MSC_VER
        localtime_s(&t, &now);
#else
        localtime_r(&now, &t);
#endif
        const int printed = snprintf(tm_buf,
            sizeof(tm_buf),
            "%04d-%02d-%02d %02d:%02d:%02d.%03u",
            t.tm_year + 1900,
            t.tm_mon + 1,
            t.tm_mday,
            t.tm_hour,
            t.tm_min,
            t.tm_sec,
            short_now);
        if (printed < 0)
            strncpy(tm_buf, "1970-01-01 00:00:00.000", sizeof(tm_buf) - 1);
    }

    std::ignore = write(fd, tm_buf, strlen(tm_buf));

    snprintf(str, sizeof(str), ", Level: ERROR, Simple backtrace:\n");
    std::ignore = write(fd, str, strlen(str));

    backtrace_symbols_fd(array, size, fd);
    std::ignore = write(fd, "\n", 1);

    char** strings = somi_backtrace_symbols(array, size);
    if (strings != nullptr)
    {
        snprintf(str,
            sizeof(str),
            "%s, Level: ERROR, Exception. Process: %d, pthread: %p\n",
            tm_buf,
            getpid(),
            reinterpret_cast<void*>(pthread_self()));
        std::ignore = write(fd, str, strlen(str));

        snprintf(str, sizeof(str), "Traceback (most recent call last): %" SIZE_T_FMT "\n", static_cast<size_t>(size));
        std::ignore = write(fd, str, strlen(str));

        for (size_t i = 0; i < static_cast<size_t>(size); ++i)
        {
            const char* frame = strings[static_cast<size_t>(size) - i - 1];
            std::ignore = write(fd, frame, strlen(frame));
            std::ignore = write(fd, "\n", 1);
        }

        free(strings);
    }

    close(fd);
}

void print_stack_on_segfault()
{
    signal(SIGSEGV, _segfault_callback_print_stack);
    signal(SIGABRT, _abort_callback_print_stack);
    signal(SIGILL, _ill_callback_print_stack);
    signal(SIGFPE, _fpe_callback_print_stack);
    atexit(exithandler);
}

void app_normal_exit()
{
    exit_is_normal = 1;
}
