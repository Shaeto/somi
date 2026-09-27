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
#include <dcmtk/oficonv/iconv.h>

#include <string>
#include <functional>
#include <iostream>
#include <fstream>
#include <vector>
#include <cassert>
#include <algorithm>

#ifdef __cplusplus
extern "C"
{
#endif

#include "EXTERN.h"
#include "perl.h"
#include "XSUB.h"

#include "ppport.h"
#ifdef __cplusplus
}
#endif

static char *_log_strncasestr(const char *haystack, size_t haystacklen,
                              const char *needle, size_t needlelen)
{
    if (!haystack || !needle || !haystacklen || !needlelen)
        return NULL;

    int prick = toupper(*needle);

    char c, *front = (char *)haystack;

    while (((c = *front) != '\0') && (haystacklen-- >= needlelen))
    {
        if (toupper(c) == prick)
        {
            if (strncasecmp(front, needle, needlelen) == 0)
            {
                return front;
            }
        }
        front++;
    }
    return NULL;
}

#ifndef HAVE_MEMRCHR

/*
 * Our memrchr() function clone for systems which lack this function. The
 * memrchr() function is like the memchr() function, except that it searches
 * backwards from the end of the n bytes pointed to by s instead of forward
 * from the beginning.
 */

static void *
memrchr(const void *s, int c, size_t n)
{
    if(n > 0)
    {
        const unsigned char *p = (const unsigned char *) s;
        const unsigned char *q = (const unsigned char *) s;

        p += n - 1;

        while(p >= q)
        {
            if(*p == (unsigned char)c)
                return (void *)p;
            p--;
        }
    }
    return NULL;
}
#endif

class SomiLogParser
{
public:
    enum class logline_lvl
    {
        unknown = 0,
        audit = 1,
        error = 3,
        warning = 4,
        notice = 5,
        informational = 6,
        debug = 7
    };

    enum class logline_dir
    {
        unknown = -1,
        in = 0,
        out = 1
    };

    struct logline_meta
    {
        int64_t ts;
        size_t ts_pos, ts_len;
        uint64_t cid;
        size_t cid_pos, cid_len;
        logline_dir dir;
        size_t dir_pos, dir_len;
        logline_lvl lvl;
        size_t lvl_pos, lvl_len;

        logline_meta()
        {
            reset();
        }
        void reset()
        {
            ts = 0;
            ts_pos = 0;
            ts_len = 0;
            cid = 0;
            cid_pos = 0;
            cid_len = 0;
            dir = logline_dir::unknown;
            dir_pos = 0;
            dir_len = 0;
            lvl = logline_lvl::unknown;
        }
    };

public:
    SomiLogParser()
    {
        cache = { 0, 0, 0, 0, 0, 0, 0, 0, 0 };
        time_cache = 0;
    }

    ~SomiLogParser()
    {
    }

    bool ParseTimestamp(const char* line, size_t len, int64_t& t, size_t& ts_pos, size_t& ts_len)
    {
        int year, month, day, hour, minute, second, ms;

        auto matoi10 = [](const char* s_atoi, int max_len, int& found_len)
        {
            int r = 0;
            found_len = 0;
            if (max_len > 0)
            {
                while (max_len-- && *s_atoi >= '0' && *s_atoi <= '9')
                {
                    r *= 10;
                    r += (*s_atoi++) - '0';
                    found_len++;
                }
            }
            else
            {
                while (*s_atoi >= '0' && *s_atoi <= '9')
                {
                    r *= 10;
                    r += (*s_atoi++) - '0';
                    found_len++;
                }
            }
            return r;
        };

        auto p1 = [matoi10, &year, &month, &day, &hour, &minute, &second, &ms](const char* sp) mutable
        {
            int found_len;

            // it will be much faster to use math instead of atoi and friends
            year = matoi10(sp, 4, found_len);
            month = matoi10(sp + 5, 2, found_len);
            day = matoi10(sp + 8, 2, found_len);
            hour = matoi10(sp + 11, 2, found_len);
            minute = matoi10(sp + 14, 2, found_len);
            second = matoi10(sp + 17, 2, found_len);
            if (*(sp + 19) == '.')
            {
                ms = matoi10(sp + 20, 0, found_len);
                found_len += 20;
            }
            else
            {
                ms = 0;
                found_len = 19;
            }
            return found_len;
        };

        auto p2 = [matoi10, &year, &month, &day, &hour, &minute, &second, &ms](const char* sp) mutable
        {
            int found_len;

            // it will be much faster to use math instead of atoi and friends
            year = matoi10(sp, 2, found_len);
            month = matoi10(sp + 3, 2, found_len);
            day = matoi10(sp + 6, 2, found_len);
            hour = matoi10(sp + 9, 2, found_len);
            minute = matoi10(sp + 11, 2, found_len);
            second = matoi10(sp + 15, 2, found_len);
            if (*(sp + 17) == '.')
            {
                ms = matoi10(sp + 18, 0, found_len);
                found_len += 18;
            }
            else
            {
                ms = 0;
                found_len = 17;
            }
            return found_len;
        };

        // is YYYY-mm-dd HH:MM:SS.sss
        auto is_p1 = [](const char* sp, size_t sp_len)
        {
            return (sp_len >= 19) && (*(sp + 4) == '-') && (*(sp + 7) == '-') && (*(sp + 13) == ':') && (*(sp + 16) == ':') ? 1
                                                                                                                            : 0;
        };

        // is YY-mm-dd HH:MM:SS.sss
        auto is_p2 = [](const char* sp, size_t sp_len)
        {
            return (sp_len >= 17) && (*(sp + 2) == '-') && (*(sp + 5) == '-') && (*(sp + 11) == ':') && (*(sp + 14) == ':') ? 1
                                                                                                                            : 0;
        };

        // lets recognise most likely variants
        if (is_p1(line, len))
        {
            // is YYYY-mm-dd HH:MM:SS.sss
            ts_len = p1(line);
            ts_pos = 0;
        }
        else if (is_p2(line, len))
        {
            // is YY-mm-dd HH:MM:SS.sss
            ts_len = p2(line);
            ts_pos = 0;
        }
        else
        {
            const char* br_str = (const char*) memchr(line, '[', len);
            if (br_str)
            {
                size_t br_len = len - (br_str - line);
                if (is_p1(br_str + 1, br_len - 1))
                {
                    ts_len = p1(br_str + 1) + 2;
                    if (ts_len < 21 || *(br_str + ts_len - 1) != ']')
                        return false;
                    ts_pos = br_str - line;
                }
                else if (is_p2(br_str + 1, br_len - 1))
                {
                    ts_len = p2(br_str + 1) + 2;
                    if (ts_len < 19 || *(br_str + ts_len - 1) != ']')
                        return false;
                    ts_pos = br_str - line;
                }
                else
                    return false;
            }
            else
                return false;
        }

        struct tm t1 = {0};
        t1.tm_isdst = -1;  // force to use local timezone setting
        t1.tm_hour = hour;
        t1.tm_min = minute;
        t1.tm_sec = second;
        t1.tm_mday = day;
        t1.tm_mon = month - 1;
        t1.tm_year = year - 1900;
        t = caching_mktime(&t1) * 1000 + ms;

        return true;
    }

    bool ParseCID(const char* line, size_t len, uint64_t& cid, size_t& cid_pos, size_t& cid_len)
    {
        auto matoi10 = [](const char* s_atoi, size_t max_len, int& found_len)
        {
            uint64_t r = 0;
            found_len = 0;
            if (max_len > 0)
            {
                while (max_len-- && *s_atoi >= '0' && *s_atoi <= '9')
                {
                    r *= 10;
                    r += (*s_atoi++) - '0';
                    found_len++;
                }
            }
            else
            {
                while (*s_atoi >= '0' && *s_atoi <= '9')
                {
                    r *= 10;
                    r += (*s_atoi++) - '0';
                    found_len++;
                }
            }
            return r;
        };

        const char* cid_str = (const char*) memmem(line, len, "CID: ", 5);
        if (!cid_str)
            return false;

        int found_len;

        cid = matoi10(cid_str + 5, len - (cid_str - line) - 5, found_len);

        if (found_len == 0)
            return false;

        cid_pos = (cid_str - line);
        cid_len = found_len + 5;

        return true;
    }

