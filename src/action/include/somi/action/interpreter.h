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

#ifndef SOMI_ACTION_INTERPRETER_H
#define SOMI_ACTION_INTERPRETER_H

#include <memory>
#include <string>

#include <dcmtk/ofstd/ofcond.h>

#include <somi/scripting/factory.h>

#include <somi/action/context.h>

class SomiIPCMessengerInterface;

namespace somi
{

namespace action
{

class Interpreter;

class Executor
{
public:
    virtual ~Executor()
    {
    }

protected:
    friend class Interpreter;

    virtual bool empty() const = 0;

    virtual std::unique_ptr<Executor> clone() const = 0;

    virtual OFCondition execute(Context& ctx) const = 0;
};

class Interpreter
{
public:
    Interpreter()
    {
    }

    Interpreter(const std::string& expression);

    Interpreter(const Interpreter& that) : expression_(that.expression_)
    {
        if (that.executor_)
            executor_ = that.executor_->clone();
    }

    Interpreter(Interpreter&&) = default;

    Interpreter& operator=(const Interpreter& that)
    {
       if (this == &that) {
            return *this;
        }

        expression_ = that.expression_;
        executor_.reset();

        if (that.executor_)
            executor_ = that.executor_->clone();

        return *this;
    }

    virtual ~Interpreter()
    {
    }

    OFCondition execute(Context& ctx) const;

    operator std::string() const
    {
        return expression_;
    }

    bool empty() const
    {
        return executor_ ? executor_->empty() : true;
    }

protected:
private:
    std::string expression_;
    std::unique_ptr<Executor> executor_;
};

}
}
#endif  // SOMI_ACTION_INTERPRETER_H