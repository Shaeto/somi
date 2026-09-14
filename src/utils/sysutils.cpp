/*
 * SPDX-License-Identifier: AGPL-3.0-or-later
 *
 * Copyright (C) 2026 Evgeny Sabelskiy <evgeny.sabelskiy@yandex.ru>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU Affero General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU Affero General Public License for more details.
 *
 * You should have received a copy of the GNU Affero General Public License
 * along with this program.  If not, see <https://gnu.org>.
 */

#include <somi/config.h>
#include <somi/utils/sysutils.h>
#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <time.h>
#include <thread>
#include <algorithm>
#include <chrono>
#include <functional>
#include <optional>
#include <string>
#include <tuple>
#include <vector>

#ifdef HAVE_SYS_TYPES_H
#include <sys/types.h>
#endif
#ifdef HAVE_UNISTD_H
#include <unistd.h>
#endif
#ifdef HAVE_STAT_H
#include <stat.h>
#endif
#ifdef HAVE_SYS_FILE_H
#include <sys/file.h>
#include <sys/ioctl.h>
#endif
#ifdef HAVE_IO_H
#include <io.h> /* for access() on Win32 */
#endif

#ifdef HAVE_WINDOWS_H
#include <dcmtk/ofstd/ofconsol.h>
#include <windows.h>
#include <winbase.h>
#endif

#ifndef HAVE_WINDOWS_H
#include <pwd.h>
#endif

#ifdef HAVE_FCNTL_H
#include <fcntl.h> /* needed on Solaris for O_RDONLY */
#endif

#include <string.h>

#ifndef HAVE_FLOCK
#ifdef macintosh

// MacOS seems not to support file locking

int somi_flock(int fd, int operation)
{
    CERR << "WARNING: Unsupported flock(fd[" << fd << "],operation[0x" << hex << operation << "])" << dec << endl;
    return 0;
}

void somi_plockerr(const char* s)
{
    CERR << s << ": flock not implemented" << endl;
}

#else /* macintosh */
#ifdef _MSC_VER

#ifndef USE__LOCKING

/* Note: this emulation of flock() for Win32 uses the function _get_osfhandle()
 * which takes a Unix-style file descriptor and derives the corresponding
 * Win32 API file handle (HANDLE). This function may not be available on all
 * compilers for Win32, sorry.
 * Since _locking() does not implement shared/exclusive locks, the only alternative
 * would be to re-write the complete file access to Win32 API functions. Have fun!
 */

int somi_flock(int fd, int operation)
{
#ifdef __CYGWIN__
    HANDLE handle = reinterpret_cast<void*>(get_osfhandle(fd));
#else
    HANDLE handle = reinterpret_cast<void*>(_get_osfhandle(fd));
#endif
    OVERLAPPED overl = { 0 };

    if (operation == LOCK_SH)
    {
        if (GetVersion() < 0x80000000)  // Windows NT
        {
            // LockFileEx is only supported on Windows NT
            if (LockFileEx(handle, 0, 0, (DWORD) -1, (DWORD) -1, &overl) != 0)
                return 0;
            else
                return -1;
        }
        else
        {
            // using LockFile on Win32s and Win95. LOCKS ARE ALWAYS EXCLUSIVE!
            // make sure that we lock less than 2GB, to avoid errors on FAT16
            if (LockFile(handle, 0, 0, (DWORD) 0x7FFFFFFF, 0) != 0)
                return 0;
            else
                return -1;
        }
    }
    else if (operation == LOCK_EX)
    {
        if (GetVersion() < 0x80000000)  // Windows NT
        {
            // LockFileEx is only supported on Windows NT
            if (LockFileEx(handle, LOCKFILE_EXCLUSIVE_LOCK, 0, (DWORD) -1, (DWORD) -1, &overl) != 0)
                return 0;
            else
                return -1;
        }
        else
        {
            // using LockFile on Win32s and Win95.
            // make sure that we lock less than 2GB, to avoid errors on FAT16
            if (LockFile(handle, 0, 0, (DWORD) 0x7FFFFFFF, 0) != 0)
                return 0;
            else
                return -1;
        }
    }
    else if (operation == LOCK_UN)
    {
        if (GetVersion() < 0x80000000)  // Windows NT
        {
            // UnlockFileEx is only supported on Windows NT
            if (UnlockFileEx(handle, 0, (DWORD) -1, (DWORD) -1, &overl) != 0)
                return 0;
            else
                return -1;
        }
        else
        {
            // using UnlockFile on Win32s and Win95.
            if (UnlockFile(handle, 0, 0, (DWORD) 0x7FFFFFFF, 0) != 0)
                return 0;
            else
                return -1;
        }
    }
    else
        return -1; /* unknown lock operation */
}

