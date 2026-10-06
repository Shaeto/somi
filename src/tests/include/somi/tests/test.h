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

#ifndef NSSOMI_TEST_H
#define NSSOMI_TEST_H

#include <string>
#include <list>
#include <vector>
#include <sstream>
#include <iostream>
#include <functional>
#include <chrono>

namespace somi
{

namespace test
{

class Manager;

class Unit
{
public:
    Unit(std::string name) : testName_(name)
    {
    }

    virtual ~Unit()
    {
    }

    void recordFailure(const std::string& file, unsigned long int line, const std::string& message) const
    {
        std::ostringstream oss;
        oss << "FAILED test '" << testName_ << "' at " << file << ":" << line << ": " << message;

        std::cerr << oss.str() << std::endl;
    }

    const std::string& nameof() const
    {
        return testName_;
    }

    virtual int run(const std::vector<std::string>&, const Manager&) = 0;

private:
    std::string testName_;
};

class Manager
{
public:
    Manager()
    {
    }

    Manager& init(int argc, const char* argv[])
    {
        for (int i = 0; i < argc; i++)
        {
            args.emplace_back(argv[i]);
        }
        return *this;
    }

    Manager& registerTest(Unit* test)
    {
        tests.push_back(test);
        return *this;
    }

    // returns path to test data files
    std::string dataPath() const;

    // read file from t/data/<filename> to std::string
    bool readDataFile(const std::string& filename, std::string& buffer) const;

    // read file from t/data/<filename> to std::string
    std::string readDataFile(const std::string& filename) const;

    int run(std::function<void()> begin, std::function<void()> end) const;

private:
    std::list<Unit*> tests;
    std::vector<std::string> args;
};

#define NSTEST(testName)                                                               \
    class NSTest##testName : public somi::test::Unit                                   \
    {                                                                                  \
    public:                                                                            \
        NSTest##testName() : somi::test::Unit(#testName)                               \
        {                                                                              \
            somi::test::manager().registerTest(this);                                  \
        }                                                                              \
        int run(const std::vector<std::string>&, const somi::test::Manager&) override; \
    };                                                                                 \
    NSTest##testName NSTest##testName##instance;                                       \
    int NSTest##testName::run(                                                         \
        [[maybe_unused]] const std::vector<std::string>& TESTARGS, [[maybe_unused]] const somi::test::Manager& TESTMAN)

// проверяет истинность условия
#define NSCHECK(condition)                                 \
    do                                                     \
    {                                                      \
        if (!(condition))                                  \
        {                                                  \
            recordFailure(__FILE__, __LINE__, #condition); \
            return 1;                                      \
        }                                                  \
    } while (0)

// проверяет факт выкидывания исключения при вычислении выражения
#define CHECK_THROW(expr)             \
    do                                \
    {                                 \
        bool thrown = false;          \
        try                           \
        {                             \
            expr;                     \
        }                             \
        catch (const std::exception&) \
        {                             \
            thrown = true;            \
        }                             \
        NSCHECK(thrown);              \
    } while (0)

// проверяет истинность выражения и отсутствие исключения
#define CHECK_NOTHROW_COND(expr)      \
    do                                \
    {                                 \
        bool cond = false;            \
        try                           \
        {                             \
            cond = (expr);            \
        }                             \
        catch (const std::exception&) \
        {                             \
            cond = false;             \
        }                             \
        NSCHECK(cond);                \
    } while (0)

// ожидает наступления условия в течении timeout миллисекунд
#define NSCHECK_WAIT(condition, timeout)                                                       \
    {                                                                                          \
        const auto nscheck_start_time = std::chrono::steady_clock::now();                      \
        const auto nscheck_deadline = nscheck_start_time + std::chrono::milliseconds(timeout); \
        bool nscheck_condition_result = false;                                                 \
        while (std::chrono::steady_clock::now() < nscheck_deadline)                            \
        {                                                                                      \
            if (condition)                                                                     \
            {                                                                                  \
                nscheck_condition_result = true;                                               \
                break;                                                                         \
            }                                                                                  \
        }                                                                                      \
        if (!nscheck_condition_result)                                                         \
        {                                                                                      \
            recordFailure(__FILE__, __LINE__, #condition);                                     \
            return 1;                                                                          \
        }                                                                                      \
    }

#define NSDIAG(output) std::cerr << output << std::endl

#define NSARGC() TESTARGS.size()
#define NSARGV(i) (i < TESTARGS.size() ? TESTARGS[i] : "")

#define NSTESTMANAGER()

#define NSTESTMAIN()                                                         \
    int main(int argc, const char* argv[])                                   \
    {                                                                        \
        return somi::test::manager().init(argc, argv).run(nullptr, nullptr); \
    }

#define NSTESTMAIN2(begin, end)                                        \
    int main(int argc, const char* argv[])                             \
    {                                                                  \
        return somi::test::manager().init(argc, argv).run(begin, end); \
    }

Manager& manager();

}
}
#endif  // NSSOMI_TEST_H