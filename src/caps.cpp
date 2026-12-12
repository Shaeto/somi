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

#include <string.h>
#include <somi/config.h>
#include <somi/logfactory.h>
#include <errno.h>
#include <linux/capability.h>

#ifdef HAVE_SYS_CAPABILITY_H
#include <sys/types.h>
#include <unistd.h>
#include <sys/capability.h>
#include <sys/prctl.h>

// static cap_t capabilities = 0;
// static bool have_capabilities = false;
// static bool use_capabilities = true;
// static unsigned int cap_flags = 0;

#define MOD_CAP_VERSION "somi_cap"

/* log current capabilities */
static void de_debug(void)
{
    char* res;
    ssize_t len;
    cap_t caps;

    if (!(caps = cap_get_proc()))
    {
        somiVLOG_ERR(MOD_CAP_VERSION ": cap_get_proc failed: %s", strerror(errno));
        return;
    }

    if (!(res = cap_to_text(caps, &len)))
    {
        somiVLOG_ERR(MOD_CAP_VERSION ": cap_to_text failed: %s", strerror(errno));
        if (cap_free(caps) < 0)
        {
            somiVLOG_WARN(MOD_CAP_VERSION ": error freeing cap at line %d: %s", __LINE__ - 2, strerror(errno));
        }
        return;
    }

    somiVLOG_DEBUG(MOD_CAP_VERSION ": capabilities '%s'", res);
    cap_free(res);

    if (cap_free(caps) < 0)
    {
        somiVLOG_WARN(MOD_CAP_VERSION ": error freeing cap at line %d: %s", __LINE__ - 2, strerror(errno));
    }
}

static bool setInitialCapabilities()
{
    cap_t cap_d = cap_init();
    if (cap_d != NULL)
    {
        cap_value_t cap_list[] = { CAP_NET_BIND_SERVICE, CAP_SYS_RESOURCE, CAP_SETUID, CAP_SETGID };
        cap_clear(cap_d);

        if (cap_set_flag(cap_d, CAP_PERMITTED, 4, cap_list, CAP_SET) < 0
            || cap_set_flag(cap_d, CAP_EFFECTIVE, 4, cap_list, CAP_SET) < 0)
        {
            somiLOG_ERR("cap_set_flag failed");
            return false;
        }

        if (cap_set_proc(cap_d) == -1)
        {
            somiLOG_ERR("cap_set_proc failed");
            return false;
        }

        if (cap_free(cap_d) == -1)
        {
            somiLOG_ERR("cap_free failed");
            return false;
        }

        if (prctl(PR_SET_KEEPCAPS, 1, 0, 0, 0) < 0)
        {
            somiLOG_ERR("prctl(PR_SET_KEEPCAPS) failed");
            return false;
        }
        prctl(PR_SET_DUMPABLE, 1, 0, 0, 0);
        return true;
    }
    return false;
}

static bool setMinimalCapabilities()
{
    cap_t cap_d = cap_init();

    if (cap_d != NULL)
    {
        cap_value_t cap_list[] = { CAP_NET_BIND_SERVICE, CAP_SYS_RESOURCE };

        cap_clear(cap_d);

        if (cap_set_flag(cap_d, CAP_PERMITTED, 2, cap_list, CAP_SET) < 0
            || cap_set_flag(cap_d, CAP_EFFECTIVE, 2, cap_list, CAP_SET) < 0)
        {
            somiLOG_ERR("cap_set_flag failed");
            return false;
        }

        if (cap_set_proc(cap_d) == -1)
        {
            somiLOG_ERR("cap_set_proc failed");
            return false;
        }

        if (cap_free(cap_d) == -1)
        {
            somiLOG_ERR("cap_free failed");
            return false;
        }

        prctl(PR_SET_DUMPABLE, 1, 0, 0, 0);
        return true;
    }
    return false;
}

bool somi_init_capabilities(int uid, int gid)
{
    if (setInitialCapabilities())
    {
        if (uid >= 0)
        {
            if (gid >= 0)
            {
                if (setgid(static_cast<gid_t>(gid)))
                {
                    somiVLOG_ERR("Can't change effective group ID to %d", gid);
                }
            }
            if (setreuid(static_cast<uid_t>(uid), static_cast<uid_t>(uid)))
            {
                somiVLOG_ERR("Can't change effective user ID to %d", uid);
                return false;
            }

            somiVLOG_DEBUG("system credentials is %u:%u:%u:%u", getuid(), geteuid(), getgid(), getegid());

            setMinimalCapabilities();

            de_debug();
        }
    }
    return true;
}
#else
bool somi_init_capabilities(int uid, int gid)
{
    return false;
}
#endif /* HAVE_SYS_CAPABILITY_H */