void somi_plockerr(const char* s)
{
    LPVOID lpMsgBuf = NULL;

    FormatMessage(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM,
        NULL,
        GetLastError(),
        MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),  // Default language
        (LPTSTR) &lpMsgBuf,
        0,
        NULL);

    if (lpMsgBuf && s)
    {
        ofConsole.lockCout() << s << ": " << reinterpret_cast<const char*>(lpMsgBuf) << OFendl;
        ofConsole.unlockCout();
    }
    LocalFree(lpMsgBuf);
}

#else /* USE__LOCKING */

/* Note: this alternative emulation of flock() for Win32 uses _locking().
 * This version should only be used on compilers where _get_osfhandle()
 * is not available since it does not implement shared locks.
 */

int somi_flock(int fd, int operation)
{
    long originalPosition = tell(fd);
    long fileSize = lseek(fd, 0L, SEEK_END);
    if (fileSize < 0)
        return fileSize;
    long maxSize = 0x7fffffff;

    /* seek to beginning of file */
    long pos = lseek(fd, 0L, SEEK_SET);
    if (pos < 0)
        return pos;
    int mode = 0;

    /* we only have exclusive lock using the windows _locking function */
    if (operation & LOCK_SH)
        mode = _LK_LOCK; /* shared lock */
    if (operation & LOCK_EX)
        mode = _LK_LOCK; /* exclusive lock */
    if (operation & LOCK_UN)
        mode = _LK_UNLCK; /* unlock */
    if (operation & LOCK_NB)
        mode = _LK_NBLCK; /* non-blocking */
    int status = _locking(fd, mode, maxSize);

    /* reset file point back to original position */
    pos = lseek(fd, originalPosition, SEEK_SET);
    if (pos < 0)
        return pos;
    return status;
}

void somi_plockerr(const char* s)
{
    CERR << s << ": " << strerror(errno) << endl;
}

#endif /* USE__LOCKING */
#else  /* _WIN32 */

/*
 * Simulate the flock function calls (e.g. Solaris 2 does not have them)
 * using the facilities of fcntl(2)
 */

int somi_flock(int fd, int operation)
{
    struct flock fl;
    int result;
    int cmd;

    fl.l_whence = 0;
    fl.l_start = 0; /* from beginning of file */
    fl.l_len = 0;   /* until end of file */

    if (operation & LOCK_SH)
    {
        /* shared lock */
        fl.l_type = F_RDLCK;
    }
    if (operation & LOCK_EX)
    {
        /* exclusive lock */
        fl.l_type = F_WRLCK;
    }
    if (operation & LOCK_UN)
    {
        /* unlock */
        fl.l_type = F_UNLCK;
    }
    if (operation & LOCK_NB)
    {
        /* non-blocking */
        cmd = F_SETLK;
    }
    else
    {
        /* blocking */
        cmd = F_SETLKW;
    }

#if SIZEOF_VOID_P == SIZEOF_INT
    /* some systems, e.g. NeXTStep, need the third argument
     * for fcntl calls to be casted to int. Other systems,
     * e.g. OSF1-Alpha, won't accept this because int and struct flock *
     * have different sizes. The workaround used here is to use a typecast to int
     * if sizeof(void *) == sizeof(int) and leave it away otherwise.
     */
    result = fcntl(fd, cmd, (int) (&fl));
#else
    result = fcntl(fd, cmd, &fl);
#endif

    return result;
}

void somi_plockerr(const char* s)
{
    CERR << s << ": " << strerror(errno) << endl;
}

#endif /* _WIN32 */
#endif /* macintosh */
#endif /* HAVE_FLOCK */

bool SomiFileLocker::setLock(int fd, bool exclusive, bool already_locked)
{
    if (m_fd >= 0)
    {
        somi_flock(m_fd, LOCK_UN);
    }
    m_fd = fd;

    if (m_fd >= 0 && !already_locked)
    {
        somi_flock(m_fd, exclusive ? LOCK_EX : LOCK_SH);
    }

    return m_fd >= 0;
}

bool SomiFileLocker::setLock(const char* fname, bool exclusive, bool already_locked)
{
    if (m_fd >= 0)
    {
        somi_flock(m_fd, LOCK_UN);
        m_fd = -1;
    }
    if (fname)
    {
#ifdef O_BINARY
        m_fd = ::open(fname, O_RDONLY | O_BINARY, 0666);
#else
        m_fd = ::open(fname, O_RDONLY, 0666);
#endif
    }

    if (m_fd >= 0 && !already_locked)
    {
        somi_flock(m_fd, exclusive ? LOCK_EX : LOCK_SH);
    }

    return m_fd >= 0;
}