    // dir == true - IN, false - OUT
    // return false if direction is not available
    bool ParseDIR(const char* s, size_t len, logline_dir& dir, size_t& dir_pos, size_t& dir_len)
    {
        if (*s == 'I' && *(s + 1) == 'N' && *(s + 2) == ' ')
        {
            dir = logline_dir::in;
            dir_pos = 0;
            dir_len = 2;
        }
        else if (*s == 'O' && *(s + 1) == 'U' && *(s + 2) == 'T' && *(s + 3) == ' ')
        {
            dir = logline_dir::out;
            dir_pos = 0;
            dir_len = 3;
        }
        else
        {
            const char* substr = (const char*) memmem(s, len, "DIR: ", 5);
            if (!substr)
            {
                return false;
            }
            dir_pos = (substr - s);

            if (*(substr + 5) == 'O')
            {
                if (*(substr + 6) == 'U' && *(substr + 7) == 'T')
                {
                    dir = logline_dir::out;
                    dir_len = 8;
                }
            }
            else
            {
                if (*(substr + 6) == 'N')
                {
                    dir = logline_dir::in;
                    dir_len = 7;
                }
            }
        }

        return dir_len ? true : false;
    }

    bool ParseLevel(const char* s, size_t len, logline_lvl& lvl, size_t& lvl_pos, size_t& lvl_len)
    {
        lvl = logline_lvl::unknown;

        const char* substr = (const char*) memmem(s, len, "Level: ", 7);
        if (!substr)
        {
            const char *sa = s, *sb = NULL;

            while (len >= 6 && (sb = (const char*) memchr(sa, '[', len)))
            {
                len -= (sb - s) + 1;
                sa = sb + 1;

                // use lazy parser
                switch (toupper(sa[0]))
                {
                    case 'A':
                        lvl = logline_lvl::audit;
                        break;
                    case 'E':
                        lvl = logline_lvl::error;
                        break;
                    case 'W':
                        lvl = logline_lvl::warning;
                        break;
                    case 'N':
                        lvl = logline_lvl::notice;
                        break;
                    case 'I':
                        lvl = logline_lvl::informational;
                        break;
                    case 'D':
                        lvl = logline_lvl::debug;
                        break;
                }
                if (lvl != logline_lvl::unknown)
                {
                    const char* se = (const char*) memchr(sa, ']', len);
                    if (se)
                    {
                        lvl_pos = sb - s;
                        lvl_len = se - s + 1;
                        return true;
                    }
                }
            }
            return false;
        }

        lvl_pos = (substr - s);
        size_t sk = lvl_pos + 7;

        while (sk < len)
        {
            char c = s[sk];
            if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'))
            {
                sk++;
            }
            else
                break;
        }

        lvl_len = sk - lvl_pos;

        if (lvl_len < 8)
            return false;

        // use lazy parser
        switch (s[lvl_pos + 7])
        {
            case 'A':
                lvl = logline_lvl::audit;
                break;
            case 'E':
                lvl = logline_lvl::error;
                break;
            case 'W':
                lvl = logline_lvl::warning;
                break;
            case 'N':
                lvl = logline_lvl::notice;
                break;
            case 'I':
                lvl = logline_lvl::informational;
                break;
            case 'D':
                lvl = logline_lvl::debug;
                break;
            default:
                return false;
        }
        return true;
    }

#define SOMI_LOG_PARSER_BUFFER_SIZE 65535
#define SOMI_LOG_MAX_MESSAGE_LEN 65535
#define SOMI_LOG_MIN_LINE_LEN 20
#define SOMI_LOG_MAX_LINE_LEN 4096
#define SOMI_LOG_MAX_FIND_TEXT_LEN 128
#define SOMI_OFF_FIND_BUF_SIZE 4096

#if SOMI_OFF_FIND_BUF_SIZE > SOMI_LOG_PARSER_BUFFER_SIZE
#error SOMI_OFF_FIND_BUF_SIZE should be less than SOMI_LOG_PARSER_BUFFER_SIZE
#endif

