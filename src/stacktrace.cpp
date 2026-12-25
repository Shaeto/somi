/*
  A hacky replacement for backtrace_symbols in glibc

  backtrace_symbols in glibc looks up symbols using dladdr which is limited in
  the symbols that it sees. libbacktracesymbols opens the executable and shared
  libraries using libbfd and will look up backtrace information using the symbol
  table and the dwarf line information.

  It may make more sense for this program to use libelf instead of libbfd.
  However, I have not investigated that yet.

  Derived from addr2line.c from GNU Binutils by Jeff Muizelaar

  Copyright 2007 Jeff Muizelaar
*/

/* addr2line.c -- convert addresses to line number and function name
   Copyright 1997, 1998, 1999, 2000, 2001, 2002 Free Software Foundation, Inc.
   Contributed by Ulrich Lauther <Ulrich.Lauther@mchp.siemens.de>

   This file was part of GNU Binutils.

   This program is free software; you can redistribute it and/or modify
   it under the terms of the GNU General Public License as published by
   the Free Software Foundation; either version 2, or (at your option)
   any later version.

   This program is distributed in the hope that it will be useful,
   but WITHOUT ANY WARRANTY; without even the implied warranty of
   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
   GNU General Public License for more details.

   You should have received a copy of the GNU General Public License
   along with this program; if not, write to the Free Software
   Foundation, 59 Temple Place - Suite 330, Boston, MA 02111-1307, USA.  */

#include <somi/config.h>
#include <somi/vendor.h>
#include <time.h>
#include <fcntl.h>
#include <unistd.h>
#include <pthread.h>
#include <elf.h>
#include <stdint.h>

/* 2 characters for each byte, plus 1 each for 0, x, and NULL */
#define PTRSTR_LEN (sizeof(void*) * 2 + 3)

#ifndef __cplusplus
#define _GNU_SOURCE
#endif
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <execinfo.h>
#include <bfd.h>

#define HAVE_DECL_BASENAME 1
#ifdef HAVE_LIBIBERTY_LIBIBERTY_H
#include <libiberty/libiberty.h>
#else
#include <libiberty.h>
#endif
#include <link.h>

#ifdef __cplusplus
#include <cxxabi.h>
#endif
#include <signal.h>
#include <somi/utils/utils.h>
#include <tuple>

/* 150 isn't special; it's just an arbitrary non-ASCII char value.  */
#define OPTION_DEMANGLER (150)

struct FindAddressContext
{
    asymbol** syms = nullptr;
    bfd_vma pc = 0;
    const char* filename = nullptr;
    const char* functionname = nullptr;
    unsigned int line = 0;
    int found = 0;
};

static asymbol** slurp_symtab(bfd* abfd);
static void find_address_in_section(bfd* abfd, asection* section, void* data);
char* read_line_from_file(const char* _filename, unsigned int line_number);
static char** process_file(const char* file_name, const bfd_vma* addr, unsigned int naddr);