#ifndef HAVE_WINDOWS_H
/**************************************************************************
 Wrapper for fork. Ensures that mypid is reset. Used so we can write
 a sys_getpid() that only does a system call *once*.
****************************************************************************/

static pid_t mypid = -1;

pid_t sys_fork(void)
{
    pid_t forkret = fork();

    if (forkret == 0) /* Child - reset mypid so sys_getpid does a system call. */
        mypid = -1;

    return forkret;
}

/**************************************************************************
 Wrapper for getpid. Ensures we only do a system call *once*.
****************************************************************************/

pid_t sys_getpid(void)
{
    if (mypid == -1)
        mypid = getpid();

    return mypid;
}

/*******************************************************************
 An open() wrapper that will deal with 64 bit filesizes.
********************************************************************/

int sys_open(const char* path, int oflag, mode_t mode)
{
#if defined(HAVE_EXPLICIT_LARGEFILE_SUPPORT) && defined(HAVE_OPEN64)
    return open64(path, oflag, mode);
#else
    return open(path, oflag, mode);
#endif
}

#define _PIPE_READ_END 0
#define _PIPE_WRITE_END 1

pid_t exec_stdio(const char* program, char* const argv[], int& fChildIn, int& fChildOut, int& fChildErr)
{
    int pin[2], pout[2], perr[2];

    /* Create a socket pair for communicating with child. */
    if (pipe(pin) < 0)
    {
        int errsv = errno;
        fprintf(stderr, "pipe: %s", strerror(errsv));
        return -1;
    }
    if (pipe(pout) < 0)
    {
        int errsv = errno;
        fprintf(stderr, "pipe: %s", strerror(errsv));
        return -1;
    }
    if (pipe(perr) < 0)
    {
        int errsv = errno;
        fprintf(stderr, "pipe: %s", strerror(errsv));
        return -1;
    }

    pid_t pid = -1;

    /* For a child to execute the command on the remote host using ssh. */
    if ((pid = fork()) == 0)
    {
        /* Child. */
        close(pin[_PIPE_WRITE_END]);
        close(pout[_PIPE_READ_END]);
        close(perr[_PIPE_READ_END]);

        dup2(pin[_PIPE_READ_END], STDIN_FILENO);
        close(pin[_PIPE_READ_END]);

        dup2(pout[_PIPE_WRITE_END], STDOUT_FILENO);
        close(pout[_PIPE_WRITE_END]);

        dup2(perr[_PIPE_WRITE_END], STDERR_FILENO);
        close(perr[_PIPE_WRITE_END]);

        std::ignore = setreuid(geteuid(), geteuid());

        execvp(program, argv);
        perror(program);
        exit(0);
    }
    /* Parent.  Close the other side, and return the local side. */
    close(pin[_PIPE_READ_END]);
    fChildIn = pin[_PIPE_WRITE_END];

    close(pout[_PIPE_WRITE_END]);
    fChildOut = pout[_PIPE_READ_END];

    close(perr[_PIPE_WRITE_END]);
    fChildErr = perr[_PIPE_READ_END];

    return pid;
}

/*******************************************************************
 Close the low 3 fd's and open dev/null in their place.
********************************************************************/

void close_low_fds(bool stderr_too)
{
#ifndef VALGRIND
    int fd;
    int i;

    close(0);
    close(1);

    if (stderr_too)
        close(2);

    /* try and use up these file descriptors, so silly
            library routines writing to stdout etc won't cause havoc */
    for (i = 0; i < 3; i++)
    {
        if (i == 2 && !stderr_too)
            continue;

        fd = sys_open("/dev/null", O_RDWR, 0);
        if (fd < 0)
            fd = sys_open("/dev/null", O_WRONLY, 0);
        if (fd < 0)
        {
            //                        DEBUG(0,("Can't open /dev/null\n"));
            return;
        }
        if (fd != i)
        {
            //                        DEBUG(0,("Didn't get file descriptor %d\n",i));
            return;
        }
    }
#endif
}

/****************************************************************************
 Become a daemon, discarding the controlling terminal.
****************************************************************************/