    int ParseLOG(const char* file_name,
        bool binary_search,
        bool use_start_time,
        int64_t req_start_time,
        bool use_end_time,
        int64_t req_end_time,
        bool parse_cid,
        bool use_cid,
        uint64_t req_cid,
        bool parse_dir,
        bool use_dir,
        logline_dir req_dir,
        bool parse_lvl,
        bool use_lvl,
        logline_lvl req_lvl,
        bool use_text,
        std::string req_text,
        std::function<bool(const logline_meta&, const char*, size_t)> line_pusher)
    {
        // Затруднение? Товарищ Хлебовводов, устраните.
        if (use_start_time && use_end_time && req_start_time > req_end_time)
            return 0;

        int fin = ::open(file_name, O_RDONLY);
        if (fin < 0)
            return ENOENT;

        // use old programming style to (try) keep data in L1 cache
        char buffer[SOMI_LOG_PARSER_BUFFER_SIZE];
        size_t req_text_len_local = 0;
        char req_text_local[256];

        const size_t nlines = 1 + (SOMI_LOG_PARSER_BUFFER_SIZE / SOMI_LOG_MIN_LINE_LEN);
        struct
        {
            logline_meta a;
            bool matched;
            size_t start;
            size_t len;
            size_t lines;
        } messages[nlines];

        char partial_line[SOMI_LOG_MAX_LINE_LEN + 1];
        size_t partial_line_len = 0;

        struct
        {
            logline_meta a;
            bool matched;
            size_t lines;
            std::string m;
        } prev_message;

        prev_message.a.ts = 0;
        prev_message.a.ts_pos = 0;
        prev_message.a.ts_len = 0;
        prev_message.a.cid = 0;
        prev_message.a.cid_pos = 0;
        prev_message.a.cid_len = 0;
        prev_message.a.dir = logline_dir::unknown;
        prev_message.a.dir_pos = 0;
        prev_message.a.dir_len = 0;
        prev_message.a.lvl = logline_lvl::unknown;
        prev_message.matched = false;
        prev_message.lines = 0;

        if (use_text)
        {
            if (req_text.length())
            {
                strncpy(req_text_local, req_text.c_str(), sizeof(req_text_local) - 1);
                req_text_local[sizeof(req_text_local) - 1] = 0;
                req_text_len_local = req_text.length();
                if (req_text_len_local > (sizeof(req_text_local) - 1))
                    req_text_len_local = sizeof(req_text_local) - 1;
            }
            else
            {
                use_text = false;
            }
        }

        // read file block by block
        ssize_t bytes;

        off_t messages_beginning_offset = 0;

        if ((use_start_time || use_end_time) && binary_search)
        {
            struct _bin_search_record
            {
                logline_meta a;
                bool valid;
                off_t pos;

                _bin_search_record()
                {
                    valid = false;
                    pos = 0;
                }
            } n[3];

            off_t file_size = lseek(fin, (off_t) 0, SEEK_END);
            lseek(fin, (off_t) messages_beginning_offset, SEEK_SET);

            if (file_size > SOMI_LOG_PARSER_BUFFER_SIZE)
            {
                // get timestamp of the first message
                {
                    bytes = read(fin, buffer, SOMI_OFF_FIND_BUF_SIZE);
                    if (bytes > 0)
                    {
                        const char* p_str_start = buffer;
                        ssize_t n_buf_len = bytes;
                        while (n_buf_len > 0)
                        {
                            const char* p_str_eol = (char*) memchr((void*) p_str_start, '\n', n_buf_len);
                            if (p_str_eol)
                            {
                                // pointer to current string
                                const char* pstr = p_str_start;
                                // calculate string length
                                size_t n_str_len = (p_str_eol - p_str_start);

                                // prepare variables for next loop iteration
                                p_str_start = p_str_eol + 1;
                                n_buf_len = bytes - (p_str_start - buffer);

                                int r = _is_start_line(n[0].a,
                                    pstr,
                                    n_str_len,
                                    false,
                                    0,
                                    false,
                                    0,
                                    false,
                                    false,
                                    0,
                                    false,
                                    false,
                                    logline_dir::unknown,
                                    false,
                                    false,
                                    logline_lvl::unknown);

                                if (r == 1)
                                {
                                    n[0].pos = 0;
                                    n[0].valid = true;
                                    break;
                                }
                            }
                            else
                            {
                                n_buf_len = 0;
                            }
                        }
                    }
                }

                if (n[0].valid)
                {
                    // get timestamp of the last message

                    off_t end_pos = lseek(fin, (off_t) -SOMI_OFF_FIND_BUF_SIZE, SEEK_END);
                    if (end_pos > 0)
                    {
                        bytes = read(fin, buffer, SOMI_OFF_FIND_BUF_SIZE);
                        if (bytes > 2)
                        {
                            ssize_t n_buf_len = bytes - 1;
                            while (n_buf_len > 0)
                            {
                                const char* p_str_end = (char*) memrchr((void*) buffer, '\n', n_buf_len);
                                if (p_str_end)
                                {
                                    // pointer to current string
                                    const char* pstr = p_str_end + 1;
                                    // calculate string length
                                    size_t n_str_len = n_buf_len - (pstr - buffer);

                                    // prepare variables for next loop iteration
                                    n_buf_len = (p_str_end - buffer);

                                    int r = _is_start_line(n[2].a,
                                        pstr,
                                        n_str_len,
                                        false,
                                        0,
                                        false,
                                        0,
                                        false,
                                        false,
                                        0,
                                        false,
                                        false,
                                        logline_dir::unknown,
                                        false,
                                        false,
                                        logline_lvl::unknown);

                                    if (r == 1)
                                    {
                                        n[2].valid = true;
                                        n[2].pos = end_pos + n_buf_len + 1;
                                        break;
                                    }
                                }
                                else
                                {
                                    n_buf_len = 0;
                                }
                            }
                        }
                    }
                }
            }

            if (n[0].valid && n[2].valid && (n[2].pos > n[0].pos) && ((n[2].pos - n[0].pos) > SOMI_LOG_PARSER_BUFFER_SIZE))
            {
                if (use_start_time && req_start_time > n[2].a.ts)
                {
                    ::close(fin);
                    return 0;
                }

                if (use_end_time && req_end_time < n[0].a.ts)
                {
                    ::close(fin);
                    return 0;
                }

                if (use_start_time)
                {
                    while ((n[2].pos > n[0].pos) && ((n[2].pos - n[0].pos) > SOMI_LOG_PARSER_BUFFER_SIZE))
                    {
                        off_t npos = n[0].pos + (n[2].pos - n[0].pos) / 2;

                        if ((npos - n[0].pos) > SOMI_OFF_FIND_BUF_SIZE && (n[2].pos - npos) > SOMI_OFF_FIND_BUF_SIZE)
                        {
                            if (lseek(fin, npos, SEEK_SET) < 0)
                                break;

                            n[1].valid = false;
                            bytes = read(fin, buffer, SOMI_OFF_FIND_BUF_SIZE);
                            if (bytes > 0)
                            {
                                const char* p_str_start = buffer;
                                ssize_t n_buf_len = bytes;
                                while (n_buf_len > 0)
                                {
                                    const char* p_str_eol = (char*) memchr((void*) p_str_start, '\n', n_buf_len);
                                    if (p_str_eol)
                                    {
                                        // pointer to current string
                                        const char* pstr = p_str_start;
                                        // calculate string length
                                        size_t n_str_len = (p_str_eol - p_str_start);

                                        // prepare variables for next loop iteration
                                        p_str_start = p_str_eol + 1;
                                        n_buf_len = bytes - (p_str_start - buffer);

                                        int r = _is_start_line(n[1].a,
                                            pstr,
                                            n_str_len,
                                            false,
                                            0,
                                            false,
                                            0,
                                            false,
                                            false,
                                            0,
                                            false,
                                            false,
                                            logline_dir::unknown,
                                            false,
                                            false,
                                            logline_lvl::unknown);

                                        if (r == 1)
                                        {
                                            n[1].pos = npos + bytes - n_buf_len;
                                            n[1].valid = true;
                                            break;
                                        }
                                    }
                                    else
                                    {
                                        n_buf_len = 0;
                                    }
                                }
                                if (!n[1].valid)
                                    break;
                                if (req_start_time > n[1].a.ts)
                                {
                                    n[0] = n[1];
                                }
                                else
                                {
                                    n[2] = n[1];
                                }
                            }
                        }
                    }
                }
                messages_beginning_offset = n[0].pos;
            }
            lseek(fin, (off_t) messages_beginning_offset, SEEK_SET);
        }

        bool exit_parser = false, stop_push = false;

        // read file data block by block
        while (!exit_parser && (bytes = read(fin, buffer, sizeof(buffer))) > 0)
        {
            const char* p_str_start = buffer;
            ssize_t n_buf_len = bytes, msg_num = 0;

            // iterate over all lines inside the block
            while (!exit_parser && n_buf_len > 0)
            {
                // find end of line
                const char* p_str_eol = (char*) memchr((void*) p_str_start, '\n', n_buf_len);
                if (p_str_eol)
                {
                    // pointer to current string
                    const char* pstr = p_str_start;
                    // calculate string length
                    size_t n_str_len = (p_str_eol - p_str_start);

                    // prepare variables for next loop iteration
                    p_str_start = p_str_eol + 1;
                    n_buf_len = bytes - (p_str_start - buffer);

                    if (partial_line_len)
                    {
                        // we received last part of very long (multi buffer) string
                        // this can occurs only once per buffer at beginning
                        size_t max_new_part_size = sizeof(partial_line) - partial_line_len;
                        max_new_part_size = (max_new_part_size > n_str_len) ? n_str_len : max_new_part_size;

                        if (max_new_part_size != 0)
                        {
                            memcpy((partial_line + partial_line_len), pstr, max_new_part_size);
                            partial_line_len += max_new_part_size;
                        }
                        int r = _is_start_line(messages[msg_num].a,
                            partial_line,
                            partial_line_len,
                            use_start_time,
                            req_start_time,
                            use_end_time,
                            req_end_time,
                            parse_cid,
                            use_cid,
                            req_cid,
                            parse_dir,
                            use_dir,
                            req_dir,
                            parse_lvl,
                            use_lvl,
                            req_lvl);
                        switch (r)
                        {
                            case -2:
                                // not a start line of the log message
                                // if possible append it to last saved message (from previous file chunk)
                                if (prev_message.lines && (prev_message.m.length() + 1) < SOMI_LOG_MAX_MESSAGE_LEN)
                                {
                                    prev_message.m.append("\n", 1);
                                    prev_message.m.append(partial_line, partial_line_len);
                                    prev_message.lines++;
                                }
                                else
                                {
                                    // drop this line
                                }
                                break;
                            case 0:
                            // does not match some of criteries
                            case 1:
                                // it is okay
                                if (prev_message.lines)
                                {
                                    if (prev_message.matched)
                                    {
                                        // memmem(prev_message.m.c_str(), prev_message.m.length(), req_text_local,
                                        // req_text_len_local)
                                        if (!use_text
                                            || _log_strncasestr(prev_message.m.c_str(),
                                                prev_message.m.length(),
                                                req_text_local,
                                                req_text_len_local))
                                        {
                                            if (!line_pusher(prev_message.a, prev_message.m.c_str(), prev_message.m.length()))
                                            {
                                                stop_push = true;
                                                exit_parser = true;
                                                continue;
                                            }
                                        }
                                    }
                                }
                                prev_message.a = messages[msg_num].a;
                                prev_message.matched = r == 1;
                                prev_message.lines = 1;
                                prev_message.m.assign(partial_line, partial_line_len);
                                break;
                            case -1:
                            default:
                                // stop parsing
                                exit_parser = true;
                                continue;
                        }
                        partial_line_len = 0;
                        continue;
                    }

                    if (n_str_len < SOMI_LOG_MIN_LINE_LEN)
                    {
                        // line is too short to contain timestamp

                        if (msg_num == 0)
                        {
                            if (prev_message.lines)
                            {
                                // append it to previous message
                                prev_message.m.append("\n", 1);
                                prev_message.m.append(pstr, n_str_len);
                                // increase counter for number of lines in buffer
                                prev_message.lines++;
                            }
                        }
                        else
                        {
                            // line is too short to contain timestamp
                            // append it to previous message
                            messages[msg_num - 1].len += n_str_len + 1;
                            // increase counter for number of lines in buffer
                            messages[msg_num - 1].lines++;
                        }
                        // go to next line
                        continue;
                    }

                    int r = _is_start_line(messages[msg_num].a,
                        pstr,
                        n_str_len,
                        use_start_time,
                        req_start_time,
                        use_end_time,
                        req_end_time,
                        parse_cid,
                        use_cid,
                        req_cid,
                        parse_dir,
                        use_dir,
                        req_dir,
                        parse_lvl,
                        use_lvl,
                        req_lvl);
                    switch (r)
                    {
                        case -2:
                            // not a start line of the log message
                            if (msg_num == 0)
                            {
                                if (prev_message.lines && (prev_message.m.length() + 1) < SOMI_LOG_MAX_MESSAGE_LEN)
                                {
                                    // append it to previous message
                                    prev_message.m.append("\n", 1);
                                    prev_message.m.append(pstr, n_str_len);
                                    // increase counter for number of lines in buffer
                                    prev_message.lines++;
                                }
                                else
                                {
                                    // drop this line
                                }
                            }
                            else
                            {
                                // append it to last message
                                messages[msg_num - 1].len += n_str_len + 1;
                                // increase counter for number of lines in buffer
                                messages[msg_num - 1].lines++;
                            }
                            break;
                        case 0:
                        case 1:
                            if (prev_message.lines)
                            {
                                if (prev_message.matched)
                                {
                                    // memmem(prev_message.m.c_str(), prev_message.m.length(), req_text_local,
                                    // req_text_len_local)
                                    if (!use_text
                                        || _log_strncasestr(prev_message.m.c_str(),
                                            prev_message.m.length(),
                                            req_text_local,
                                            req_text_len_local))
                                    {
                                        if (!line_pusher(prev_message.a, prev_message.m.c_str(), prev_message.m.length()))
                                        {
                                            stop_push = true;
                                            exit_parser = true;
                                            continue;
                                        }
                                    }
                                }
                                prev_message.lines = 0;
                            }
                            messages[msg_num].len = n_str_len;
                            messages[msg_num].start = (pstr - buffer);
                            messages[msg_num].lines = 1;
                            messages[msg_num].matched = r == 1;
                            msg_num++;
                            break;
                        case -1:
                        default:
                            // stop parsing
                            exit_parser = true;
                    }
                }
                else
                {
                    ssize_t max_new_part_size = sizeof(partial_line) - partial_line_len;
                    max_new_part_size = (max_new_part_size > n_buf_len) ? n_buf_len : max_new_part_size;

                    if (max_new_part_size != 0)
                    {
                        memcpy((partial_line + partial_line_len), p_str_start, max_new_part_size);
                        partial_line_len += max_new_part_size;
                    }
                    n_buf_len = 0;
                }
            }

            if (!stop_push && msg_num)
            {
                for (ssize_t i = 0; i < (msg_num - 1); i++)
                {
                    if (messages[i].matched)
                    {
                        // memmem(buffer + messages[i].start, messages[i].len, req_text_local, req_text_len_local)
                        if (!use_text
                            || _log_strncasestr(
                                buffer + messages[i].start, messages[i].len, req_text_local, req_text_len_local))
                        {
                            if (!line_pusher(messages[i].a, buffer + messages[i].start, messages[i].len))
                            {
                                stop_push = true;
                                break;
                            }
                        }
                    }
                }
                prev_message.a = messages[msg_num - 1].a;
                prev_message.m.assign(buffer + messages[msg_num - 1].start, messages[msg_num - 1].len);
                prev_message.lines = messages[msg_num - 1].lines;
                prev_message.matched = messages[msg_num - 1].matched;
            }
        }

        if (!stop_push && prev_message.m.length() && prev_message.lines >= 1)
        {
            if (prev_message.matched)
            {
                // memmem(prev_message.m.c_str(), prev_message.m.length(), req_text_local, req_text_len_local)
                if (!use_text
                    || _log_strncasestr(prev_message.m.c_str(), prev_message.m.length(), req_text_local, req_text_len_local))
                {
                    line_pusher(prev_message.a, prev_message.m.c_str(), prev_message.m.length());
                }
            }
        }
        ::close(fin);

        return 0;
    }

