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

    Interpreter(Interpreter&& that) = default;

    Interpreter(const Interpreter& that) : expression_(that.expression_)
    {
        if (that.solver_ != nullptr)
            solver_ = that.solver_->clone();
    }

    Interpreter& operator=(const Interpreter& that)
    {
        if (this == &that)
        {
            return *this;
        }

        expression_ = that.expression_;
        solver_.reset();

        if (that.solver_ != nullptr)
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