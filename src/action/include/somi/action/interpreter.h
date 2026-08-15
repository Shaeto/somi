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

    Interpreter(std::string expression);

    Interpreter(const Interpreter& that) : expression_(that.expression_)
    {
        if (that.executor_)
            executor_ = that.executor_->clone();
    }

    Interpreter(Interpreter&&) = default;

    Interpreter& operator=(const Interpreter& that)
    {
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