    // внимание для этого метода req_start_time и req_end_time действуют наоборот задавая окно в противоположном направлении
    int ParseLOGReverse(const char* file_name,
        bool binary_search,
        bool use_start_time,
        int64_t req_start_time,
        bool use_end_time,
        int64_t req_end_time,
        bool parse_cid,
        bool use_cid,
        uint64_t req_cid,
        bool parse_dir,
        bool use_dir,
        logline_dir req_dir,
        bool parse_lvl,
        bool use_lvl,
        logline_lvl req_lvl,
        bool use_text,
        std::string req_text,
        std::function<bool(const logline_meta&, const char*, size_t)> line_pusher)
    {
        if (use_start_time && use_end_time && req_start_time < req_end_time)
            return 0;

        int fin = ::open(file_name, O_RDONLY);
        if (fin < 0)
            return ENOENT;

        // use old programming style to (try) keep data in L1 cache
        char buffer[SOMI_LOG_PARSER_BUFFER_SIZE];
        size_t req_text_len_local = 0;
        char req_text_local[256];

        std::string next_message;

        next_message.reserve(65536);

        if (use_text)
        {
            if (req_text.length())
            {
                strncpy(req_text_local, req_text.c_str(), sizeof(req_text_local) - 1);
                req_text_local[sizeof(req_text_local) - 1] = 0;
                req_text_len_local = req_text.length();
                if (req_text_len_local > (sizeof(req_text_local) - 1))
                    req_text_len_local = sizeof(req_text_local) - 1;
            }
            else
            {
                use_text = false;
            }
        }

        // read file block by block
        ssize_t bytes;

        off_t file_size = lseek(fin, (off_t) 0, SEEK_END);
        off_t messages_beginning_offset = file_size;

        if ((use_start_time || use_end_time) && binary_search)
        {
            struct _bin_search_record
            {
                logline_meta a;
                bool valid;
                off_t pos;

                _bin_search_record()
                {
                    valid = false;
                    pos = 0;
                }
            } n[3];

            lseek(fin, (off_t) 0, SEEK_SET);

            if (file_size > SOMI_LOG_PARSER_BUFFER_SIZE)
            {
                // get timestamp of the first message
                {
                    bytes = read(fin, buffer, SOMI_OFF_FIND_BUF_SIZE);
                    if (bytes > 0)
                    {
                        const char* p_str_start = buffer;
                        ssize_t n_buf_len = bytes;
                        while (n_buf_len > 0)
                        {
                            const char* p_str_eol = (char*) memchr((void*) p_str_start, '\n', n_buf_len);
                            if (p_str_eol)
                            {
                                // pointer to current string
                                const char* pstr = p_str_start;
                                // calculate string length
                                size_t n_str_len = (p_str_eol - p_str_start);

                                // prepare variables for next loop iteration
                                p_str_start = p_str_eol + 1;
                                n_buf_len = bytes - (p_str_start - buffer);

                                int r = _is_start_line(n[0].a,
                                    pstr,
                                    n_str_len,
                                    false,
                                    0,
                                    false,
                                    0,
                                    false,
                                    false,
                                    0,
                                    false,
                                    false,
                                    logline_dir::unknown,
                                    false,
                                    false,
                                    logline_lvl::unknown);

                                if (r == 1)
                                {
                                    n[0].pos = 0;
                                    n[0].valid = true;
                                    break;
                                }
                            }
                            else
                            {
                                n_buf_len = 0;
                            }
                        }
                    }
                }

                if (n[0].valid)
                {
                    // get timestamp of the last message

                    off_t end_pos = lseek(fin, (off_t) -SOMI_OFF_FIND_BUF_SIZE, SEEK_END);
                    if (end_pos > 0)
                    {
                        bytes = read(fin, buffer, SOMI_OFF_FIND_BUF_SIZE);
                        if (bytes > 2)
                        {
                            ssize_t n_buf_len = bytes - 1;
                            while (n_buf_len > 0)
                            {
                                const char* p_str_end = (char*) memrchr((void*) buffer, '\n', n_buf_len);
                                if (p_str_end)
                                {
                                    // pointer to current string
                                    const char* pstr = p_str_end + 1;
                                    // calculate string length
                                    size_t n_str_len = n_buf_len - (pstr - buffer);

                                    // prepare variables for next loop iteration
                                    n_buf_len = (p_str_end - buffer);

                                    int r = _is_start_line(n[2].a,
                                        pstr,
                                        n_str_len,
                                        false,
                                        0,
                                        false,
                                        0,
                                        false,
                                        false,
                                        0,
                                        false,
                                        false,
                                        logline_dir::unknown,
                                        false,
                                        false,
                                        logline_lvl::unknown);

                                    if (r == 1)
                                    {
                                        n[2].valid = true;
                                        n[2].pos = end_pos + n_buf_len + 1;
                                        break;
                                    }
                                }
                                else
                                {
                                    n_buf_len = 0;
                                }
                            }
                        }
                    }
                }
            }

            if (n[0].valid && n[2].valid && (n[2].pos > n[0].pos) && ((n[2].pos - n[0].pos) > SOMI_LOG_PARSER_BUFFER_SIZE))
            {
                // краевые точки данного лога известны, проверяем условия подходит ли он нам
                if (use_start_time && req_start_time < n[0].a.ts)
                {
                    ::close(fin);
                    return 0;
                }

                if (use_end_time && req_end_time > n[2].a.ts)
                {
                    ::close(fin);
                    return 0;
                }

                if (use_start_time)
                {
                    // ищем первое сообщение подходящее для начала окна
                    // если совсем точно то ищем блок в или за которым оно находится
                    while ((n[2].pos > n[0].pos) && ((n[2].pos - n[0].pos) > SOMI_LOG_PARSER_BUFFER_SIZE))
                    {
                        off_t npos = n[0].pos + (n[2].pos - n[0].pos) / 2;

                        if (lseek(fin, npos, SEEK_SET) < 0)
                            break;

                        n[1].valid = false;
                        bytes = read(fin, buffer, SOMI_OFF_FIND_BUF_SIZE);
                        if (bytes > 0)
                        {
                            const char* p_str_start = buffer;
                            ssize_t n_buf_len = bytes;
                            while (n_buf_len > 0)
                            {
                                const char* p_str_eol = (char*) memchr((void*) p_str_start, '\n', n_buf_len);
                                if (p_str_eol)
                                {
                                    // pointer to current string
                                    const char* pstr = p_str_start;
                                    // calculate string length
                                    size_t n_str_len = (p_str_eol - p_str_start);

                                    // prepare variables for next loop iteration
                                    p_str_start = p_str_eol + 1;
                                    n_buf_len = bytes - (p_str_start - buffer);

                                    int r = _is_start_line(n[1].a,
                                        pstr,
                                        n_str_len,
                                        false,
                                        0,
                                        false,
                                        0,
                                        false,
                                        false,
                                        0,
                                        false,
                                        false,
                                        logline_dir::unknown,
                                        false,
                                        false,
                                        logline_lvl::unknown);

                                    if (r == 1)
                                    {
                                        n[1].pos = npos + bytes - n_buf_len;
                                        n[1].valid = true;
                                        break;
                                    }
                                }
                                else
                                {
                                    n_buf_len = 0;
                                }
                            }
                            if (!n[1].valid)
                                break;
                            if (req_start_time >= n[1].a.ts)
                            {
                                n[0] = n[1];
                            }
                            else
                            {
                                n[2] = n[1];
                            }
                        }
                    }
                }
                messages_beginning_offset = n[2].pos;
            }
        }

        lseek(fin, (off_t) messages_beginning_offset, SEEK_SET);

        bool exit_parser = false, stop_push = false;

        // read file data block by block
        while (!exit_parser)
        {
            bytes = messages_beginning_offset > sizeof(buffer) ? sizeof(buffer) : messages_beginning_offset;
            if (bytes == 0)
                break;

            if (lseek(fin, (off_t) messages_beginning_offset - bytes, SEEK_SET) != (off_t) (messages_beginning_offset - bytes))
                break;
            messages_beginning_offset -= bytes;

            bytes = read(fin, buffer, bytes);
            if (bytes <= 0)
                break;

            ssize_t n_buf_len = bytes;

            // iterate over all lines inside the block
            unsigned int count = 0;
            while (!exit_parser && n_buf_len > 0)
            {
                count++;

                // find end of the previous line
                const char* p_str_eol = (char*) memrchr(buffer, '\n', n_buf_len);

                // pointer to current string
                const char* pstr;
                // current string length
                size_t n_str_len;

                if (p_str_eol)
                {
                    // конец строки найден
                    pstr = p_str_eol + 1;
                    n_str_len = (buffer + n_buf_len - pstr);

                    // prepare variables for next loop iteration
                    n_buf_len = p_str_eol - buffer;
                }
                else
                {
                    // конеца строки нет, то есть мы упёрлись в начало буфера
                    pstr = buffer;
                    n_str_len = n_buf_len;

                    // prepare variables for next loop iteration
                    n_buf_len = 0;

                    // начала строки не обнаружено, нужно сохранить для следующе итерации
                    if (n_str_len)
                    {
                        // защита от переполнения памяти ложными записями
                        if ((next_message.length() + n_str_len) > SOMI_LOG_MAX_MESSAGE_LEN)
                        {
                            size_t newlen = (next_message.length() + n_str_len) - SOMI_LOG_MAX_MESSAGE_LEN;
                            next_message.resize(newlen < next_message.length() ? next_message.length() - newlen : 0);
                        }
                        next_message.insert(0, pstr, n_str_len);
                    }

                    if (messages_beginning_offset)
                        // крутить цикл чтения дальше имеет смысл если смещение в файле ещё позволяет
                        // если же мы в начале файла то пусть парсер работает с тем что есть
                        continue;
                }

                if (next_message.length())
                {
                    // уже идет накопление кусков строки

                    if (count > 1)
                    {
                        if ((next_message.length() + 1) > SOMI_LOG_MAX_MESSAGE_LEN)
                            next_message.resize(next_message.length() - 1);

                        next_message.insert(0, "\n", 1);
                    }

                    if (n_str_len > 0)
                    {
                        // защита от переполнения памяти ложными записями
                        if ((next_message.length() + n_str_len) > SOMI_LOG_MAX_MESSAGE_LEN)
                        {
                            size_t newlen = (next_message.length() + n_str_len) - SOMI_LOG_MAX_MESSAGE_LEN;
                            next_message.resize(newlen < next_message.length() ? next_message.length() - newlen : 0);
                        }
                        next_message.insert(0, pstr, n_str_len);
                    }

                    if (next_message.length() < SOMI_LOG_MIN_LINE_LEN)
                    {
                        // line is too short to contain timestamp

                        // go to next line
                        continue;
                    }

                    logline_meta message_attrs;
                    int r = _is_start_line_reverse(message_attrs,
                        next_message.c_str(),
                        next_message.length(),
                        use_start_time,
                        req_start_time,
                        use_end_time,
                        req_end_time,
                        parse_cid,
                        use_cid,
                        req_cid,
                        parse_dir,
                        use_dir,
                        req_dir,
                        parse_lvl,
                        use_lvl,
                        req_lvl);
                    switch (r)
                    {
                        case -2:
                            // not a start line of the log message
                            break;
                        case 0:
                            // detected as a message but id does not match one of criteries
                            next_message.clear();
                            // go to next line
                            break;
                        case 1:
                            if (!use_text
                                || _log_strncasestr(
                                    next_message.c_str(), next_message.length(), req_text_local, req_text_len_local))
                            {
                                if (!line_pusher(message_attrs, next_message.c_str(), next_message.length()))
                                {
                                    stop_push = true;
                                    exit_parser = true;
                                }
                            }
                            next_message.clear();
                            break;
                        case -1:
                        default:
                            // stop parsing
                            exit_parser = true;
                    }
                }
                else
                {
                    // возможно строка целиком в буфере

                    if (n_str_len < SOMI_LOG_MIN_LINE_LEN)
                    {
                        // line is too short to contain timestamp

                        if (count > 1)
                            next_message.insert(0, "\n", 1);

                        if (n_str_len > 0)
                            next_message.insert(0, pstr, n_str_len);

                        // go to next line
                        continue;
                    }

                    logline_meta message_attrs;
                    int r = _is_start_line_reverse(message_attrs,
                        pstr,
                        n_str_len,
                        use_start_time,
                        req_start_time,
                        use_end_time,
                        req_end_time,
                        parse_cid,
                        use_cid,
                        req_cid,
                        parse_dir,
                        use_dir,
                        req_dir,
                        parse_lvl,
                        use_lvl,
                        req_lvl);
                    switch (r)
                    {
                        case -2:
                            // not a start line of the log message
                            next_message.insert(0, pstr, n_str_len);
                            break;
                        case 0:
                            // detected as a message but id does not match one of criteries
                            // go to next line
                            break;
                        case 1:
                            if (!use_text || _log_strncasestr(pstr, n_str_len, req_text_local, req_text_len_local))
                            {
                                if (!line_pusher(message_attrs, pstr, n_str_len))
                                {
                                    stop_push = true;
                                    exit_parser = true;
                                }
                            }
                            break;
                        case -1:
                        default:
                            // stop parsing
                            exit_parser = true;
                    }
                }
            }
        }
        ::close(fin);

        if (!stop_push && next_message.length()) {}

        return 0;
    }

protected:
    time_t caching_mktime(struct tm* tm)
    {
        time_t result;
        time_t hmsarg;

        /* the epoch time portion of the request */
        hmsarg = 3600 * tm->tm_hour + 60 * tm->tm_min + tm->tm_sec;

        if (cache.tm_mday == tm->tm_mday && cache.tm_mon == tm->tm_mon && cache.tm_year == tm->tm_year)
        {
            /* cached - just add h,m,s from request to midnight */
            result = time_cache + hmsarg;

            /* Obscure, but documented, return value: only this value in arg struct.
             *
             * BUG: dst switchover was computed by mktime_real() for time 00:00:00
             * of arg day. So this return value WILL be wrong for switchover days
             * after the switchover occurs.  There is no clean way to detect this
             * situation in stock glibc.  This bug will be reflected in unit test
             * until fixed.  See also github issues #1 and #2.
             */
            tm->tm_isdst = cache.tm_isdst;
        }
        else
        {
            /* not cached - recompute midnight on requested day */
            cache.tm_isdst = tm->tm_isdst;
            cache.tm_mday = tm->tm_mday;
            cache.tm_mon = tm->tm_mon;
            cache.tm_year = tm->tm_year;
            time_cache = mktime(&cache);
            tm->tm_isdst = cache.tm_isdst;

            result = (-1 == time_cache) ? -1 : time_cache + hmsarg;
        }

        return result;
    }