static char** translate_addresses_buf(bfd* abfd, asymbol** syms, const bfd_vma* addr, unsigned int naddr)
{
    unsigned int naddr_orig = naddr;
    unsigned int total = 0;
    enum
    {
        Count,
        Print
    } state;
    char* buf = nullptr;
    size_t len = 0;
    char** ret_buf = nullptr;

    for (state = Count; state <= Print;)
    {
        if (state == Print)
        {
            ret_buf = reinterpret_cast<char**>(malloc(total + sizeof(char*) * naddr));
            if (ret_buf == nullptr)
                break;
            buf = reinterpret_cast<char*>(ret_buf + naddr);
            len = total;
        }

        // Важно: сбрасываем счётчик перед каждым проходом
        total = 0;

        while (naddr)
        {
            if (state == Print)
                ret_buf[naddr - 1] = buf;

            FindAddressContext ctx{};
            ctx.syms = syms;
            ctx.pc = addr[naddr - 1];
            ctx.found = 0;

            bfd_map_over_sections(abfd, find_address_in_section, &ctx);

            int written = 0;
            // При state == Count передаём валидный dummy-буфер длиной 0,
            // чтобы cppcheck не ругался на nullptr в snprintf
            char dummy = '\0';
            char* target_buf = (state == Print && buf != nullptr) ? buf : &dummy;
            size_t target_len = (state == Print && buf != nullptr) ? len : 0;

            if (!ctx.found)
            {
                written = snprintf(
                    target_buf, target_len, "[0x%llx] \?\?() \?\?:0", static_cast<long long unsigned int>(addr[naddr - 1]));
            }
            else
            {
                const char* name = ctx.functionname;
                char* allocated_name = nullptr;

                if (name == nullptr || *name == '\0')
                {
                    name = "??";
                }
                else
                {
#ifdef __cplusplus
                    int status = 0;
                    char* d = abi::__cxa_demangle(name, nullptr, nullptr, &status);
                    if (d)
                    {
                        allocated_name = d;
                        name = d;
                    }
                    else
#endif
                    {
                        if (asprintf(&allocated_name, "%s()", name) > 0)
                            name = allocated_name;
                    }
                }

                char* line_text = nullptr;
                if (ctx.filename)
                    line_text = read_line_from_file(ctx.filename, ctx.line);

                if (line_text)
                {
                    written = snprintf(target_buf,
                        target_len,
                        "  File \"%s\", line %u, in %s\n    %s",
                        ctx.filename ? ctx.filename : "??",
                        ctx.line,
                        name,
                        line_text);
                    if (ctx.line > 0 && strcmp(line_text, "Line not found") != 0)
                        free(line_text);
                }
                else
                {
                    written = snprintf(target_buf,
                        target_len,
                        "  File \"%s\", line %u, in %s",
                        ctx.filename ? ctx.filename : "??",
                        ctx.line,
                        name);
                }

                free(allocated_name);
            }

            unsigned int step = (written > 0) ? static_cast<unsigned int>(written) + 1U : 1U;
            total += step;

            if (state == Print && buf != nullptr)
            {
                // Сдвигаем указатель ровно на длину текущей строки и уменьшаем остаток буфера
                buf += step;
                len = (len >= step) ? (len - step) : 0;
            }
            naddr--;
        }

        naddr = naddr_orig;
        if (state == Print)
            break;
        state = Print;
    }
    return ret_buf;
}

#define MAX_DEPTH 16

struct file_match
{
    const char* file;
    void* address;
    void* base;
    // cppcheck-suppress unusedStructMember
    void* hdr;
};

static int find_matching_file(struct dl_phdr_info* info, [[maybe_unused]] size_t size, void* data)
{
    struct file_match* match = reinterpret_cast<struct file_match*>(data);
    /* This code is modeled from Gfind_proc_info-lsb.c:callback() from libunwind */
    long n;
    // cppcheck-suppress constStatement
    const ElfW(Phdr) * phdr;
    ElfW(Addr) load_base = info->dlpi_addr;
    phdr = info->dlpi_phdr;
    for (n = info->dlpi_phnum; --n >= 0; phdr++)
    {
        if (phdr->p_type == PT_LOAD)
        {
            const uintptr_t seg_start = phdr->p_vaddr + load_base;
            const uintptr_t seg_end = seg_start + phdr->p_memsz;
            if (reinterpret_cast<std::uintptr_t>(match->address) >= seg_start
                && reinterpret_cast<std::uintptr_t>(match->address) < seg_end)
            {
                /* we found a match */
                match->file = info->dlpi_name;
                match->base = reinterpret_cast<void*>(info->dlpi_addr);
            }
        }
    }
    return 0;
}