void become_daemon(bool Fork, [[maybe_unused]] bool no_process_group)
{
    if (Fork)
    {
        if (sys_fork())
        {
            _exit(0);
        }
    }

    /* detach from the terminal */
#ifdef HAVE_SETSID
    if (!no_process_group)
        setsid();
#elif defined(TIOCNOTTY)
    if (!no_process_group)
    {
        int i = sys_open("/dev/tty", O_RDWR, 0);
        if (i != -1)
        {
            ioctl(i, (int) TIOCNOTTY, reinterpret_cast<char*>(0));
            close(i);
        }
    }
#endif /* HAVE_SETSID */

    /* Close fd's 0,1,2. Needed if started by rsh */
    close_low_fds(false); /* Don't close stderr, let the debug system
                                 attach it to the logfile */
}
#else
static volatile long PipeSerialNumber;

static BOOL __CreateAsyncPipes(OUT LPHANDLE lpReadPipe,
    OUT LPHANDLE lpWritePipe,
    IN LPSECURITY_ATTRIBUTES lpPipeAttributes,
    IN DWORD nSize,
    DWORD dwReadMode,
    DWORD dwWriteMode)
{
    HANDLE ReadPipeHandle, WritePipeHandle;
    DWORD dwError;
    char PipeNameBuffer[MAX_PATH];

    //
    // Only one valid OpenMode flag - FILE_FLAG_OVERLAPPED
    //

    if ((dwReadMode | dwWriteMode) & (~FILE_FLAG_OVERLAPPED))
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    //
    //  Set the default timeout to 120 seconds
    //

    if (nSize == 0)
    {
        nSize = 4096;
    }

    sprintf(PipeNameBuffer,
        "\\\\.\\Pipe\\NovsysdExeAnon.%08x.%08x",
        GetCurrentProcessId(),
        InterlockedIncrement(&PipeSerialNumber));

    ReadPipeHandle = CreateNamedPipe(PipeNameBuffer,
        PIPE_ACCESS_INBOUND | dwReadMode,
        PIPE_TYPE_BYTE | PIPE_WAIT,
        1,      // Number of pipes
        nSize,  // Out buffer size
        nSize,  // In buffer size
        0,      // default 50 ms Timeout is okay
        lpPipeAttributes);

    if (!ReadPipeHandle)
    {
        return FALSE;
    }

    WritePipeHandle = CreateFile(PipeNameBuffer,
        GENERIC_WRITE,
        0,  // No sharing
        lpPipeAttributes,
        OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL | dwWriteMode,
        NULL  // Template file
    );

    if (INVALID_HANDLE_VALUE == WritePipeHandle)
    {
        dwError = GetLastError();
        CloseHandle(ReadPipeHandle);
        SetLastError(dwError);
        return FALSE;
    }

    *lpReadPipe = ReadPipeHandle;
    *lpWritePipe = WritePipeHandle;

    return (TRUE);
}