    // return
    //    -2: timestamp can't be parsed
    //    -1: stop parsing we are outside of the required time period
    //     0: log line does not match search criteries
    //     1: log line is okay
    inline int _is_start_line(logline_meta& meta,
        const char* s,
        size_t len,
        const bool& use_start_time,
        const int64_t& req_start_time,
        const bool& use_end_time,
        const int64_t& req_end_time,
        const bool& parse_cid,
        const bool& use_cid,
        const uint64_t& req_cid,
        const bool& parse_dir,
        const bool& use_dir,
        const logline_dir& req_dir,
        const bool& parse_lvl,
        const bool& use_lvl,
        const logline_lvl& req_lvl)
    {
        if (!ParseTimestamp(s, len, meta.ts, meta.ts_pos, meta.ts_len))
            return -2;

        if (use_start_time && meta.ts < req_start_time)
            return 0;

        if (use_end_time && meta.ts > req_end_time)
        {
            return -1;
        }

        if (meta.ts_pos == 0)
        {
            // optimization, obvious case - we can move to end of timestamp, good ?
            // in case of millions of lines we will save a lot of cpu time
            s += meta.ts_len;
            len -= meta.ts_len;
        }

        if (parse_lvl)
        {
            if (ParseLevel(s, len, meta.lvl, meta.lvl_pos, meta.lvl_len))
            {
                if (use_lvl && meta.lvl > req_lvl)
                    return 0;

                if (meta.lvl_pos <= 2)
                {
                    // optimization, move behind level tag
                    s += meta.lvl_pos + meta.lvl_len;
                    len -= meta.lvl_pos + meta.lvl_len;
                }
            }
            else
            {
                if (use_lvl)
                    return 0;
                meta.lvl = logline_lvl::unknown;
                meta.lvl_pos = 0;
                meta.lvl_len = 0;
            }
        }
        else
        {
            meta.lvl = logline_lvl::unknown;
            meta.lvl_pos = 0;
            meta.lvl_len = 0;
        }

        if (parse_cid)
        {
            if (ParseCID(s, len, meta.cid, meta.cid_pos, meta.cid_len))
            {
                if (use_cid && req_cid != meta.cid)
                    return 0;
            }
            else
            {
                if (use_cid)
                    return 0;
                meta.cid = 0;
                meta.cid_pos = 0;
                meta.cid_len = 0;
            }
        }
        else
        {
            meta.cid = 0;
            meta.cid_pos = 0;
            meta.cid_len = 0;
        }

        if (parse_dir)
        {
            if (ParseDIR(s, len, meta.dir, meta.dir_pos, meta.dir_len))
            {
                if (use_dir && req_dir != meta.dir)
                    return 0;
            }
            else
            {
                if (use_dir)
                    return 0;
                meta.dir = logline_dir::unknown;
                meta.dir_pos = 0;
                meta.dir_len = 0;
            }
        }
        else
        {
            meta.dir = logline_dir::unknown;
            meta.dir_pos = 0;
            meta.dir_len = 0;
        }

        return 1;
    }

