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

#ifndef NSSOMI_LUA_INTERPRETER_H
#define NSSOMI_LUA_INTERPRETER_H

#include <memory>
#include <string>
#include <unordered_map>
#include <istream>

#include <somi/logfactory.h>
#include <somi/deque.h>
#include <somi/vendor.h>

struct lua_State;

class OFCondition;

namespace somi
{

namespace lua
{

class Module;
class Context;

class Interpreter
{
    friend class Factory;
    friend class Module;

protected:
    Interpreter(lua_State* vm) : m_vm(vm), m_stdout_enabled(false)
    {
    }

    // get access to the interpreter instance
    static Interpreter* lua_to_interpreter(lua_State* l);

    // get access to the interpreter machine state
    static Context* lua_to_context(lua_State* l);

public:
    virtual ~Interpreter()
    {
    }

    void addModule(const Module& m);

    const Module* getModule(std::string class_name) const;

    // get access to the logger interface
    virtual SomiLogger* logger()
    {
        return nullptr;
    }

    // change script maximum allowed execution time
    virtual void setExecutionTimeout([[maybe_unused]] unsigned int value)
    {
    }

    virtual std::string getWorkPath() const
    {
        // temporary workaround !!!
        return "/var/" VENDOR_SPECIFIC_PATH "/work/";
    }

    /** Loads a file as a Lua chunk (byte-code)
     * automatically detects whether the chunk is text or binary, and loads it accordingly
     * @param filepath - input, path to a file containing text or byte-code
     * @return EC_Normal or error status
     */
    OFCondition loadFile(std::string filepath) const;

    /** Loads a string as a Lua chunk (byte-code)
     * automatically detects whether the chunk is text or binary, and loads it accordingly
     * @param stream - input, std::istream containing a text or a byte-code
     * @param name   - input, string, a script name (used for logging, error status etc)
     * @return EC_Normal or error status
     */
    OFCondition loadStream(std::istream& stream, std::string name) const;

    /** Loads a string as a Lua chunk (byte-code)
     * automatically detects whether the chunk is text or binary, and loads it accordingly
     * @param script - input, string containing a text or a byte-code
     * @param name   - input, string, a script name (used for logging, error status etc)
     * @return EC_Normal or error status
     */
    OFCondition loadString(const std::string& script, std::string name) const;

    /** Dumps a function as a binary chunk, read lua_dump
     * automatically detects whether the chunk is text or binary, and loads it accordingly
     * @param chunk - output, string, if not null receives resulting byte-code
     * @return EC_Normal or error status
     */
    OFCondition dumpScript(std::string& chunk);

    /** run execution of the currently loaded byte-code and data
     * @param state - input, state container for the lua input and output
     * @return EC_Normal or error status
     */
    virtual OFCondition execute(Context& state);

    /** creates a new Lua state.
     * @return the new state, or NULL if there is a memory allocation error.
     */
    static lua_State* openState();

    /** Destroys all objects in the given Lua state (calling the corresponding garbage-collection metamethods, if any)
     * and frees all dynamic memory used by this state.
     */
    static void closeState(lua_State* state);

    /** prints the specified message to the interpreter specific output
     * @param level input message verbosity level
     * @param msg string message
     */
    void scriptLogMessage(enum_somiLogLevel level, std::string_view msg);

    /** give access to the stdout queue (not thread-safe)
     * @return reference to the queue instance
     */
    somi::dequeue& luaStdout()
    {
        return m_stdout;
    }

    /** enable to copy print/log messages to the stdout buffer
     */
    void enableStdout(bool value)
    {
        m_stdout_enabled = value;
    }

protected:
    lua_State* vm() const
    {
        return m_vm;
    }

    std::string take_error(int status, const std::string& def_msg) const;

private:
    lua_State* m_vm;

    std::unordered_map<std::string, const Module*> m_modules;

private:
    /// allow to append print/logs to stdout buffer
    bool m_stdout_enabled;

    /// output buffer for print and logs
    somi::dequeue m_stdout;
};

}
}
#endif
