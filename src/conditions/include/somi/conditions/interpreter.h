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

#ifndef SOMI_CONDITION_INTERPRETER_H
#define SOMI_CONDITION_INTERPRETER_H

#include <memory>
#include <string>

#include <dcmtk/ofstd/ofcond.h>
#include <somi/conditions/context.h>

namespace somi
{
namespace condition
{

class Interpreter;

class Solver
{
public:
    virtual ~Solver()
    {
    }

protected:
    friend class Interpreter;

    virtual OFCondition solve(const Context& ctx, int64_t& timeUntilTruth) const = 0;

    virtual bool empty() const = 0;

    virtual std::unique_ptr<Solver> clone() const = 0;
};

class Interpreter
{
public:
    Interpreter()
    {
    }

    Interpreter(const std::string& expression);

    Interpreter(Interpreter&&) = default;

    Interpreter(const Interpreter& that) : expression_(that.expression_)
    {
        if (that.solver_)
            solver_ = that.solver_->clone();
    }

    Interpreter& operator=(const Interpreter& that)
    {
        expression_ = that.expression_;
        solver_.reset();

        if (that.solver_)
            solver_ = that.solver_->clone();

        return *this;
    }

    // timeUntilTruth:
    // < 0 - expression is false
    // == 0 - expression is solved as true
    // > 0 - expression may be will be true in X seconds, caller is responsible to re-call solver after this time to confirm the
    // guess
    OFCondition solve(const Context& ctx, int64_t& timeUntilTruth) const;

    virtual ~Interpreter()
    {
    }

    operator std::string() const
    {
        return expression_;
    }

    bool empty() const
    {
        return solver_ ? solver_->empty() : true;
    }

protected:
private:
    std::string expression_;
    std::unique_ptr<Solver> solver_;
};

}
}
#endif