    // return
    //    -2: timestamp can't be parsed
    //    -1: stop parsing we are outside of the required time period
    //     0: log line does not match search criteries
    //     1: log line is okay
    inline int _is_start_line_reverse(logline_meta& meta,
        const char* s,
        size_t len,
        const bool& use_start_time,
        const int64_t& req_start_time,
        const bool& use_end_time,
        const int64_t& req_end_time,
        const bool& parse_cid,
        const bool& use_cid,
        const uint64_t& req_cid,
        const bool& parse_dir,
        const bool& use_dir,
        const logline_dir& req_dir,
        const bool& parse_lvl,
        const bool& use_lvl,
        const logline_lvl& req_lvl)
    {
        if (!ParseTimestamp(s, len, meta.ts, meta.ts_pos, meta.ts_len))
            return -2;

        if (use_start_time && meta.ts > req_start_time)
            return 0;

        if (use_end_time && meta.ts < req_end_time)
        {
            return -1;
        }

        if (meta.ts_pos == 0)
        {
            // optimization, obvious case - we can move to end of timestamp, good ?
            // in case of millions of lines we will save a lot of cpu time
            s += meta.ts_len;
            len -= meta.ts_len;
        }

        if (parse_lvl)
        {
            if (ParseLevel(s, len, meta.lvl, meta.lvl_pos, meta.lvl_len))
            {
                if (use_lvl && meta.lvl > req_lvl)
                    return 0;

                if (meta.lvl_pos <= 2)
                {
                    // optimization, move behind level tag
                    s += meta.lvl_pos + meta.lvl_len;
                    len -= meta.lvl_pos + meta.lvl_len;
                }
            }
            else
            {
                if (use_lvl)
                    return 0;
                meta.lvl = logline_lvl::unknown;
                meta.lvl_pos = 0;
                meta.lvl_len = 0;
            }
        }
        else
        {
            meta.lvl = logline_lvl::unknown;
            meta.lvl_pos = 0;
            meta.lvl_len = 0;
        }

        if (parse_cid)
        {
            if (ParseCID(s, len, meta.cid, meta.cid_pos, meta.cid_len))
            {
                if (use_cid && req_cid != meta.cid)
                    return 0;
            }
            else
            {
                if (use_cid)
                    return 0;
                meta.cid = 0;
                meta.cid_pos = 0;
                meta.cid_len = 0;
            }
        }
        else
        {
            meta.cid = 0;
            meta.cid_pos = 0;
            meta.cid_len = 0;
        }

        if (parse_dir)
        {
            if (ParseDIR(s, len, meta.dir, meta.dir_pos, meta.dir_len))
            {
                if (use_dir && req_dir != meta.dir)
                    return 0;
            }
            else
            {
                if (use_dir)
                    return 0;
                meta.dir = logline_dir::unknown;
                meta.dir_pos = 0;
                meta.dir_len = 0;
            }
        }
        else
        {
            meta.dir = logline_dir::unknown;
            meta.dir_pos = 0;
            meta.dir_len = 0;
        }

        return 1;
    }

private:
    struct tm cache;
    time_t time_cache;
};

MODULE = SOMI::Logs::Parser        PACKAGE = SOMI::Logs::Parser

# constructor
SomiLogParser *
SomiLogParser::new(...)
PREINIT:
    SomiLogParser *ptr = NULL;
CODE:
    ptr = new SomiLogParser();

    if (!ptr)
    {
        XSRETURN_UNDEF;
    }
    RETVAL = ptr;
OUTPUT:
    RETVAL

# destructor
void
SomiLogParser::DESTROY()

# parse log message and find date/time substring ("YYYY-MM-DD HH:MM:SS.sss", "YY-MM-DD HH:MM:SS.sss", "[YYYY-MM-DD HH:MM:SS.sss]", "[YY-MM-DD HH:MM:SS.sss]")
# milliseconds part is optional (.sss)
# input parameters:
#    - message: reference to string
# return 3 variables:
#  - log line UTC epoch time stamp in milliseconds
#  - timestamp position
#  - timestamp length
# or undef if date/time is not detected
void
SomiLogParser::ParseTimestamp(message)
    SV *message
PPCODE:
    if ( !message || !SvOK (message) || !SvROK (message) || (SvTYPE (SvRV (message)) != SVt_PV) )
    {
        croak_xs_usage(cv,  "(string reference expected)");
    }
    STRLEN len;
    const char *s = (const char *)SvPV(SvRV(message), len);

    int64_t t;
    size_t ts_pos, ts_len;
    if (!THIS->ParseTimestamp(s, len, t, ts_pos, ts_len))
    {
        XSRETURN_UNDEF;
    }
    EXTEND(SP, 3);
    mPUSHu(t);
    mPUSHi(ts_pos);
    mPUSHu(ts_len);
    XSRETURN(3);