static char** somi_backtrace_symbols(void* const* buffer, int size)
{
    if (size <= 0)
        return nullptr;

    size_t stack_depth = static_cast<size_t>(size) - 1;
    ssize_t x, y;
    size_t total = 0;

    char*** locations = reinterpret_cast<char***>(calloc(stack_depth + 1, sizeof(char**)));
    if (locations == nullptr)
        return nullptr;

    bfd_init();
    for (x = static_cast<ssize_t>(stack_depth), y = 0; x >= 0; x--, y++)
    {
        // Обязательное обнуление всех полей (file = nullptr, base = nullptr)
        struct file_match match
        {
        };
        match.address = buffer[static_cast<size_t>(x)];

        dl_iterate_phdr(find_matching_file, &match);

        bfd_vma addr
            = reinterpret_cast<std::uintptr_t>(buffer[static_cast<size_t>(x)]) - reinterpret_cast<std::uintptr_t>(match.base);

        char** ret_buf = nullptr;
        if (match.file && match.file[0] != '\0')
            ret_buf = process_file(match.file, &addr, 1);
        else
            ret_buf = process_file("/proc/self/exe", &addr, 1);

        // Запасной вариант, если libbfd не смог открыть бинарник (например, [vdso])
        if (ret_buf == nullptr || ret_buf[0] == nullptr)
        {
            free(ret_buf);
            ret_buf = reinterpret_cast<char**>(malloc(sizeof(char*) + 64));
            if (ret_buf != nullptr)
            {
                char* fallback = reinterpret_cast<char*>(ret_buf + 1);
                snprintf(fallback,
                    64,
                    "[0x%llx] \?\?() \?\?:0",
                    static_cast<long long unsigned int>(reinterpret_cast<std::uintptr_t>(buffer[static_cast<size_t>(x)])));
                ret_buf[0] = fallback;
            }
        }

        locations[x] = ret_buf;
        if (ret_buf && ret_buf[0])
            total += strlen(ret_buf[0]) + 1;
    }

    char** final = reinterpret_cast<char**>(malloc(total + (stack_depth + 1) * sizeof(char*)));
    if (final == nullptr)
    {
        for (size_t i = 0; i <= stack_depth; ++i)
            free(locations[i]);
        free(locations);
        return nullptr;
    }

    char* f_strings = reinterpret_cast<char*>(final + stack_depth + 1);

    for (x = static_cast<ssize_t>(stack_depth); x >= 0; x--)
    {
        size_t idx = static_cast<size_t>(x);
        if (locations[idx] && locations[idx][0])
        {
            size_t slen = strlen(locations[idx][0]) + 1;
            memcpy(f_strings, locations[idx][0], slen);
            final[idx] = f_strings;
            f_strings += slen;
        }
        else
        {
            final[idx] = f_strings;
            *f_strings++ = '\0';
        }
        free(locations[idx]);
    }

    free(locations);
    return final;
}

/* -----------------------------------------------------

Everything below this line is MIT licensed.
*/

/**
 * Read a line from the given file pointer, stripping the trailing newline.
 * NULL is returned if an error or EOF is encountered.
 */
#define INIT_BUF_SIZE 64

char* read_line(FILE* fp)
{
    size_t buf_size = INIT_BUF_SIZE;
    char* buf = reinterpret_cast<char*>(calloc(buf_size, sizeof(char)));
    if (buf == nullptr)
        return nullptr;
    *buf = 0;
    size_t tail_size = buf_size;
    char* tail = buf;

    /* successively read portions of the line into the tail of the buffer
     * (the empty section of the buffer following the text that has already
     * been read) until the end of the line is encountered */
    while (!feof(fp))
    {
        if (fgets(tail, static_cast<int>(tail_size), fp) == NULL)
        {
            /* EOF or read error */
            if (tail == buf)
            {
                free(buf);
                return NULL;
            }
            break;
        }
        size_t tlen = strlen(tail);
        if (tlen > 0 && tail[tlen - 1] == '\n')
        {
            /* end of line reached */
            break;
        }
        /* double size of buffer */
        tail_size = buf_size + 1; /* size of new tail */
        buf_size *= 2;            /* increase size of buffer to fit new tail */
        char* new_buf = reinterpret_cast<char*>(realloc(buf, buf_size * sizeof(char)));
        if (new_buf == nullptr)
        {
            free(buf);
            return nullptr;
        }
        buf = new_buf;
        tail = buf + buf_size - tail_size; /* point tail at null-terminator */
    }

    size_t len = strlen(buf);
    if (len > 0 && buf[len - 1] == '\n')
        buf[--len] = '\0';
    if (len > 0 && buf[len - 1] == '\r')
        buf[--len] = '\0';

    return buf;
}

/* Look for an address in a section.  This is called via
   bfd_map_over_sections.  */

static void find_address_in_section(bfd* abfd, asection* section, void* data)
{
    auto* ctx = static_cast<FindAddressContext*>(data);
    bfd_vma vma;
    bfd_size_type size;

    if (ctx->found)
        return;

#if defined(bfd_get_section_flags)
    if ((bfd_get_section_flags(abfd, section) & SEC_ALLOC) == 0)
        return;

    vma = bfd_get_section_vma(abfd, section);
    if (ctx->pc < vma)
        return;

    size = bfd_section_size(abfd, section);
    if (ctx->pc >= vma + size)
        return;
#else
    if ((bfd_section_flags(section) & SEC_ALLOC) == 0)
        return;

    vma = bfd_section_vma(section);
    if (ctx->pc < vma)
        return;

    size = bfd_section_size(section);
    if (ctx->pc >= vma + size)
        return;
#endif

    // Originally there was "pc-vma", but sometimes the bfd_find_nearest_line
    // returns the next line after the correct one. "pc-vma-1" seems to produce
    // correct line numbers:
    ctx->found
        = bfd_find_nearest_line(abfd, section, ctx->syms, ctx->pc - vma - 1, &ctx->filename, &ctx->functionname, &ctx->line);
}