HANDLE
exec_stdio(const TCHAR* program, TCHAR* const argv[], HANDLE& fChildIn, HANDLE& fChildOut, HANDLE& fChildErr)
{
    PROCESS_INFORMATION pi;
    SECURITY_ATTRIBUTES sa;
    STARTUPINFO si;
    DWORD dwCreationFlags, dwError;
    HANDLE ChildStdoutWrite, ChildStdoutRead;
    HANDLE ChildStderrWrite, ChildStderrRead;
    HANDLE ChildStdinRead, ChildStdinWrite;
    // HANDLE ChildStderrWrite;
    bool bSuccess;
    std::string cmd;

    memset(&si, 0, sizeof(STARTUPINFO));

    sa.nLength = sizeof(SECURITY_ATTRIBUTES);
    sa.lpSecurityDescriptor = NULL;
    sa.bInheritHandle = TRUE;

    if (!__CreateAsyncPipes(&ChildStdoutRead, &ChildStdoutWrite, &sa, 0, FILE_FLAG_OVERLAPPED, FILE_FLAG_OVERLAPPED))
    {
        // Report the error
        // DSYSUTL_ERROR("Failed to create anonymous pipes for STDOUT for child process, Error: " << GetLastError());
        return INVALID_HANDLE_VALUE;
    }

    if (!__CreateAsyncPipes(&ChildStderrRead, &ChildStderrWrite, &sa, 0, FILE_FLAG_OVERLAPPED, FILE_FLAG_OVERLAPPED))
    {
        // Report the error
        // DSYSUTL_ERROR("Failed to create anonymous pipes for STDERR for child process, Error: " << GetLastError());
        return INVALID_HANDLE_VALUE;
    }

    SetHandleInformation(ChildStdoutRead, HANDLE_FLAG_INHERIT, 0);
    SetHandleInformation(ChildStderrRead, HANDLE_FLAG_INHERIT, 0);

    if (!__CreateAsyncPipes(&ChildStdinRead, &ChildStdinWrite, &sa, 0, FILE_FLAG_OVERLAPPED, FILE_FLAG_OVERLAPPED))
    {
        // Report the error
        // DSYSUTL_ERROR("Failed to create anonymous pipes for STDIN for child process, Error: " << GetLastError());
        return INVALID_HANDLE_VALUE;
    }

    SetHandleInformation(ChildStdinWrite, HANDLE_FLAG_INHERIT, 0);

    si.cb = sizeof(STARTUPINFO);
    si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    si.hStdOutput = ChildStdoutWrite;
    si.hStdInput = ChildStdinRead;
    si.hStdError = ChildStderrWrite;
    si.wShowWindow = SW_HIDE;

    // Setup the creation flags
    dwCreationFlags = 0;  // CREATE_NEW_CONSOLE;
    //  #ifdef _UNICODE
    //  dwCreationFlags |= CREATE_UNICODE_ENVIRONMENT;
    //  #endif

    for (int i = 0; argv[i]; i++)
    {
        if (i)
            cmd += " ";
        // todo: add quoting ?
        cmd += argv[i];
    }

    // If the program is 'somi_xxxxxx.exe', then it can be run as it is.
    // But if the program is 'somi_xxxxxx.bat' or program is 'somi_xxxxxx.cmd',
    //   then it is necessary to run it as 'cmd.exe somi_xxxxxx.cmd'

    // wchar_t cmdline[] = L"cmd.exe /C C:\\Desktop\\MyBatFile.bat";

    bSuccess = CreateProcess(program, (LPSTR) cmd.c_str(), NULL, NULL, TRUE, dwCreationFlags, NULL, NULL, &si, &pi) != 0;

    dwError = GetLastError();

    // Close the STDOUT write handle as we have no use for it now
    CloseHandle(ChildStdoutWrite);
    CloseHandle(ChildStderrWrite);
    CloseHandle(ChildStdinRead);

    // Handle the error if we could not run the child process
    if (!bSuccess)
    {
        // Report the error
        // DSYSUTL_ERROR("Failed to run the child process, Error: " << dwError);
        return INVALID_HANDLE_VALUE;
    }
    CloseHandle(pi.hThread);

    fChildOut = ChildStdoutRead;
    fChildErr = ChildStderrRead;
    fChildIn = ChildStdinWrite;

    return pi.hProcess;
}
#endif

static uint64_t __somi_exec_sysuptime(int coarse)
{
#ifdef _MSC_VER
    return GetTickCount64() / 1000;
#else
    struct timespec tp;

    if (clock_gettime(coarse ? CLOCK_MONOTONIC_COARSE : CLOCK_MONOTONIC, &tp) < 0)
    {
        // can not read system monotonic timer
        // i even don't know what to do here
        return 0;
    }
    return static_cast<uint64_t>(tp.tv_sec);
#endif
}

// exec_stdio
// execute program using external data for stdin and capture stdout/err to outside functions

// in_stream is a stream of data redirecting to the program stdin
//	asynchronous function, returns number of data copied to buf[], max_num is a limit for the copying

// out_stream is a stdout stream redirected from the program
//      asynchronous function, returns number of data copied from buf[], num is a number of bytes available in this call

// err_stream is a stderr stream redirected from the program
//      asynchronous function, returns number of data copied from buf[], num is a number of bytes available in this call

