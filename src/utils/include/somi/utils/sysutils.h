/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * Copyright 2026 Evgeny Sabelskiy <evgeny.sabelskiy@yandex.ru>
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     https://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#ifndef NSSOMI_SYSUTILS_H
#define NSSOMI_SYSUTILS_H

#include <somi/config.h>

#include <optional>

#ifdef HAVE_SYS_TIME_H
#include <sys/time.h>
#endif
#ifdef HAVE_SYS_TYPES_H
#include <sys/types.h>
#endif
#ifdef HAVE_SYS_WAIT_H
#include <sys/wait.h>
#endif
#ifdef HAVE_SYS_FILE_H
#include <sys/file.h>
#endif

#ifdef _MSC_VER
#include <process.h>
#include <io.h>
#ifndef __CYGWIN__
#include <sys/locking.h>
#endif
#endif

#ifdef HAVE_WINDOWS_H
// to prevent include <winsock.h> include <WinSock2.h> before <windows.h>
#include <WinSock2.h>
#endif

#include <string>
#include <functional>

#ifdef HAVE_FLOCK
#define somi_flock flock
#define somi_plockerr perror
#else
/*
 * Simulate the flock function calls
 * using the facilities of fcntl(2)
 */

#define LOCK_SH 1 /* shared lock */
#define LOCK_EX 2 /* exclusive lock */
#define LOCK_NB 4 /* don't block when locking */
#define LOCK_UN 8 /* unlock */

int somi_flock(int fd, int operation);
void somi_plockerr(const char* s);

#endif /* !HAVE_FLOCK */

class SomiFileLocker
{
public:
    SomiFileLocker() : m_fd(-1)
    {
    }

    SomiFileLocker(int fd, bool exclusive, bool already_locked = false)
    {
        setLock(fd, exclusive, already_locked);
    }

    SomiFileLocker(const char* fname, bool exclusive, bool already_locked = false)
    {
        setLock(fname, exclusive, already_locked);
    }

    ~SomiFileLocker(void)
    {
        unlock();
    }

    bool isLocked() const
    {
        return m_fd >= 0;
    }

    bool setLock(int fd, bool exclusive, bool already_locked = false);
    bool setLock(const char* fname, bool exclusive, bool already_locked = false);

    void unlock()
    {
        setLock(static_cast<int>(-1), false, false);
    }

protected:
private:
    int m_fd;
};

// MT safe strerror
std::string deStrerror(int errnum);

pid_t sys_fork(void);
pid_t sys_getpid(void);

#ifndef HAVE_WINDOWS_H
pid_t exec_stdio(const char* program, char* const argv[], int& fChildIn, int& fChildOut, int& fChildErr);

void become_daemon(bool Fork, bool no_process_group);

#else

HANDLE exec_stdio(const char* program, char* const argv[], HANDLE& fChildIn, HANDLE& fChildOut, HANDLE& fChildErr);

#endif

bool exec_stdio(size_t timeout,
    const char* program,
    char* const argv[],
    std::function<std::optional<size_t>(unsigned char* buf, size_t max_num)> in_stream,
    std::function<std::optional<size_t>(unsigned char* buf, size_t num)> out_stream,
    std::function<std::optional<size_t>(unsigned char* buf, size_t num)> err_stream,
    int& result_status);

namespace somi
{

namespace sysutil
{

// вычисляет имя текущего системного пользователя
bool username(std::string& name);

// вычисляет имя терминального устройства пользователя
bool ttyname(std::string& name);

}
}
#endif /* NSSOMI_SYSUTILS_H */