/* Loads the symbol table and returns it.  */

static asymbol** slurp_symtab(bfd* abfd)
{
    long symcount;
    unsigned int size;
    asymbol** syms = nullptr;

    if ((bfd_get_file_flags(abfd) & HAS_SYMS) == 0)
        return nullptr;

    symcount = bfd_read_minisymbols(abfd, 0, reinterpret_cast<void**>(&syms), &size);
    if (symcount == 0)
        symcount = bfd_read_minisymbols(abfd, 1 /* dynamic */, reinterpret_cast<void**>(&syms), &size);

    if (symcount < 0)
        return nullptr;

    return syms;
}

/* Process a file.  */

static char** process_file(const char* file_name, const bfd_vma* addr, unsigned int naddr)
{
    bfd* abfd = bfd_openr(file_name, nullptr);
    if (abfd == nullptr)
        return nullptr;

    if (bfd_check_format(abfd, bfd_archive))
    {
        bfd_close(abfd);
        return nullptr;
    }

    char** matching = nullptr;
    if (!bfd_check_format_matches(abfd, bfd_object, &matching))
    {
        free(matching);
        bfd_close(abfd);
        return nullptr;
    }

    // Проверяем, есть ли отдельный .debug-файл в /usr/lib/debug (из пакета -dbgsym)
    bfd* debug_bfd = nullptr;
    char* debug_file = bfd_follow_build_id_debuglink(abfd, "/usr/lib/debug");
    if (debug_file == nullptr)
    {
        // Запасной вариант через .gnu_debuglink, если бинарник собран без build-id
        debug_file = bfd_follow_gnu_debuglink(abfd, "/usr/lib/debug");
    }

    if (debug_file != nullptr)
    {
        debug_bfd = bfd_openr(debug_file, nullptr);
        free(debug_file);

        if (debug_bfd != nullptr)
        {
            char** debug_matching = nullptr;
            if (!bfd_check_format_matches(debug_bfd, bfd_object, &debug_matching))
            {
                free(debug_matching);
                bfd_close(debug_bfd);
                debug_bfd = nullptr;
            }
        }
    }

    // Если нашли отдельный .debug-файл, читаем символы и DWARF из него, иначе — из основного файла
    bfd* target_bfd = (debug_bfd != nullptr) ? debug_bfd : abfd;

    asymbol** syms = slurp_symtab(target_bfd);
    char** ret_buf = translate_addresses_buf(target_bfd, syms, addr, naddr);

    free(syms);

    if (debug_bfd != nullptr)
        bfd_close(debug_bfd);
    bfd_close(abfd);

    return ret_buf;
}

/*
   Reads the 'line_number'th line from the file filename.
*/
char* read_line_from_file(const char* _filename, unsigned int line_number)
{
    FILE* in = fopen(_filename, "r");
    if (in == NULL)
        return NULL;
    if (line_number == 0)
    {
        fclose(in);
        return const_cast<char*>("Line number must be positive");
    }
    unsigned int n = 0;
    char* _line = nullptr;
    while (n < line_number)
    {
        free(_line);
        n += 1;
        _line = read_line(in);
        if (_line == NULL)
        {
            fclose(in);  // NOLINT
            return const_cast<char*>("Line not found");
        }
    }
    fclose(in);
    return _line;
}