# parse log message and find CID substring ("CID: N")
# input parameters:
#    - message: reference to string
# return 3 variables:
#  - connection id number
#  - cid position
#  - cid length
# or undef if CID is not detected
void
SomiLogParser::ParseCID(message)
    SV *message
PPCODE:
    if ( !message || !SvOK (message) || !SvROK (message) || (SvTYPE (SvRV (message)) != SVt_PV) )
    {
        croak_xs_usage(cv,  "(string reference expected)");
    }
    STRLEN len;
    const char *s = (const char *)SvPV(SvRV(message), len);

    uint64_t cid;
    size_t cid_pos, cid_len;
    if (!THIS->ParseCID(s, len, cid, cid_pos, cid_len))
    {
        XSRETURN_UNDEF;
    }
    EXTEND(SP, 3);
    mPUSHu(cid);
    mPUSHu(cid_pos);
    mPUSHu(cid_len);
    XSRETURN(3);

# parse log message and find DIR substring ("DIR: IN/OUT")
# input parameters:
#    - message: reference to string
# return 3 variables:
#  - direction (in or out - lowercase)
#  - dir position
#  - dir length
# or undef if DIR is not detected
void
SomiLogParser::ParseDIR(message)
    SV *message
PPCODE:
    if ( !message || !SvOK (message) || !SvROK (message) || (SvTYPE (SvRV (message)) != SVt_PV) )
    {
        croak_xs_usage(cv,  "(string reference expected)");
    }
    STRLEN len;
    const char *s = (const char *)SvPV(SvRV(message), len);

    SomiLogParser::logline_dir dir;
    size_t dir_pos, dir_len = 0;

    if (!THIS->ParseDIR(s, len, dir, dir_pos, dir_len))
        XSRETURN_UNDEF;

    EXTEND(SP, 3);
    if (dir == SomiLogParser::logline_dir::in) {
      mPUSHp("in", 2);
    } else {
      mPUSHp("out", 3);
    }
    mPUSHu(dir_pos);
    mPUSHu(dir_len);
    XSRETURN(3);

# parse log message and determines the log level
# input parameters:
#    - message: reference to string
# return 3 variables:
#  - level (audit, error, warning, notice, informational, debug - lowercase strings)
#  - level position
#  - level length
# or undef if LEVEL is not detected
void
SomiLogParser::ParseLevel(message)
    SV *message
PPCODE:
    if ( !message || !SvOK (message) || !SvROK (message) || (SvTYPE (SvRV (message)) != SVt_PV) )
    {
        croak_xs_usage(cv,  "(string reference expected)");
    }
    STRLEN len;
    const char *s = (const char *)SvPV(SvRV(message), len);

    SomiLogParser::logline_lvl lvl;
    size_t lvl_pos, lvl_len = 0;

    if (!THIS->ParseLevel(s, len, lvl, lvl_pos, lvl_len))
        XSRETURN_UNDEF;

    EXTEND(SP, 3);
    switch (lvl) {
      case SomiLogParser::logline_lvl::audit:
        mPUSHp("audit", 5);
        break;
      case SomiLogParser::logline_lvl::error:
        mPUSHp("error", 5);
        break;
      case SomiLogParser::logline_lvl::warning:
        mPUSHp("warning", 7);
        break;
      case SomiLogParser::logline_lvl::notice:
        mPUSHp("notice", 6);
        break;
      case SomiLogParser::logline_lvl::informational:
        mPUSHp("informational", 13);
        break;
      case SomiLogParser::logline_lvl::debug:
        mPUSHp("debug", 5);
        break;
      case SomiLogParser::logline_lvl::unknown:
      default:
        mPUSHp("unknown", 7);
        break;
    }
    mPUSHu(lvl_pos);
    mPUSHu(lvl_len);
    XSRETURN(3);

# parse log file and return all matching messages
# in:
#  file_name - string, full path to log file
#  params - ref to hash, collection of additional parameters
#  result - ref to array or to perl subroutine, function will fill it with found messages
# out:
#  0 - failed to parse log file
#  >0 - file is parsed
void
SomiLogParser::ParseFile(file_name, params, result)
    const char * file_name
    HV * params
    SV * result