bool exec_stdio(size_t timeout,
    const char* program,
    char* const argv[],
    std::function<std::optional<size_t>(unsigned char* buf, size_t max_num)> in_stream,
    std::function<std::optional<size_t>(unsigned char* buf, size_t num)> out_stream,
    std::function<std::optional<size_t>(unsigned char* buf, size_t num)> err_stream,
    int& result_status)
{
#ifdef HAVE_WINDOWS_H
    HANDLE pid;
    HANDLE fChildIn, fChildOut, fChildErr;
#else
    pid_t pid;
    int fChildIn, fChildOut, fChildErr;
    int pid_status;
    result_status = -1;
#endif

#ifdef HAVE_WINDOWS_H
    pid = exec_stdio(program, argv, fChildIn, fChildOut, fChildErr);

    if (pid != INVALID_HANDLE_VALUE)
    {
#else
    pid = exec_stdio(program, argv, fChildIn, fChildOut, fChildErr);

    if (pid != -1)
    {
        fcntl(fChildOut, O_NONBLOCK);
        fcntl(fChildErr, O_NONBLOCK);

#endif
        bool feed_q_in = true, feed_q_out = true, feed_q_err = true;

        size_t avail_in = 0;
        unsigned char buf_in[4096];
        unsigned char* buf_in_p = NULL;

        uint64_t max_time = __somi_exec_sysuptime(0) + timeout;
        int check_time_counter = 1;

#ifdef HAVE_WINDOWS_H
        while (WaitForSingleObject(pid, 0) != WAIT_OBJECT_0)
        {
#else
        while (waitpid(pid, &pid_status, WNOHANG) == 0)
        {
#endif
            // it stays 0 if no activity on in, out, err streams
            int had_data = 0;

            if (feed_q_in && avail_in == 0)
            {
                auto bavail = in_stream(buf_in, sizeof(buf_in));
                if (bavail.has_value() && bavail.value())
                {
                    avail_in = *bavail;
                    buf_in_p = buf_in;
                }
                else
                {
                    feed_q_in = false;
#ifdef HAVE_WINDOWS_H
                    if (fChildIn != INVALID_HANDLE_VALUE)
                    {
                        CloseHandle(fChildIn);
                        fChildIn = INVALID_HANDLE_VALUE;
                    }
#else
                    if (fChildIn >= 0)
                    {
                        ::close(fChildIn);
                        fChildIn = -1;
                    }
#endif
                }
            }

            // feed child stdin
            if (avail_in)
            {
                size_t bytesWritten = 0;
#ifdef HAVE_WINDOWS_H
                DWORD dwNumberOfBytesWritten = 0;
                OVERLAPPED ov = {};

                if (WriteFile(fChildIn, buf_in_p, static_cast<DWORD>(avail_in), &dwNumberOfBytesWritten, &ov))
                {
                    bytesWritten = dwNumberOfBytesWritten;
                }
                else
                {
                    if (GetLastError() == ERROR_IO_PENDING)
                    {
                        // todo: ?
                    }
                }
#else
                ssize_t written = write(fChildIn, buf_in_p, avail_in);
                if (written >= 0)
                    bytesWritten = static_cast<size_t>(written);
#endif
                if (bytesWritten)
                {
                    if (bytesWritten > avail_in)
                    {
                        // hmm ?
                        bytesWritten = avail_in;
                    }
                    avail_in -= bytesWritten;
                    buf_in_p += bytesWritten;
                }
                had_data = 1;
            }

            // read child stdout
            // cppcheck-suppress knownConditionTrueFalse
            if (feed_q_out)
            {
                unsigned char buf[4096];
                size_t bytesRead = 0;
#ifdef HAVE_WINDOWS_H
                DWORD dwNumberOfBytesRead = 0;
                OVERLAPPED ov = {};

                if (ReadFile(fChildOut, buf, sizeof(buf), &dwNumberOfBytesRead, &ov))
                {
                    bytesRead = dwNumberOfBytesRead;
                }
                else
                {
                    if (GetLastError() == ERROR_IO_PENDING)
                    {
                        // todo: ?
                    }
                }
#else
                struct pollfd fds[1];
                fds[0].fd = fChildOut;
                fds[0].events = POLLIN;

                if (poll(fds, 1, 0) == POLLIN)
                {
                    int bytesAvailable = 0;

                    if (ioctl(fChildOut, FIONREAD, &bytesAvailable) >= 0 && bytesAvailable > 0)
                    {
                        ssize_t bread = read(fChildOut, buf, std::min(sizeof(buf), static_cast<size_t>(bytesAvailable)));
                        if (bread > 0)
                            bytesRead = static_cast<size_t>(bread);
                    }
                }
#endif
                if (bytesRead)
                {
                    out_stream(buf, bytesRead);
                    had_data = 1;
                }
            }

            // read child stdout
            // cppcheck-suppress knownConditionTrueFalse
            if (feed_q_err)
            {
                unsigned char buf[4096];
                size_t bytesRead = 0;
#ifdef HAVE_WINDOWS_H
                DWORD dwNumberOfBytesRead = 0;
                OVERLAPPED ov = {};

                if (ReadFile(fChildErr, buf, sizeof(buf), &dwNumberOfBytesRead, &ov))
                {
                    bytesRead = dwNumberOfBytesRead;
                }
                else
                {
                    if (GetLastError() == ERROR_IO_PENDING)
                    {
                        // todo: ?
                    }
                }
#else
                struct pollfd fds[1];
                fds[0].fd = fChildErr;
                fds[0].events = POLLIN;

                if (poll(fds, 1, 0) == POLLIN)
                {
                    int bytesAvailable = 0;

                    if (ioctl(fChildErr, FIONREAD, &bytesAvailable) >= 0 && bytesAvailable > 0)
                    {
                        ssize_t bread = read(fChildErr, buf, std::min(sizeof(buf), static_cast<size_t>(bytesAvailable)));
                        if (bread > 0)
                            bytesRead = static_cast<size_t>(bread);
                    }
                }
#endif

                if (bytesRead)
                {
                    err_stream(buf, bytesRead);
                    had_data = 1;
                }
            }

            if (!had_data)
            {
                using namespace std::chrono_literals;
                std::this_thread::sleep_for(50ms);
            }


            if (timeout)
            {
                if (--check_time_counter == 0)
                {
                    if (__somi_exec_sysuptime(0) > max_time)
                        // allow one more iteration ? or break immediatelly ?
                        break;
                    check_time_counter = 10;
                }
            }
        }

        feed_q_out = true;
        feed_q_err = true;

#ifndef HAVE_WINDOWS_H
        result_status = pid_status;
#endif

        while (feed_q_out || feed_q_err)
        {
            // read child stdout
            if (feed_q_out)
            {
                unsigned char buf[4096];
                size_t bytesRead = 0;
#ifdef HAVE_WINDOWS_H
                DWORD dwNumberOfBytesRead = 0;
                OVERLAPPED ov = {};

                if (ReadFile(fChildOut, buf, sizeof(buf), &dwNumberOfBytesRead, &ov))
                {
                    bytesRead = dwNumberOfBytesRead;
                }
                else
                {
                    if (GetLastError() == ERROR_IO_PENDING)
                    {
                        // todo: ?
                    }
                    else
                        feed_q_out = false;
                }
#else
                struct pollfd fds[1];
                fds[0].fd = fChildOut;
                fds[0].events = POLLIN;

                if (poll(fds, 1, 0) == POLLIN)
                {
                    int bytesAvailable = 0;

                    if (ioctl(fChildOut, FIONREAD, &bytesAvailable) >= 0 && bytesAvailable > 0)
                    {
                        ssize_t bread = read(fChildOut, buf, std::min(sizeof(buf), static_cast<size_t>(bytesAvailable)));
                        if (bread > 0)
                        {
                            bytesRead = static_cast<size_t>(bread);
                        }
                    }
                }
#endif

                if (bytesRead)
                {
                    out_stream(buf, bytesRead);
                }
                else
                {
                    feed_q_out = false;
                }
            }

            // read child stdout
            if (feed_q_err)
            {
                unsigned char buf[4096];
                size_t bytesRead = 0;
#ifdef HAVE_WINDOWS_H
                DWORD dwNumberOfBytesRead = 0;
                OVERLAPPED ov = {};

                if (ReadFile(fChildErr, buf, sizeof(buf), &dwNumberOfBytesRead, &ov))
                {
                    bytesRead = dwNumberOfBytesRead;
                }
                else
                {
                    if (GetLastError() == ERROR_IO_PENDING)
                    {
                        // todo: ?
                    }
                    else
                        feed_q_out = false;
                }
#else
                struct pollfd fds[1];
                fds[0].fd = fChildErr;
                fds[0].events = POLLIN;

                if (poll(fds, 1, 0) == POLLIN)
                {
                    int bytesAvailable = 0;

                    if (ioctl(fChildErr, FIONREAD, &bytesAvailable) >= 0 && bytesAvailable > 0)
                    {
                        ssize_t bread = read(fChildErr, buf, std::min(sizeof(buf), static_cast<size_t>(bytesAvailable)));
                        if (bread > 0)
                        {
                            bytesRead = static_cast<size_t>(bread);
                        }
                    }
                }
#endif

                if (bytesRead)
                {
                    err_stream(buf, bytesRead);
                }
                else
                {
                    feed_q_err = false;
                }
            }
        }

#ifdef HAVE_WINDOWS_H
        if (fChildIn != INVALID_HANDLE_VALUE)
            CloseHandle(fChildIn);

        if (fChildOut != INVALID_HANDLE_VALUE)
            CloseHandle(fChildOut);

        if (fChildErr != INVALID_HANDLE_VALUE)
            CloseHandle(fChildErr);

        if (WaitForSingleObject(pid, 1000) != WAIT_OBJECT_0)
        {
            TerminateProcess(pid, 123);
        }

        DWORD res = 0;
        GetExitCodeProcess(pid, &res);
        result_status = res;  // static_cast<int>()

        CloseHandle(pid);

#else
        if (fChildIn >= 0)
            ::close(fChildIn);

        if (fChildOut >= 0)
            ::close(fChildOut);

        if (fChildErr >= 0)
            ::close(fChildErr);

        for (int t = 0; t < 10; t++)
        {
            if (waitpid(pid, &pid_status, WNOHANG))
                break;
            usleep(100 * 1000);
        }
        if (waitpid(pid, &pid_status, WNOHANG) == 0)
        {
            fprintf(stderr, "sending SIGTERM to %d\n", pid);
            ::kill(pid, SIGTERM);
        }

        // wait for 3 sec and kill it!
        for (int t = 0; t < 30; t++)
        {
            if (waitpid(pid, &pid_status, WNOHANG))
                break;
            usleep(100 * 1000);
        }

        result_status = pid_status;

        if (WIFEXITED(pid_status) && WEXITSTATUS(pid_status) != 0)
        {
            // OFLOG_WARN(somiLogger, "worker returned wrong exit status pid=" << pid << ", status=" << pid_status);
            return false;
        }
#endif
    }
    else
        return false;

    // DCMIPC_DEBUG("HL7 Workflow external task spent " << (int)(end_time - begin_time) << " ms");

    return true;
}

std::string deStrerror(int errnum)
{
    std::string r;
    char msg[1024];

#ifndef HAVE_WINDOWS_H
#ifdef __linux__
    char* s = strerror_r(errnum, msg, sizeof(msg));
    if (s)
    {
        r = s;
    }
    else
    {
        sprintf(msg, "Unknown error %d", errnum);
        r = msg;
    }
#else
    int se = strerror_r(errnum, msg, sizeof(msg));

    if (se != 0)
    {
        sprintf(msg, "Unknown error %d (return: %d)", errnum, se);
    }
    r = msg;
#endif
#else
    strerror_s(msg, sizeof(msg), errnum);
    r = msg;
#endif
    return r;
}

namespace somi
{

namespace sysutil
{

bool username(std::string& name)
{
#ifndef HAVE_WINDOWS_H
    uid_t uid = getuid();  // Получаем UID текущего пользователя
    struct passwd pwd;
    struct passwd* result;
    std::vector<char> buf;
    ssize_t bufsize;
    int s;

    // Определение размера буфера
    bufsize = sysconf(_SC_GETPW_R_SIZE_MAX);
    if (bufsize < 0)
        bufsize = 16384;  // Установка значения по умолчанию

    buf.reserve(static_cast<size_t>(bufsize));
    if (buf.capacity() == 0)
    {
        return false;
    }

    // Вызов getpwuid_r
    s = getpwuid_r(uid, &pwd, buf.data(), buf.capacity(), &result);
    if (s != 0 || result == NULL)
    {
        return false;
    }
    name = pwd.pw_name;
    return true;
#else
    wchar_t buffer[UNLEN + 1];
    DWORD size = sizeof(buffer) / sizeof(buffer[0]);

    // 1. Получаем имя пользователя в UTF-16 (Unicode)
    if (GetUserNameW(buffer, &size))
    {
        // 2. Вычисляем размер буфера для UTF-8
        int requiredSize = WideCharToMultiByte(CP_UTF8, 0, buffer, -1, NULL, 0, NULL, NULL);
        if (requiredSize > 0)
        {
            std::vector<char> utf8Buffer(requiredSize);
            // 3. Конвертируем UTF-16 -> UTF-8
            WideCharToMultiByte(CP_UTF8, 0, buffer, -1, utf8Buffer.data(), requiredSize, NULL, NULL);
            name = std::string(utf8Buffer.data());
            return true;
        }
    }
    return false;
#endif
}

bool ttyname(std::string& name)
{
#ifndef HAVE_WINDOWS_H
    int fd = STDOUT_FILENO;  // Дескриптор stdout
    char buf[256];
    int result;

    // Проверяем, является ли дескриптор терминалом
    if (!isatty(fd))
    {
        return false;
    }

    // Использование ttyname_r
    result = ttyname_r(fd, buf, sizeof(buf));
    if (result != 0)
    {
        return false;
    }
    name = buf;
    return true;
#else
    wchar_t buffer[UNLEN + 1];
    DWORD size = sizeof(buffer) / sizeof(buffer[0]);

    // 1. Получаем имя в UTF-16 (Unicode)
    if (GetComputerNameW(buffer, &size))
    {
        // 2. Вычисляем размер буфера для UTF-8
        int requiredSize = WideCharToMultiByte(CP_UTF8, 0, buffer, -1, NULL, 0, NULL, NULL);
        if (requiredSize > 0)
        {
            std::vector<char> utf8Buffer(requiredSize);
            // 3. Конвертируем UTF-16 -> UTF-8
            WideCharToMultiByte(CP_UTF8, 0, buffer, -1, utf8Buffer.data(), requiredSize, NULL, NULL);
            name = std::string(utf8Buffer.data());
            return true;
        }
    }
    return false;
#endif
}

}
}