/* Obtain a backtrace and print it to log file. */
void show_backtrace(void)
{
    // Страховка: если куча повреждена и libbfd зависнет в malloc, ядро завершит процесс через 5 секунд
    alarm(5);

    void* array[256];
    char str[512];
    int size = 0;
    char** strings;
    size_t i;

    int fd = open("/var/log/" VENDOR_SPECIFIC_PATH "/backtrace.log",
        O_APPEND | O_CREAT | O_WRONLY,
        S_IWUSR | S_IRUSR | S_IWGRP | S_IRGRP);
    if (fd < 0)
        return;

    // Obtain the list of addresses
    size = backtrace(array, 256);

    char tm_buf[64];

    {
        uint64_t good_now = getTimeMilliseconds();
        time_t now = static_cast<time_t>(good_now / 1000);
        unsigned int short_now = static_cast<unsigned int>(good_now % 1000);

#ifdef _MSC_VER
        struct tm t;
        localtime_s(&t, &now);
        int printed = snprintf(tm_buf,
            sizeof(tm_buf),
            "%04d-%02d-%02d %02d:%02d:%02d.%u",
            t.tm_year + 1900,
            t.tm_mon + 1,
            t.tm_mday,
            t.tm_hour,
            t.tm_min,
            t.tm_sec,
            short_now);
#else
        struct tm t;
        localtime_r(&now, &t);
        int printed = snprintf(tm_buf,
            sizeof(tm_buf),
            "%04d-%02d-%02d %02d:%02d:%02d.%u",
            t.tm_year + 1900,
            t.tm_mon + 1,
            t.tm_mday,
            t.tm_hour,
            t.tm_min,
            t.tm_sec,
            short_now);
#endif
        if (printed < 0)
        {
            strncpy(tm_buf, "1970-01-01 00:00:00", sizeof(tm_buf) - 1);
        }
    }

    std::ignore = write(fd, tm_buf, strlen(tm_buf));

    snprintf(str, sizeof(str), ", Level: ERROR, Simple backtrace:\n");
    std::ignore = write(fd, str, strlen(str));

    backtrace_symbols_fd(array, size, fd);

    std::ignore = write(fd, "\n", 1);

    // Convert addresses to filenames, line numbers, function names and the line text
    strings = somi_backtrace_symbols(array, size);

    if (strings)
    {
        // Print it in a Python like fashion:
        snprintf(str,
            sizeof(str),
            "%s, Level: ERROR, Exception. Process: %d, pthread: %p\n",
            tm_buf,
            getpid(),
            reinterpret_cast<void*>(pthread_self()));

        std::ignore = write(fd, str, strlen(str));
        snprintf(str, sizeof(str), "Traceback (most recent call last): %" SIZE_T_FMT "u\n", static_cast<size_t>(size));
        std::ignore = write(fd, str, strlen(str));

        for (i = 0; i < static_cast<size_t>(size); i++)
        {
            const char* frame = strings[static_cast<size_t>(size) - i - 1];
            std::ignore = write(fd, frame, strlen(frame));
            std::ignore = write(fd, "\n", 1);
        }

        free(strings);
    }

    close(fd);
}

static void _segfault_callback_print_stack([[maybe_unused]] int sig_num)
{
    printf("\nSegfault caught. Printing stacktrace:\n\n");
    show_backtrace();
    printf("\nDone. Exiting the program.\n");

    // give a chance for os to dump process memory (core file)

    // Deregister our abort callback:
    signal(SIGSEGV, SIG_DFL);
    // raise exception
    kill(getpid(), SIGSEGV);

    abort();
}

static void _abort_callback_print_stack([[maybe_unused]] int sig_num)
{
    printf("\nAbort caught. Printing stacktrace:\n\n");
    show_backtrace();
    printf("\nDone.\n");

    // give a chance for os to dump process memory (core file)

    // Deregister our abort callback:
    signal(SIGABRT, SIG_DFL);
    // raise exception
    kill(getpid(), SIGABRT);

    abort();
}

static void _ill_callback_print_stack([[maybe_unused]] int sig_num)
{
    printf("\nIllegal instruction. Printing stacktrace:\n\n");
    show_backtrace();
    printf("\nDone.\n");

    // give a chance for os to dump process memory (core file)

    // Deregister our abort callback:
    signal(SIGILL, SIG_DFL);
    // raise exception
    kill(getpid(), SIGILL);

    abort();
}

static void _fpe_callback_print_stack([[maybe_unused]] int sig_num)
{
    printf("\nFloating-Point arithmetic Exception. Printing stacktrace:\n\n");
    show_backtrace();
    printf("\nDone.\n");

    // give a chance for os to dump process memory (core file)

    // Deregister our abort callback:
    signal(SIGFPE, SIG_DFL);
    // raise exception
    kill(getpid(), SIGFPE);

    abort();
}

static int exit_is_normal = 0;

static void exithandler()
{
    if (!exit_is_normal)
    {
        printf("\nApplication is exiting. Printing stacktrace:\n\n");
        show_backtrace();
        printf("\nDone.\n");
    }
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