PPCODE:
    struct _UTF8Converter {
      iconv_t _enc;

      _UTF8Converter(iconv_t enc) {
        _enc = enc;
        if (_enc != reinterpret_cast<iconv_t>(-1)) {
          int flag0 = 0;
          int flag1 = 1;
          OFiconvctl(_enc, ICONV_SET_DISCARD_ILSEQ, &flag1);
          OFiconvctl(_enc, ICONV_SET_ILSEQ_INVALID, &flag0);
        }
      }

      SV *convert(const char *str, size_t len)
      {
        if (_enc == reinterpret_cast<iconv_t>(-1)) {
            SV *nsv = newSVpvn(str, len);
            return nsv;
        }

        char *inputPos = (char *) str;
        size_t inputLeft = len;

        // set the conversion descriptor to the initial state
        OFiconv(_enc, NULL, NULL, NULL, NULL);

        std::string toString;
        if (len)
            toString.reserve(len);

        // iterate as long as there are characters to be converted
        while (inputLeft > 0)
        {
            char buffer[1024];
            char *bufferPos = buffer;
            const size_t bufferLength = sizeof(buffer);
            size_t bufferLeft = bufferLength;
            // convert the current block of the given string to the selected character encoding
            if (OFiconv(_enc, &inputPos, &inputLeft, &bufferPos, &bufferLeft) == static_cast<size_t>(-1))
            {
                // check whether the output buffer was too small for the next converted character
                // (also make sure that the output buffer has been filled to avoid an endless loop)
                if ((errno != E2BIG) || (bufferLeft == bufferLength))
                {
                    // conversion was unsuccessful
                    break;
                }
            }
            // append the converted character string to the result variable
            toString.append(buffer, bufferLength - bufferLeft);
        }
        SV *nsv = newSVpvn(toString.c_str(), toString.length());
        SvUTF8_on(nsv);
        return nsv;
      }

      ~_UTF8Converter() {
        if (_enc != reinterpret_cast<iconv_t>(-1))
          OFiconv_close(_enc);
      }
    } conv(OFiconv_open("UTF-8", "UTF-8"));

    AV * r_array = NULL;
    HV * r_hash = NULL;

    if( result && SvROK(result) ) {
        if ( SvTYPE(SvRV(result)) == SVt_PVAV ) {
            r_array = (AV*)SvRV( result );
        } else if ( SvTYPE(SvRV(result)) == SVt_PVHV ) {
            r_hash = (HV*)SvRV( result );
            r_array = newAV();
            hv_store(r_hash, "data", 4, newRV_noinc((SV *) r_array), 0);
        } else {
            warn( "${Package}::$func_name() -- $var is not an AV reference" );
            XSRETURN_UNDEF;
        }
    }

    SV *filter_sub = NULL;
    SV **p_filter = hv_fetch(params, "on_message", 10, FALSE);
    if (p_filter && *p_filter && SvOK(*p_filter) && SvTYPE(SvRV(*p_filter)) == SVt_PVCV ) {
        filter_sub = *p_filter;
    }

    int limit = -1;
    SV **p_limit = hv_fetch(params, "limit", 5, FALSE);
    if (p_limit && *p_limit && SvOK(*p_limit)) {
        limit = SvIV(*p_limit);
    }

    bool use_binary_tree = true;

    SV **p_use_bt = hv_fetch(params, "binary_tree", 11, FALSE);
    if (p_use_bt && *p_use_bt && SvOK(*p_use_bt)) {
        use_binary_tree = (SvIV(*p_use_bt) == 0) ? false : true;
    }

    bool use_start_time = false;
    int64_t req_start_time = 0;

    SV **p_start_time = hv_fetch(params, "start_time", 10, FALSE);
    if (p_start_time && *p_start_time && SvOK(*p_start_time)) {
        use_start_time = true;
        req_start_time = SvIV(*p_start_time);
    }

    bool use_end_time = false;
    int64_t req_end_time = 0;

    SV **p_end_time = hv_fetch(params, "end_time", 8, FALSE);
    if (p_end_time && *p_end_time && SvOK(*p_end_time)) {
        use_end_time = true;
        req_end_time = SvIV(*p_end_time);
    }

    bool use_str_time = false;

    SV **p_use_st = hv_fetch(params, "str_time", 8, FALSE);
    if (p_use_st && *p_use_st && SvOK(*p_use_st)) {
        use_str_time = (SvIV(*p_use_st) == 0) ? false : true;
    }

    bool parse_reverse = false;

    SV **p_use_reverse = hv_fetch(params, "backward", 8, FALSE);
    if (p_use_reverse && *p_use_reverse && SvOK(*p_use_reverse)) {
        parse_reverse = (SvIV(*p_use_reverse) == 0) ? false : true;
    }

    bool parse_cid = true, use_cid = false;
    uint64_t req_cid = 0;

    SV **p_cid = hv_fetch(params, "cid", 3, FALSE);
    if (p_cid && *p_cid) {
        if (SvOK(*p_cid)) {
            use_cid = true;
            if (SvTYPE(*p_cid) == SVt_PV) {
                STRLEN value_len;
                const char * value_str = (const char *)SvPV(*p_cid, value_len);

                if (!value_str || value_len == 0 || value_str[0] == '*') {
                    parse_cid = true;
                    use_cid = false;
                }
            }
            if (use_cid)
                req_cid = SvIV(*p_cid);
        } else {
            parse_cid = false;
            use_cid = false;
        }
    }

    bool parse_dir = false, use_dir = false;
    SomiLogParser::logline_dir req_dir = SomiLogParser::logline_dir::unknown;

    SV **p_dir = hv_fetch(params, "dir", 3, FALSE);
    if (p_dir && *p_dir) {
        if (SvOK(*p_dir)) {
            use_dir = true;
            if (SvTYPE(*p_dir) == SVt_PV) {
                STRLEN value_len;
                const char * value_str = (const char *)SvPV(*p_dir, value_len);

                if (!value_str || value_len == 0 || value_str[0] == '*') {
                    parse_dir = true;
                    use_dir = false;
                }
            }
            if (use_dir) {
                int rv = SvIV(*p_dir);
                parse_dir = true;

                switch (rv) {
                case 0:
                    req_dir = SomiLogParser::logline_dir::in;
                    break;
                case 1:
                    req_dir = SomiLogParser::logline_dir::out;
                    break;
                default:
                    use_dir = false;
                };
            }
        } else {
            parse_dir = false;
            use_dir = false;
        }
    }

    bool parse_lvl = false, use_lvl = false;
    SomiLogParser::logline_lvl req_lvl = SomiLogParser::logline_lvl::unknown;

    SV **p_lvl = hv_fetch(params, "lvl", 3, FALSE);
    if (p_lvl && *p_lvl) {
        if (SvOK(*p_lvl)) {
            use_lvl = true;
            if (SvTYPE(*p_lvl) == SVt_PV) {
                STRLEN value_len;
                const char * value_str = (const char *)SvPV(*p_lvl, value_len);

                if (!value_str || value_len == 0 || value_str[0] == '*') {
                    parse_lvl = true;
                    use_lvl = false;
                }
            }
            if (use_lvl) {
                parse_lvl = true;
                int rv = SvIV(*p_lvl);

                switch (rv) {
                case 1:
                    req_lvl = SomiLogParser::logline_lvl::audit;
                    break;
                case 3:
                    req_lvl = SomiLogParser::logline_lvl::error;
                    break;
                case 4:
                    req_lvl = SomiLogParser::logline_lvl::warning;
                    break;
                case 5:
                    req_lvl = SomiLogParser::logline_lvl::notice;
                    break;
                case 6:
                    req_lvl = SomiLogParser::logline_lvl::informational;
                    break;
                case 7:
                    req_lvl = SomiLogParser::logline_lvl::debug;
                    break;
                default:
                    use_lvl = false;
                };
            }
        } else {
            parse_lvl = false;
            use_lvl = false;
        }
    }

    bool use_text = false;
    std::string req_text;

    SV **p_text = hv_fetch(params, "text", 4, FALSE);
    if (p_text && *p_text) {
        if (SvOK(*p_text)) {
            STRLEN value_len;
            const char * value_str = (const char *)SvPV(*p_text, value_len);

            if (value_len && value_str) {
                use_text = true;
                req_text.assign(value_str, value_len);
            }
        }
    }

    U32 h_t = 0, h_m = 0, h_cid = 0, h_dir = 0, h_lvl = 0, h_ts = 0;

    PERL_HASH(h_t, "t", 1);
    PERL_HASH(h_m, "m", 1);
    PERL_HASH(h_cid, "cid", 3);
    PERL_HASH(h_dir, "dir", 3);
    PERL_HASH(h_lvl, "lvl", 3);
    PERL_HASH(h_ts, "ts", 2);

    char rebuff[4096];

    auto callback = [&SP, &limit, &filter_sub, &r_hash, &r_array, &rebuff, &conv, h_t, h_m, h_cid, h_dir, h_lvl, h_ts, use_str_time](const SomiLogParser::logline_meta& meta, const char *str, size_t str_len)->bool
    {
        HV *hv = newHV();

        hv_store(hv, "t", 1, newSViv(meta.ts), h_t);
        if (meta.cid_len) {
            hv_store(hv, "cid", 3, newSVuv(meta.cid), h_cid);
        }
        if (meta.dir_len) {
            hv_store(hv, "dir", 3, (meta.dir == SomiLogParser::logline_dir::in) ? newSVpvn("in", 2) : newSVpvn("out", 3), h_dir);
        }
        if (meta.lvl_len) {
            hv_store(hv, "lvl", 3, newSViv ((int) meta.lvl), h_lvl);
        }

        if (meta.ts_len) {
            if (use_str_time) {
                if (str[meta.ts_pos] == '[' && meta.ts_len > 2)
                    hv_store(hv, "ts", 2, newSVpvn(str + meta.ts_pos + 1, meta.ts_len - 2), h_ts);
                else
                    hv_store(hv, "ts", 2, newSVpvn(str + meta.ts_pos, meta.ts_len), h_ts);
            }

            size_t ts_len = meta.ts_len;
            while ((meta.ts_pos + ts_len) < str_len) {
              char c = str[meta.ts_pos+ts_len];
              if (c != ',' && c != ' ')
                  break;
              ts_len++;
            }

            if (meta.ts_pos == 0) {
                SV *nsv = conv.convert(str + ts_len, str_len - ts_len);
                hv_store(hv, "m", 1, nsv, h_m);
            } else {
                if (str_len > sizeof(rebuff)) {
                    SV *nsv = conv.convert(str, str_len);
                    hv_store(hv, "m", 1, nsv, h_m);
                } else {
                    memcpy(rebuff, str, meta.ts_pos);
                    memcpy((rebuff + meta.ts_pos), (str + meta.ts_pos + ts_len), str_len - (meta.ts_pos + ts_len));
                    SV *nsv = conv.convert(rebuff, str_len - ts_len);
                    hv_store(hv, "m", 1, nsv, h_m);
                }
            }
        } else {
            SV *nsv = conv.convert(str, str_len);
            hv_store(hv, "m", 1, nsv, h_m);
        }

        if (filter_sub) {
            ENTER;
            SAVETMPS;

            PUSHMARK(SP);
            SV *rhv = newRV_noinc((SV *) hv);
            XPUSHs(rhv);
            PUTBACK;
            int cr = call_sv(filter_sub, G_SCALAR);
            SPAGAIN;
            if (cr >= 1 && POPi) {
                if (r_array)
                        av_push(r_array, rhv);
                else {
                    hv_undef(hv);
                    SvREFCNT_dec(rhv);
                }
            } else {
                hv_undef(hv);
                SvREFCNT_dec(rhv);
            }
            PUTBACK;
            FREETMPS;
            LEAVE;
        } else {
            if (r_array)
                av_push(r_array, newRV_noinc((SV *) hv));
            else
                hv_undef(hv);
        }

        if (limit > 0 && --limit == 0) {
            if (r_hash) {
                hv_store(r_hash, "limit_exceed_time", 17, newSViv(meta.ts), 0);
            }
            return false;
        } else
            return true;
    };
    int rc = parse_reverse ? 
        THIS->ParseLOGReverse(file_name, use_binary_tree, use_start_time, req_start_time,
                                use_end_time, req_end_time,
                                parse_cid, use_cid, req_cid,
                                parse_dir, use_dir, req_dir,
                                parse_lvl, use_lvl, req_lvl,
                                use_text, req_text, callback) :
        THIS->ParseLOG(file_name, use_binary_tree, use_start_time, req_start_time,
                                use_end_time, req_end_time,
                                parse_cid, use_cid, req_cid,
                                parse_dir, use_dir, req_dir,
                                parse_lvl, use_lvl, req_lvl,
                                use_text, req_text, callback);


    mXPUSHu(rc == 0 ? 1 : 0);
    XSRETURN(1);
