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

#include <vector>
#include <locale>
#include <codecvt>

#pragma GCC diagnostic push
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic ignored "-Wuseless-cast"
#endif
#pragma GCC diagnostic ignored "-Woverloaded-virtual"
#pragma GCC diagnostic ignored "-Wattributes"
#pragma GCC diagnostic ignored "-Wshadow"
#include "actionParser.h"
#include "actionLexer.h"
#include "actionParserBaseListener.h"
#pragma GCC diagnostic pop

#include "antlr4-runtime/tree/IterativeParseTreeWalker.h"

#include <somi/error.h>

#include <somi/action/error.h>
#include <somi/action/interpreter.h>

#include <somi/data/error.h>
#include <somi/data/keyvalues.h>
#include <somi/data/sequence.h>

#include <dcmtk/ofstd/ofdate.h>
#include <dcmtk/ofstd/oftime.h>
#include <dcmtk/ofstd/ofdatime.h>

#include <dcmtk/dcmdata/dcpath.h>
#include <dcmtk/dcmdata/dcuid.h> /* for dcmGenerateUniqueIdentifier() */

#include <somi/scripting/factory.h>
#include <somi/scripting/context.h>

#include <somi/utils/strutil.h>
#include <somi/utils/utils.h>

// выключаем для GCC из за ложного срабатывания
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmaybe-uninitialized"
#endif

#include <regex>

#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic pop
#endif

namespace somi
{

namespace action
{

static std::string trim_quotes(std::string str)
{
    if (str.length() > 1)
    {
        str = str.substr(1, str.length() - 2);
    }
    return str;
}

enum class ExpressionType : uint8_t
{
    null,
    string,
    integer,
    number,
    dicom,
    hl7,
    script,
    function,
    document
};

class Expression
{
public:
    Expression() : m_line_number(0)
    {
    }

    Expression(size_t lineno) : m_line_number(lineno)
    {
    }

    // тип выражения, для уточнения вариантов обработки
    virtual ExpressionType typeOf() const
    {
        return ExpressionType::null;
    }

    virtual std::unique_ptr<Expression> clone() const
    {
        return std::make_unique<Expression>(m_line_number);
    }

    virtual OFCondition asString([[maybe_unused]] std::string& r, [[maybe_unused]] const Context& ctx) const
    {
        return condition(EC_IllegalCall);
    }

    virtual OFCondition asInteger(int64_t& r, const Context& ctx) const
    {
        std::string s;
        OFCondition cond = asString(s, ctx);
        if (cond.bad())
            return cond;
        try
        {
            r = static_cast<int64_t>(std::stoll(s));
        }
        catch (...)
        {
            return condition(EC_IllegalParameter);
        }

        return EC_Normal;
    }

    OFCondition asUnsigned(uint64_t& r, const Context& ctx) const
    {
        int64_t r_;

        OFCondition cond = asInteger(r_, ctx);
        if (cond.bad())
            return cond;

        if (r_ < 0)
            return EC_IllegalParameter;

        r = static_cast<uint64_t>(r_);

        return EC_Normal;
    }

    virtual OFCondition asNumber(double& r, const Context& ctx) const
    {
        std::string s;
        OFCondition cond = asString(s, ctx);
        if (cond.bad())
            return cond;
        try
        {
            r = std::stod(s);
        }
        catch (...)
        {
            return condition(EC_IllegalParameter);
        }

        return EC_Normal;
    }

    /// вычисление данных требует контект ?
    virtual bool requireContext() const
    {
        return false;
    }

    virtual ~Expression()
    {
    }

    size_t line_number() const
    {
        return m_line_number;
    }

    void line_number(size_t lineno)
    {
        m_line_number = lineno;
    }

    OFCondition error(unsigned short err, std::string message) const
    {
        return makeOFCondition(OFM_somitran, err, OF_error, (message + ", line: " + std::to_string(line_number())).c_str());
    }

    OFCondition condition(const OFCondition& cond) const
    {
        return makeOFCondition(cond.module(),
            cond.code(),
            cond.status(),
            (std::string(cond.text()) + ", line: " + std::to_string(line_number())).c_str());
    }

private:
    size_t m_line_number;
};

class CachedStringExpression : public Expression
{
public:
    CachedStringExpression(std::unique_ptr<Expression>&& expression) : m_expression(std::move(expression))
    {
        if (m_expression)
            line_number(m_expression->line_number());

        if (m_expression && !CachedStringExpression::requireContext())
        {
            Context ctx;

            OFCondition cond = m_expression->asString(m_value, ctx);
            if (cond.bad())
                throw std::invalid_argument(cond.text());

            m_cached = true;
        }
        else
            m_cached = false;
    }

    CachedStringExpression(CachedStringExpression&&) = default;

    CachedStringExpression(const CachedStringExpression& that)
    : Expression(that)
    , m_expression(that.m_expression->clone())
    , m_value(that.m_value)
    , m_cached(that.m_cached)
    {
    }

    ExpressionType typeOf() const override
    {
        return ExpressionType::string;
    }

    OFCondition asString(std::string& r, const Context& ctx) const override
    {
        if (m_cached)
        {
            r = m_value;
            return EC_Normal;
        }

        if (!m_expression)
            return condition(EC_IllegalCall);

        return m_expression->asString(r, ctx);
    }

    bool requireContext() const override
    {
        if (!m_expression)
            return true;

        return m_expression->requireContext();
    }

protected:
private:
    std::unique_ptr<Expression> m_expression;
    std::string m_value;
    bool m_cached;
};

class ExpressionString : public Expression
{
public:
    ExpressionString(size_t lineno, std::string v) : Expression(lineno), m_value(v)
    {
    }

    ExpressionString(const ExpressionString& that) = default;

    ExpressionString(ExpressionString&& that) = default;

    ExpressionType typeOf() const override
    {
        return ExpressionType::string;
    }

    std::unique_ptr<Expression> clone() const override
    {
        return std::make_unique<ExpressionString>(*this);
    }

    OFCondition asString(std::string& r, [[maybe_unused]] const Context& ctx) const override
    {
        r = m_value;
        return EC_Normal;
    }

private:
    std::string m_value;
};

class ExpressionInteger : public Expression
{
public:
    ExpressionInteger(size_t lineno, int64_t v) : Expression(lineno), m_value(v)
    {
    }

    ExpressionInteger(const ExpressionInteger& that) = default;

    ExpressionInteger(ExpressionInteger&& that) = default;

    std::unique_ptr<Expression> clone() const override
    {
        return std::make_unique<ExpressionInteger>(*this);
    }

    ExpressionType typeOf() const override
    {
        return ExpressionType::integer;
    }

    OFCondition asString(std::string& r, [[maybe_unused]] const Context& ctx) const override
    {
        r = std::to_string(m_value);

        return EC_Normal;
    }

    OFCondition asInteger(int64_t& r, [[maybe_unused]] const Context& ctx) const override
    {
        r = m_value;
        return EC_Normal;
    }

    OFCondition asNumber(double& r, [[maybe_unused]] const Context& ctx) const override
    {
        r = static_cast<double>(m_value);
        return EC_Normal;
    }

private:
    int64_t m_value;
};

class ExpressionFunction : public Expression
{
public:
    ExpressionFunction(size_t lineno, size_t token, std::vector<std::unique_ptr<Expression>>&& params)
    : Expression(lineno)
    , m_token(token)
    , m_params(std::move(params))
    {
    }

    ExpressionFunction(const ExpressionFunction& that) : Expression(that), m_token(that.m_token)
    {
        std::transform(that.m_params.cbegin(),
            that.m_params.cend(),
            std::back_inserter(m_params),
            [](const auto& p)
            {
                return p->clone();
            });
    }

    ExpressionFunction(ExpressionFunction&& that) = default;

    ExpressionType typeOf() const override
    {
        return ExpressionType::function;
    }

    std::unique_ptr<Expression> clone() const override
    {
        return std::make_unique<ExpressionFunction>(*this);
    }

    bool requireContext() const override
    {
        return true;
    }

    OFCondition asString(std::string& r, const Context& ctx) const override
    {
        switch (m_token)
        {
            case actionLexer::FUNC_DATE:
            {
                OFDate val;

                if (m_params.size() >= 1)
                {
                    std::string str_date;
                    OFCondition cond = m_params.front()->asString(str_date, ctx);
                    if (cond.bad())
                        return error(EAction_IllegalParameter,
                            (std::string("Function DICOM_DATE invalid first parameter: ") + cond.text()).c_str());

                    time_t t;
                    if (!date8601_to_epoch(t, str_date, true))
                    {
                        // дата неверная, если указан второй параметр функции - возвращаем его, если нет то ошибку
                        if (m_params.size() < 2)
                            return error(EAction_IllegalParameter,
                                (std::string("Function DICOM_DATE invalid first parameter [") + str_date + "]").c_str());

                        cond = m_params[1]->asString(str_date, ctx);
                        if (cond.bad())
                            return error(EAction_IllegalParameter,
                                (std::string("Function DICOM_DATE invalid second parameter: ") + cond.text()).c_str());
                        r = std::move(str_date);
                    }
                    else
                    {
                        struct tm tms;

#ifdef _MSC_VER
                        gmtime_s(&tms, &t);
#else
                        gmtime_r(&t, &tms);
#endif

                        val.setDate(static_cast<unsigned int>(tms.tm_year) + 1900,
                            static_cast<unsigned int>(tms.tm_mon) + 1,
                            static_cast<unsigned int>(tms.tm_mday));
                        val.getISOFormattedDate(r, false);
                    }
                }
                else
                {
                    val = OFDate::getCurrentDate();
                    val.getISOFormattedDate(r, false);
                }
            }
            break;
            case actionLexer::FUNC_TIME:
            {
                OFTime val;

                if (m_params.size() >= 1)
                {
                    std::string str_time;
                    OFCondition cond = m_params.front()->asString(str_time, ctx);
                    if (cond.bad())
                        return error(EAction_IllegalParameter,
                            (std::string("Function DICOM_TIME invalid first parameter: ") + cond.text()).c_str());

                    time_t t;
                    if (!date8601_to_epoch(t, str_time, true))
                    {
                        // дата неверная, если указан второй параметр функции - возвращаем его, если нет то ошибку
                        if (m_params.size() < 2)
                            return error(EAction_IllegalParameter,
                                (std::string("Function DICOM_TIME invalid first parameter [") + str_time + "]: " + cond.text())
                                    .c_str());

                        cond = m_params[1]->asString(str_time, ctx);
                        if (cond.bad())
                            return error(EAction_IllegalParameter,
                                (std::string("Function DICOM_TIME invalid second parameter: ") + cond.text()).c_str());
                        r = std::move(str_time);
                    }
                    else
                    {
                        struct tm tms;

#ifdef _MSC_VER
                        gmtime_s(&tms, &t);
#else
                        gmtime_r(&t, &tms);
#endif

                        val.setTime(static_cast<unsigned int>(tms.tm_hour),
                            static_cast<unsigned int>(tms.tm_min),
                            static_cast<unsigned int>(tms.tm_sec));
                        val.getISOFormattedTime(r, true, false, false, false);
                    }
                }
                else
                {
                    val = OFTime::getCurrentTime();
                    val.getISOFormattedTime(r, true, false, false, false);
                }
            }
            break;
            case actionLexer::FUNC_DATETIME:
            {
                OFDateTime val;

                if (m_params.size() >= 1)
                {
                    std::string str_dt;
                    OFCondition cond = m_params.front()->asString(str_dt, ctx);
                    if (cond.bad())
                        return error(EAction_IllegalParameter,
                            (std::string("Function DICOM_DATETIME invalid first parameter: ") + cond.text()).c_str());

                    time_t t;
                    if (!date8601_to_epoch(t, str_dt, true))
                    {
                        // дата неверная, если указан второй параметр функции - возвращаем его, если нет то ошибку
                        if (m_params.size() < 2)
                            return error(EAction_IllegalParameter,
                                (std::string("Function DICOM_DATETIME invalid first parameter [") + str_dt
                                    + "]: " + cond.text())
                                    .c_str());

                        cond = m_params[1]->asString(str_dt, ctx);
                        if (cond.bad())
                            return error(EAction_IllegalParameter,
                                (std::string("Function DICOM_DATETIME invalid second parameter: ") + cond.text()).c_str());
                        r = std::move(str_dt);
                    }
                    else
                    {
                        struct tm tms;

#ifdef _MSC_VER
                        gmtime_s(&tms, &t);
#else
                        gmtime_r(&t, &tms);
#endif

                        val.setTime(OFTime(static_cast<unsigned int>(tms.tm_hour),
                            static_cast<unsigned int>(tms.tm_min),
                            static_cast<unsigned int>(tms.tm_sec)));
                        val.setDate(OFDate(static_cast<unsigned int>(tms.tm_year) + 1900,
                            static_cast<unsigned int>(tms.tm_mon) + 1,
                            static_cast<unsigned int>(tms.tm_mday)));
                        val.getISOFormattedDateTime(r, true, false, false, false);
                    }
                }
                else
                {
                    val = OFDateTime::getCurrentDateTime();
                    val.getISOFormattedDateTime(r, true, false, false, false);
                }
            }
            break;
            case actionLexer::FUNC_UPCASE:
            {
                if (m_params.size() != 1)
                    return error(EAction_IllegalParameter, "Function UC(s) requires one parameter");

                OFCondition cond = m_params.front()->asString(r, ctx);
                if (cond.bad())
                    return condition(cond);

                std::transform(r.begin(), r.end(), r.begin(), ::toupper);
            }
            break;
            case actionLexer::FUNC_LOCASE:
            {
                if (m_params.size() != 1)
                    return error(EAction_IllegalParameter, "Function LC(s) requires one parameter");

                OFCondition cond = m_params.front()->asString(r, ctx);
                if (cond.bad())
                    return condition(cond);

                std::transform(r.begin(), r.end(), r.begin(), ::tolower);
            }
            break;
            case actionLexer::FUNC_DICOM_NEWUID:
            {
                char uid[128];
                char* _new_uid = NULL;

                if (m_params.size() > 0)
                {
                    std::string prefix;
                    OFCondition cond = m_params[0]->asString(prefix, ctx);
                    if (cond.bad())
                        return condition(cond);
                    _new_uid = dcmGenerateUniqueIdentifier(uid, prefix.empty() ? NULL : prefix.c_str());
                }
                else
                    _new_uid = dcmGenerateUniqueIdentifier(uid);

                if (!_new_uid)
                    return condition(EC_IllegalCall);
                r = _new_uid;
            }
            break;
            case actionLexer::FUNC_NEWUUID:
            {
                if (!createGUID(r))
                    return condition(EC_IllegalCall);
            }
            break;
            case actionLexer::FUNC_PADL:
            {
                if (m_params.size() != 3)
                    return error(EAction_IllegalParameter, "Function PAD_LEFT(s, n, c) requires three arguments");

                OFCondition cond = m_params[0]->asString(r, ctx);
                if (cond.bad())
                    return condition(cond);

                uint64_t num;
                cond = m_params[1]->asUnsigned(num, ctx);
                if (cond.bad())
                    return condition(cond);

                std::string c;
                cond = m_params[2]->asString(c, ctx);
                if (cond.bad())
                    return condition(cond);

                if (num >= r.max_size())
                    return condition(EC_IllegalParameter);

                if (r.length() < num)
                {
                    r.reserve(num);
                    size_t ip = 0;
                    while ((r.length() + c.length()) <= num)
                    {
                        r.insert(ip, c);
                        ip += c.length();
                    }
                    size_t tl = num - r.length();
                    if (tl > 0)
                    {
                        r.insert(ip, c.substr(0, tl), num);
                    }
                }
            }
            break;
            case actionLexer::FUNC_PADR:
            {
                if (m_params.size() != 3)
                    return error(EAction_IllegalParameter, "Function PAD_RIGHT(s, n, c) requires three arguments");

                OFCondition cond = m_params[0]->asString(r, ctx);
                if (cond.bad())
                    return condition(cond);

                uint64_t num;
                cond = m_params[1]->asUnsigned(num, ctx);
                if (cond.bad())
                    return condition(cond);

                std::string c;
                cond = m_params[2]->asString(c, ctx);
                if (cond.bad())
                    return condition(cond);

                if (num >= r.max_size())
                    return condition(EC_IllegalParameter);

                if (r.length() < num)
                {
                    r.reserve(num);
                    while ((r.length() + c.length()) <= num)
                    {
                        r.append(c);
                    }
                    size_t tl = num - r.length();
                    if (tl > 0)
                    {
                        r.append(c.substr(0, tl));
                    }
                }
            }
            break;
            default:
                return condition(EC_IllegalParameter);
        }
        return EC_Normal;
    }

private:
    size_t m_token;
    std::vector<std::unique_ptr<Expression>> m_params;
};

class ExpressionScript : public Expression
{
public:
    ExpressionScript(size_t lineno, std::string script) : Expression(lineno), m_script(script)
    {
    }

    ExpressionScript(const ExpressionScript& that) = default;

    ExpressionScript(ExpressionScript&& that) = default;

    ExpressionType typeOf() const override
    {
        return ExpressionType::script;
    }

    std::unique_ptr<Expression> clone() const override
    {
        return std::make_unique<ExpressionScript>(*this);
    }

    bool requireContext() const override
    {
        return true;
    }

    OFCondition asString(std::string& r, const Context& ctx) const override
    {
        if (!ctx.luaFactory())
        {
            return error(EAction_InternalError, "LUA factory is not defined, can't calculate data");
        }

        std::unique_ptr<somi::lua::Interpreter> dscr = ctx.luaFactory()->allocate(ctx.logger());

        if (!dscr)
        {
            return error(EAction_InternalError, "Failed to create LUA interpreter");
        }

        dscr->setExecutionTimeout(10);

        OFCondition cond = dscr->loadString(m_script, "ACTION");
        if (cond.bad())
        {
            return error(
                EAction_ScriptLoadFailed, (std::string("Failed to load LUA script into interpreter: ") + cond.text()).c_str());
        }

        somi::lua::Context state(&(ctx.data()), ctx.luaFactory());

        cond = dscr->execute(state);
        if (cond.bad())
        {
            return error(EAction_ScriptExecutionFailed, (std::string("Failed to execute LUA script: ") + cond.text()).c_str());
        }

        cond = state.popStringFromStack(r);
        if (cond.bad())
        {
            return error(EAction_ReadScriptResultFailed,
                (std::string("Failed to get text result of LUA script execution: ") + cond.text()).c_str());
        }
        return EC_Normal;
    }

protected:
private:
    std::string m_script;
};

class ExpressionContextDocument : public Expression
{
public:
    ExpressionContextDocument(size_t lineno, std::string doc_name) : Expression(lineno), m_doc_name(doc_name)
    {
    }

    ExpressionContextDocument(const ExpressionContextDocument& that) = default;

    ExpressionContextDocument(ExpressionContextDocument&& that) = default;

    ExpressionType typeOf() const override
    {
        return ExpressionType::document;
    }

    const std::string& get_docname() const
    {
        return m_doc_name;
    }

    std::unique_ptr<Expression> clone() const override
    {
        return std::make_unique<ExpressionContextDocument>(*this);
    }

    bool requireContext() const override
    {
        return true;
    }

    OFCondition asString(std::string& r, const Context& ctx) const override
    {
        return ctx.cdata().getAsString(m_doc_name, 0, r);
    }

protected:
private:
    std::string m_doc_name;
};

class ExpressionDicomField : public Expression
{
public:
    ExpressionDicomField(
        size_t lineno, std::string doc_name, std::unique_ptr<Expression> path, DcmEVR evr, std::unique_ptr<Expression> defvalue)
    : Expression(lineno)
    , m_doc_name(doc_name)
    , m_path_expr(std::move(path))
    , m_evr(evr)
    , m_def_value(std::move(defvalue))
    {
        if (!m_path_expr->requireContext())
        {
            Context ctx;

            std::string str;
            OFCondition cond = m_path_expr->asString(str, ctx);
            if (cond.bad())
                throw std::invalid_argument(std::string("Invalid DICOM path: ") + cond.text());

            if (!m_path.parse(str, false).good())
                throw std::invalid_argument(std::string("Invalid DICOM path: ") + str);

            if (m_evr != EVR_UNKNOWN && !m_path.empty())
            {
                m_path.nodes().back().setEVR(m_evr);
            }
            m_path_cached = true;
        }
        else
            m_path_cached = false;
    }

    ExpressionDicomField(const ExpressionDicomField& that)
    : Expression(that)
    , m_doc_name(that.m_doc_name)
    , m_path_expr(that.m_path_expr->clone())
    , m_path(that.m_path)
    , m_evr(that.m_evr)
    , m_path_cached(that.m_path_cached)
    {
        if (that.m_def_value)
            m_def_value = that.m_def_value->clone();
    }

    ExpressionDicomField(ExpressionDicomField&& that) = default;

    ExpressionType typeOf() const override
    {
        return ExpressionType::dicom;
    }

    std::unique_ptr<Expression> clone() const override
    {
        return std::make_unique<ExpressionDicomField>(*this);
    }

    bool requireContext() const override
    {
        return true;
    }

    OFCondition get_path(const Context& ctx, somi::dicom::Path& path) const
    {
        if (m_path_cached)
        {
            path = m_path;
        }
        else
        {
            std::string path_str;

            OFCondition cond = m_path_expr->asString(path_str, ctx);
            if (cond.bad())
                return cond;

            if (!path.parse(path_str, false).good())
                return error(EAction_IllegalParameter, (std::string("Invalid DICOM path: ") + path_str).c_str());

            if (m_evr != EVR_UNKNOWN && !path.empty())
            {
                path.nodes().back().setEVR(m_evr);
            }
        }

        if (path.is_relative())
        {
            const auto& curr_path = ctx.currentDicomPath();
            if (curr_path.nodes().size() >= 2)
            {
                path.nodes().insert(path.nodes().begin(), curr_path.nodes().begin(), std::prev(curr_path.nodes().end()));
            }
        }

        return EC_Normal;
    }

    OFCondition defvalue(std::string& str, const Context& ctx) const
    {
        if (!m_def_value)
            return EC_IllegalCall;

        return m_def_value->asString(str, ctx);
    }

    OFCondition asString(std::string& r, const Context& ctx) const override
    {
        const somi::data::object* mo = ctx.getDicom(m_doc_name);
        if (!mo)
        {
            return error(EAction_IllegalParameter,
                "There is no DICOM document named '" + (m_doc_name.length() ? m_doc_name : ctx.defHL7DocumentName())
                    + "' in the context");
        }

        somi::dicom::Path path;
        OFCondition cond = get_path(ctx, path);
        if (cond.bad())
            return cond;

        somi::data::object::get_result_type res;
        somi::data::object::match_result found = mo->getElement(path, res, true);
        auto* strRes = std::get_if<std::string>(&res);
        if (found == somi::data::object::morNotFound || !strRes)
        {
            if (defvalue(r, ctx).bad())
                return EC_TagNotFound;
        }
        else
            r = *strRes;

        return EC_Normal;
    }

    OFCondition asNumber(double& r, const Context& ctx) const override
    {
        const somi::data::object* mo = ctx.getDicom(m_doc_name);
        if (!mo)
        {
            return error(EAction_IllegalParameter,
                "There is no DICOM document named '" + (m_doc_name.length() ? m_doc_name : ctx.defHL7DocumentName())
                    + "' in the context");
        }

        somi::dicom::Path path;
        OFCondition cond = get_path(ctx, path);
        if (cond.bad())
            return cond;

        somi::data::object::get_result_type res;
        somi::data::object::match_result found = mo->getElement(path, res);

        if (found == somi::data::object::morEmpty || found == somi::data::object::morNotFound)
            return EC_ItemNotFound;

        std::visit(
            [this, &cond, &r](auto&& arg)
            {
                using T = std::decay_t<decltype(arg)>;
                if constexpr (std::is_same_v<T, int64_t>)
                {
                    r = static_cast<double>(arg);
                }
                else if constexpr (std::is_same_v<T, uint64_t>)
                {
                    r = static_cast<double>(arg);
                }
                else if constexpr (std::is_same_v<T, double>)
                {
                    r = arg;
                }
                else if constexpr (std::is_same_v<T, std::string>)
                {
                    try
                    {
                        r = std::stod(arg);
                    }
                    catch (...)
                    {
                        cond = condition(EC_IllegalParameter);
                    }
                }
                else
                {
                    cond = condition(EC_ItemNotFound);
                }
            },
            res);
        return cond;
    }

    OFCondition asInteger(int64_t& r, const Context& ctx) const override
    {
        const somi::data::object* mo = ctx.getDicom(m_doc_name);
        if (!mo)
        {
            return error(EAction_IllegalParameter,
                "There is no DICOM document named '" + (m_doc_name.length() ? m_doc_name : ctx.defHL7DocumentName())
                    + "' in the context");
        }

        somi::dicom::Path path;
        OFCondition cond = get_path(ctx, path);
        if (cond.bad())
            return cond;

        somi::data::object::get_result_type res;
        somi::data::object::match_result found = mo->getElement(path, res);

        if (found == somi::data::object::morEmpty || found == somi::data::object::morNotFound)
            return EC_ItemNotFound;

        std::visit(
            [this, &cond, &r](auto&& arg)
            {
                using T = std::decay_t<decltype(arg)>;
                if constexpr (std::is_same_v<T, int64_t>)
                {
                    r = arg;
                }
                else if constexpr (std::is_same_v<T, uint64_t>)
                {
                    r = static_cast<int64_t>(arg);
                }
                else if constexpr (std::is_same_v<T, double>)
                {
                    r = static_cast<int64_t>(arg);
                }
                else if constexpr (std::is_same_v<T, std::string>)
                {
                    try
                    {
                        long long int r2 = std::stoll(arg);
                        r = r2;
                    }
                    catch (...)
                    {
                        cond = condition(EC_IllegalParameter);
                    }
                }
                else
                {
                    cond = condition(EC_ItemNotFound);
                }
            },
            res);
        return cond;
    }

private:
    std::string m_doc_name;
    std::unique_ptr<Expression> m_path_expr;
    somi::dicom::Path m_path;
    DcmEVR m_evr;
    std::unique_ptr<Expression> m_def_value;
    bool m_path_cached;
};

class ExpressionHL7Field : public Expression
{
public:
    ExpressionHL7Field(
        size_t lineno, std::string doc_name, std::unique_ptr<Expression> path_expr, std::unique_ptr<Expression> def_value)
    : Expression(lineno)
    , m_doc_name(doc_name)
    , m_path_expr(std::move(path_expr))
    , m_def_value(std::move(def_value))
    {
        if (!m_path_expr->requireContext())
        {
            Context ctx;

            std::string str;
            OFCondition cond = m_path_expr->asString(str, ctx);
            if (cond.bad())
                throw std::invalid_argument(std::string("Invalid HL7 path: ") + cond.text());

            m_hl7_path = somi::hl7::Path(str);
            m_path_cached = true;
        }
        else
            m_path_cached = true;
    }

    ExpressionHL7Field(ExpressionHL7Field&& that) = default;

    ExpressionHL7Field(const ExpressionHL7Field& that)
    : Expression(that)
    , m_doc_name(that.m_doc_name)
    , m_path_expr(that.m_path_expr->clone())
    , m_hl7_path(that.m_hl7_path)
    , m_path_cached(that.m_path_cached)
    {
        if (that.m_def_value)
            m_def_value = that.m_def_value->clone();
    }

    ExpressionType typeOf() const override
    {
        return ExpressionType::hl7;
    }

    std::unique_ptr<Expression> clone() const override
    {
        return std::make_unique<ExpressionHL7Field>(*this);
    }

    bool requireContext() const override
    {
        return true;
    }

    OFCondition get_path(const Context& ctx, somi::hl7::Path& path) const
    {
        if (m_path_cached)
        {
            path = m_hl7_path;
            return EC_Normal;
        }

        try
        {
            std::string str;
            OFCondition cond = m_path_expr->asString(str, ctx);
            if (cond.bad())
                return cond;

            path = somi::hl7::Path(str);
        }
        catch (const std::exception& e)
        {
            return error(EAction_IllegalParameter, std::string("Invalid HL7 path: ") + e.what());
        }

        return EC_Normal;
    }

    OFCondition defvalue(std::string& str, const Context& ctx) const
    {
        if (!m_def_value)
            return EC_IllegalCall;

        return m_def_value->asString(str, ctx);
    }

    OFCondition asString(std::string& r, const Context& ctx) const override
    {
        const somi::hl7::Message* msg = ctx.getHL7(m_doc_name);
        if (!msg)
        {
            return error(EAction_IllegalParameter,
                "There is no HL7 document named '" + (m_doc_name.length() ? m_doc_name : ctx.defHL7DocumentName())
                    + "' in the context");
        }

        somi::hl7::Path hl7_path;

        OFCondition cond = get_path(ctx, hl7_path);
        if (cond.bad())
            return cond;

        r = msg->toString(hl7_path);

        return EC_Normal;
    }

private:
    std::string m_doc_name;
    std::unique_ptr<Expression> m_path_expr;
    somi::hl7::Path m_hl7_path;
    bool m_path_cached;
    std::unique_ptr<Expression> m_def_value;
};

class ExpressionKeyValue : public Expression
{
public:
    ExpressionKeyValue(
        size_t lineno, std::unique_ptr<Expression> key_name, std::unique_ptr<Expression> def_value, unsigned int lifetime)
    : Expression(lineno)
    , m_key_name(std::move(key_name))
    , m_def_value(std::move(def_value))
    , m_lifetime(lifetime)
    {
    }

    ExpressionKeyValue(const ExpressionKeyValue& that)
    : Expression(that)
    , m_key_name(that.m_key_name->clone())
    , m_lifetime(that.m_lifetime)
    {
        if (that.m_def_value)
            m_def_value = that.m_def_value->clone();
    }

    ExpressionKeyValue(ExpressionKeyValue&& that) = default;

    std::unique_ptr<Expression> clone() const override
    {
        return std::make_unique<ExpressionKeyValue>(*this);
    }

    bool requireContext() const override
    {
        return true;
    }

    OFCondition keypath(std::string& str, const Context& ctx) const
    {
        return m_key_name->asString(str, ctx);
    }

    OFCondition defvalue(std::string& str, const Context& ctx) const
    {
        if (!m_def_value)
            return EC_IllegalCall;

        return m_def_value->asString(str, ctx);
    }

    OFCondition asString(std::string& r, const Context& ctx) const override
    {
        if (!ctx.keyValues())
        {
            return makeOFCondition(OFM_somicond, EAction_InternalError, OF_error, "Key Values engine is not defined");
        }

        std::string key;
        OFCondition cond = keypath(key, ctx);
        if (cond.bad())
            return cond;

        cond = ctx.keyValues()->getValue(key, r, 0);
        if (cond.good())
            return cond;

        if (cond != EC_SomiDataKeyValueNotFound)
            return cond;

        cond = defvalue(r, ctx);
        if (cond.bad())
            return EC_SomiDataKeyValueNotFound;

        if (m_lifetime)
        {
            // если было указано время жизни то дефолтное значение записываем в KV
            cond = ctx.keyValues()->setValue(key, m_lifetime, r);
        }

        return EC_Normal;
    }

    OFCondition asNumber([[maybe_unused]] double& r, [[maybe_unused]] const Context& ctx) const override
    {
        return EC_Normal;
    }

    OFCondition asInteger([[maybe_unused]] int64_t& r, [[maybe_unused]] const Context& ctx) const override
    {
        return EC_Normal;
    }

private:
    std::unique_ptr<Expression> m_key_name;
    std::unique_ptr<Expression> m_def_value;
    unsigned int m_lifetime;
};

class ExpressionAutoSequence : public Expression
{
public:
    ExpressionAutoSequence(size_t lineno, std::unique_ptr<Expression> seq_name)
    : Expression(lineno)
    , m_seq_name(std::move(seq_name))
    {
        if (!m_seq_name->requireContext())
        {
            Context ctx;

            OFCondition cond = m_seq_name->asString(m_seq_name_str, ctx);
            if (cond.bad())
                throw std::invalid_argument(std::string("Invalid sequence name: ") + cond.text());

            m_seq_name_cached = true;
        }
        else
            m_seq_name_cached = false;
    }

    ExpressionAutoSequence(const ExpressionAutoSequence& that)
    : Expression(that)
    , m_seq_name(that.m_seq_name->clone())
    , m_seq_name_str(that.m_seq_name_str)
    , m_seq_name_cached(that.m_seq_name_cached)
    {
    }

    ExpressionAutoSequence(ExpressionAutoSequence&& that) = default;

    std::unique_ptr<Expression> clone() const override
    {
        return std::make_unique<ExpressionAutoSequence>(*this);
    }

    bool requireContext() const override
    {
        return true;
    }

    OFCondition seqname(std::string& str, const Context& ctx) const
    {
        if (m_seq_name_cached)
        {
            str = m_seq_name_str;
            return EC_Normal;
        }

        return m_seq_name->asString(str, ctx);
    }

    OFCondition asString(std::string& r, const Context& ctx) const override
    {
        if (!ctx.autoSequences())
        {
            return makeOFCondition(OFM_somicond, EAction_InternalError, OF_error, "Auto sequences engine is not defined");
        }

        std::string name;
        OFCondition cond = seqname(name, ctx);
        if (cond.bad())
            return cond;

        r = std::to_string(ctx.autoSequences()->getValue(name, true));

        return EC_Normal;
    }

private:
    std::unique_ptr<Expression> m_seq_name;
    std::string m_seq_name_str;
    bool m_seq_name_cached;
};

class ExpressionConcat : public Expression
{
public:
    ExpressionConcat(size_t lineno, std::unique_ptr<Expression> left, std::unique_ptr<Expression> right)
    : Expression(lineno)
    , m_left(std::move(left))
    , m_right(std::move(right))
    {
    }

    ExpressionConcat(ExpressionConcat&& that) = default;

    ExpressionConcat(const ExpressionConcat& that)
    : Expression(that)
    , m_left(that.m_left->clone())
    , m_right(that.m_right->clone())
    {
    }

    OFCondition asString(std::string& r, const Context& ctx) const override
    {
        std::string s1, s2;

        OFCondition rc = m_left->asString(s1, ctx);
        if (rc.bad())
            return makeOFCondition(OFM_somitran,
                EAction_InvalidOperand,
                OF_error,
                (std::string("invalid operand 1 - cant be presented as string: ") + rc.text()).c_str());

        rc = m_right->asString(s2, ctx);
        if (rc.bad())
            return makeOFCondition(OFM_somitran,
                EAction_InvalidOperand,
                OF_error,
                (std::string("invalid operand 2 - cant be presented as string: ") + rc.text()).c_str());

        r = s1 + s2;

        return EC_Normal;
    }

    std::unique_ptr<Expression> clone() const override
    {
        return std::make_unique<ExpressionConcat>(*this);
    }

    bool requireContext() const override
    {
        return m_left->requireContext() || m_right->requireContext();
    }

protected:
private:
    std::unique_ptr<Expression> m_left, m_right;
};

class ExpressionRegexSearchReplace : public Expression
{
public:
    // for ex: s/pattern/replacement/i
    ExpressionRegexSearchReplace(size_t lineno,
        std::unique_ptr<Expression> left,
        std::string opcode,
        std::string pattern,
        std::string replacement,
        std::string options)
    : Expression(lineno)
    , m_left(std::move(left))
    , m_opcode(opcode)
    , m_expression(pattern)
    , m_replacement(replacement)
    , m_options(options)
    {
        try
        {
            std::regex::flag_type refl = std::regex::ECMAScript | std::regex::optimize;

            if (m_options.find_first_of("i") != std::string::npos)
                refl |= std::regex::icase;

            m_pattern = std::regex(m_expression, refl);
        }
        catch (const std::regex_error& e)
        {
            std::string tmp_msg = "Unable to compile regular expression: " + m_expression + ", " + e.what();
            throw std::invalid_argument(tmp_msg);
        }
    }

    ExpressionRegexSearchReplace(const ExpressionRegexSearchReplace& that)
    : Expression(that)
    , m_left(that.m_left->clone())
    , m_opcode(that.m_opcode)
    , m_expression(that.m_expression)
    , m_replacement(that.m_replacement)
    , m_options(that.m_options)
    , m_pattern(that.m_pattern)
    {
    }

    ExpressionRegexSearchReplace(ExpressionRegexSearchReplace&&) = default;

    OFCondition asString(std::string& r, const Context& ctx) const override
    {
        std::string str;
        OFCondition rc = m_left->asString(str, ctx);
        if (rc.bad())
            return makeOFCondition(OFM_somitran,
                EAction_InvalidOperand,
                OF_error,
                (std::string("Failed to get operand as a string: ") + rc.text()).c_str());

        try
        {
            r = std::regex_replace(str, m_pattern, m_replacement);
        }
        catch (std::regex_error& e)
        {
            std::string tmp_msg = std::string("Failed to search/replace using regular expression: ") + m_opcode + "/"
                + m_expression + "/" + m_replacement + "/" + m_options + " =~ " + str + ", " + e.what();
            return makeOFCondition(OFM_somitran, EAction_InvalidOperand, OF_error, tmp_msg.c_str());
        }

        return EC_Normal;
    }

    std::unique_ptr<Expression> clone() const override
    {
        return std::make_unique<ExpressionRegexSearchReplace>(*this);
    }

    bool requireContext() const override
    {
        return true;
    }

private:
    std::unique_ptr<Expression> m_left;
    std::string m_opcode;
    std::string m_expression;
    std::string m_replacement;
    std::string m_options;

    std::regex m_pattern;
};

class ExpressionRegexSearchReplaceUTF8 : public Expression
{
public:
    // for ex: s/pattern/replacement/i
    ExpressionRegexSearchReplaceUTF8(size_t lineno,
        std::unique_ptr<Expression> left,
        std::string opcode,
        std::string pattern,
        std::string replacement,
        std::string options)
    : Expression(lineno)
    , m_left(std::move(left))
    , m_opcode(opcode)
    , m_expression(pattern)
    , m_replacement(replacement)
    , m_options(options)
    {
        try
        {
            std::wstring wexpression = m_converter.from_bytes(pattern);
            m_wreplacement = m_converter.from_bytes(replacement);

            std::regex::flag_type refl = std::regex::ECMAScript | std::regex::optimize;

            if (m_options.find_first_of("i") != std::string::npos)
                refl |= std::regex::icase;

            m_wpattern = std::wregex(wexpression, refl);
        }
        catch (const std::regex_error& e)
        {
            std::string tmp_msg = "Unable to compile regular expression: " + m_expression + ", " + e.what();
            throw std::invalid_argument(tmp_msg);
        }
    }

    ExpressionRegexSearchReplaceUTF8(const ExpressionRegexSearchReplaceUTF8& that)
    : Expression(that)
    , m_converter()
    , m_left(that.m_left->clone())
    , m_opcode(that.m_opcode)
    , m_expression(that.m_expression)
    , m_replacement(that.m_replacement)
    , m_wreplacement(that.m_wreplacement)
    , m_options(that.m_options)
    , m_wpattern(that.m_wpattern)
    {
    }

    ExpressionRegexSearchReplaceUTF8(ExpressionRegexSearchReplaceUTF8&& that)
    : m_converter()
    , m_left(std::move(that.m_left))
    , m_opcode(std::move(that.m_opcode))
    , m_expression(std::move(that.m_expression))
    , m_replacement(std::move(that.m_replacement))
    , m_wreplacement(std::move(that.m_wreplacement))
    , m_options(std::move(that.m_options))
    , m_wpattern(std::move(that.m_wpattern))
    {
    }

    OFCondition asString(std::string& r, const Context& ctx) const override
    {
        std::string str;
        OFCondition rc = m_left->asString(str, ctx);
        if (rc.bad())
            return makeOFCondition(OFM_somitran,
                EAction_InvalidOperand,
                OF_error,
                (std::string("Failed to get operand as a string: ") + rc.text()).c_str());

        try
        {
            std::wstring wstr = m_converter.from_bytes(str);

            r = m_converter.to_bytes(std::regex_replace(wstr, m_wpattern, m_wreplacement));
        }
        catch (std::regex_error& e)
        {
            std::string tmp_msg = std::string("Failed to search/replace using regular expression: ") + m_opcode + "/"
                + m_expression + "/" + m_replacement + "/" + m_options + " =~ " + str + ", " + e.what();
            return makeOFCondition(OFM_somitran, EAction_InvalidOperand, OF_error, tmp_msg.c_str());
        }

        return EC_Normal;
    }

    std::unique_ptr<Expression> clone() const override
    {
        return std::make_unique<ExpressionRegexSearchReplaceUTF8>(*this);
    }

    bool requireContext() const override
    {
        return true;
    }

private:
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
    mutable std::wstring_convert<std::codecvt_utf8_utf16<wchar_t>> m_converter;
#pragma GCC diagnostic pop

    std::unique_ptr<Expression> m_left;
    std::string m_opcode;
    std::string m_expression;
    std::string m_replacement;
    std::wstring m_wreplacement;
    std::string m_options;

    std::wregex m_wpattern;
};

class Action
{
public:
    Action(size_t lineno) : m_line_number(lineno)
    {
    }

    Action(Action&&) = default;

    Action(const Action&) = default;

    virtual OFCondition execute(Context& ctx) const = 0;

    virtual std::unique_ptr<Action> clone() const = 0;

    virtual ~Action()
    {
    }

    size_t line_number() const
    {
        return m_line_number;
    }

    OFCondition error(unsigned short err, std::string message) const
    {
        return makeOFCondition(OFM_somitran, err, OF_error, (message + ", line: " + std::to_string(line_number())).c_str());
    }

    OFCondition condition(const OFCondition& cond) const
    {
        return makeOFCondition(cond.module(),
            cond.code(),
            cond.status(),
            (std::string(cond.text()) + ", line: " + std::to_string(line_number())).c_str());
    }

private:
    size_t m_line_number;
};

class ActionSetDefDicom : public Action
{
public:
    ActionSetDefDicom(size_t lineno, std::string doc_name) : Action(lineno), m_doc_name(doc_name)
    {
        if (doc_name.empty())
            throw std::invalid_argument("Invalid default DICOM document name");
    }

    ActionSetDefDicom(const ActionSetDefDicom&) = default;
    ActionSetDefDicom(ActionSetDefDicom&&) = default;

    std::unique_ptr<Action> clone() const override
    {
        return std::make_unique<ActionSetDefDicom>(*this);
    }

    OFCondition execute(Context& ctx) const override
    {
        ctx.defDicomDocumentName(m_doc_name);
        return EC_Normal;
    }

private:
    std::string m_doc_name;
};

class ActionSetDefHL7 : public Action
{
public:
    ActionSetDefHL7(size_t lineno, std::string doc_name) : Action(lineno), m_doc_name(doc_name)
    {
        if (doc_name.empty())
            throw std::invalid_argument("Invalid default HL7 document name");
    }

    ActionSetDefHL7(const ActionSetDefHL7&) = default;
    ActionSetDefHL7(ActionSetDefHL7&&) = default;

    std::unique_ptr<Action> clone() const override
    {
        return std::make_unique<ActionSetDefHL7>(*this);
    }

    OFCondition execute(Context& ctx) const override
    {
        ctx.defHL7DocumentName(m_doc_name);
        return EC_Normal;
    }

private:
    std::string m_doc_name;
};

class ActionScript : public Action
{
public:
    ActionScript(size_t lineno, std::string script) : Action(lineno), script_(script)
    {
    }

    std::unique_ptr<Action> clone() const override
    {
        return std::make_unique<ActionScript>(*this);
    }

    OFCondition execute(Context& ctx) const override
    {
        if (!ctx.luaFactory())
        {
            return makeOFCondition(
                OFM_somicond, EAction_InternalError, OF_error, "LUA factory is not defined, can't solve condition");
        }

        std::unique_ptr<somi::lua::Interpreter> dscr = ctx.luaFactory()->allocate(ctx.logger());

        if (!dscr)
        {
            return makeOFCondition(OFM_somicond, EAction_InternalError, OF_error, "Failed to create LUA interpreter");
        }

        dscr->setExecutionTimeout(10);

        OFCondition cond = dscr->loadString(script_, "ACTION");
        if (cond.bad())
        {
            return makeOFCondition(OFM_somicond,
                EAction_ScriptLoadFailed,
                OF_error,
                (std::string("Failed to load LUA script into interpreter: ") + cond.text()).c_str());
        }

        somi::lua::Context state(&(ctx.data()), ctx.luaFactory());

#if 0
        if (ctx.dset())
        {
            state.data.pushDicom("dicom", std::unique_ptr<somi::data::object>((new somi::data::object())->attach(*(ctx.dset()))));
        }

        if (ctx.msg())
        {
            state.data.pushHL7("hl7", std::make_unique<somi::hl7::Message>(*(ctx.msg())));
        }
#endif

        cond = dscr->execute(state);
        if (cond.bad())
        {
            return makeOFCondition(OFM_somicond,
                EAction_ScriptExecutionFailed,
                OF_error,
                (std::string("Failed to execute LUA script: ") + cond.text()).c_str());
        }

        return EC_Normal;
    }


protected:
private:
    std::string script_;
};

class ActionDicom : public Action
{
public:
    ActionDicom(size_t lineno, std::string doc_name, std::unique_ptr<Expression> path_expr, bool allow_ranges, DcmEVR evr)
    : Action(lineno)
    , m_doc_name(doc_name)
    , m_path_expr(std::move(path_expr))
    , m_allow_ranges(allow_ranges)
    , m_evr(evr)
    {
        if (!m_path_expr->requireContext())
        {
            Context ctx;

            std::string str;
            OFCondition cond = m_path_expr->asString(str, ctx);
            if (cond.bad())
                throw std::invalid_argument(std::string("Invalid DICOM path: ") + cond.text());

            if (!m_path.parse(str, m_allow_ranges).good())
                throw std::invalid_argument(std::string("Invalid DICOM path: ") + str);

            if (m_evr != EVR_UNKNOWN && !m_path.empty())
            {
                m_path.nodes().back().setEVR(m_evr);
            }
            m_path_cached = true;
        }
        else
            m_path_cached = false;
    }

    ActionDicom(const ActionDicom& that)
    : Action(that)
    , m_doc_name(that.m_doc_name)
    , m_path_expr(that.m_path_expr->clone())
    , m_path(that.m_path)
    , m_evr(that.m_evr)
    , m_path_cached(that.m_path_cached)
    {
        m_allow_ranges = that.m_allow_ranges;
    }

    ActionDicom(ActionDicom&& that) = default;

    OFCondition get_path(const Context& ctx, somi::dicom::Path& path) const
    {
        if (m_path_cached)
        {
            path = m_path;
            return EC_Normal;
        }

        std::string path_str;

        OFCondition cond = m_path_expr->asString(path_str, ctx);
        if (cond.bad())
            return cond;

        if (!path.parse(path_str, m_allow_ranges).good())
            return makeOFCondition(
                OFM_somitran, EAction_IllegalParameter, OF_error, (std::string("Invalid DICOM path: ") + path_str).c_str());

        if (m_evr != EVR_UNKNOWN && !path.empty())
        {
            path.nodes().back().setEVR(m_evr);
        }

        return EC_Normal;
    }

    OFCondition iterate(const Context& ctx,
        somi::data::object& obj,
        const std::function<bool(const somi::dicom::Path&, somi::data::object&)>& func) const
    {
        somi::dicom::Path path;
        OFCondition cond = get_path(ctx, path);

        return obj.iterate_rw(path, 0, func);
    }

protected:
    std::string m_doc_name;

private:
    std::unique_ptr<Expression> m_path_expr;

    somi::dicom::Path m_path;
    bool m_allow_ranges;
    DcmEVR m_evr;
    bool m_path_cached;
};

class ActionDicomCreate : public ActionDicom
{
public:
    ActionDicomCreate(size_t lineno,
        std::string doc_name,
        std::unique_ptr<Expression> path_expr,
        DcmEVR evr,
        std::unique_ptr<Expression> expression)
    : ActionDicom(lineno, doc_name, std::move(path_expr), false, evr)
    , m_expression(std::move(expression))
    {
    }

    ActionDicomCreate(const ActionDicomCreate& that) : ActionDicom(that), m_expression(that.m_expression->clone())
    {
    }

    ActionDicomCreate(ActionDicomCreate&& that) = default;

    std::unique_ptr<Action> clone() const override
    {
        return std::make_unique<ActionDicomCreate>(*this);
    }

    OFCondition execute(Context& ctx) const override
    {
        somi::data::object* mo = ctx.getDicom(m_doc_name, true);
        if (!mo)
        {
            return error(EAction_IllegalParameter,
                "There is no DICOM document named '" + (m_doc_name.length() ? m_doc_name : ctx.defDicomDocumentName())
                    + "' in the context");
        }

        OFCondition cond, cond2 = EC_Normal;
        cond = iterate(ctx,
            *mo,
            [this, &ctx, &cond2](const somi::dicom::Path& path, somi::data::object& data) -> bool
            {
                if (path.empty())
                    // такого не может быть
                    return true;

                if (data.checkExists(path.nodes().back()))
                    // узел уже существует, продолжаем
                    return true;

                // прописываем путь до текущего изменяемого элемента
                auto curr_path = ctx.currentDicomPath(path);
                std::string str;
                OFCondition cond_ = m_expression->asString(str, ctx);
                // возвращаем текущий путь обратно
                ctx.currentDicomPath(std::move(curr_path));
                if (cond_.bad())
                {
                    // возвращаем код ошибки, прерываем сценарий
                    cond2 = condition(cond_);
                    return false;
                }
                cond_ = data.setElement(path.nodes().back(), str);
                if (cond_.bad())
                {
                    // возвращаем код ошибки, прерываем сценарий
                    cond2 = condition(cond_);
                    return false;
                }
                // продолжаем обход
                return true;
            });

        if (cond.bad())
            return cond;

        if (cond2.bad())
            return cond2;

        return EC_Normal;
    }

private:
    std::unique_ptr<Expression> m_expression;
};

class ActionDicomSet : public ActionDicom
{
public:
    ActionDicomSet(size_t lineno,
        std::string doc_name,
        std::unique_ptr<Expression> path_expr,
        DcmEVR evr,
        std::unique_ptr<Expression> expression)
    : ActionDicom(lineno, doc_name, std::move(path_expr), false, evr)
    , m_expression(std::move(expression))
    {
    }

    ActionDicomSet(const ActionDicomSet& that) : ActionDicom(that), m_expression(that.m_expression->clone())
    {
    }

    ActionDicomSet(ActionDicomSet&& that) = default;

    std::unique_ptr<Action> clone() const override
    {
        return std::make_unique<ActionDicomSet>(*this);
    }

    OFCondition execute(Context& ctx) const override
    {
        somi::data::object* mo = ctx.getDicom(m_doc_name, true);
        if (!mo)
        {
            return error(EAction_IllegalParameter,
                "There is no DICOM document named '" + (m_doc_name.length() ? m_doc_name : ctx.defDicomDocumentName())
                    + "' in the context");
        }

        OFCondition cond, cond2 = EC_Normal;
        cond = iterate(ctx,
            *mo,
            [this, &ctx, &cond2](const somi::dicom::Path& path, somi::data::object& data) -> bool
            {
                if (path.empty())
                    // такого не может быть, продолжаем
                    return false;
                // прописываем путь до текущего изменяемого элемента
                auto curr_path = ctx.currentDicomPath(path);
                std::string str;
                OFCondition cond_ = m_expression->asString(str, ctx);
                // возвращаем текущий путь обратно
                ctx.currentDicomPath(std::move(curr_path));
                if (cond_.bad())
                {
                    // возвращаем код ошибки, прерываем сценарий
                    cond2 = condition(cond_);
                    return false;
                }
                cond_ = data.setElement(path.nodes().back(), str);
                if (cond_.bad())
                {
                    // возвращаем код ошибки, прерываем сценарий
                    cond2 = condition(cond_);
                    return false;
                }
                // продолжаем обход
                return true;
            });

        if (cond.bad())
            return cond;

        if (cond2.bad())
            return cond2;

        return EC_Normal;
    }

private:
    std::unique_ptr<Expression> m_expression;
};

class ActionDicomInsert : public ActionDicom
{
public:
    ActionDicomInsert(size_t lineno,
        std::string doc_name,
        std::unique_ptr<Expression> path_expr,
        DcmEVR evr,
        std::unique_ptr<Expression> expression)
    : ActionDicom(lineno, doc_name, std::move(path_expr), false, evr)
    , m_expression(std::move(expression))
    {
    }

    ActionDicomInsert(const ActionDicomInsert& that) : ActionDicom(that), m_expression(that.m_expression->clone())
    {
    }

    ActionDicomInsert(ActionDicomInsert&& that) = default;

    std::unique_ptr<Action> clone() const override
    {
        return std::make_unique<ActionDicomInsert>(*this);
    }

    OFCondition execute(Context& ctx) const override
    {
        somi::data::object* mo = ctx.getDicom(m_doc_name, true);
        if (!mo)
        {
            return error(EAction_IllegalParameter,
                "There is no DICOM document named '" + (m_doc_name.length() ? m_doc_name : ctx.defDicomDocumentName())
                    + "' in the context");
        }

        OFCondition cond, cond2 = EC_Normal;
        cond = iterate(ctx,
            *mo,
            [this, &ctx, &cond2](const somi::dicom::Path& path, somi::data::object& data) -> bool
            {
                if (path.empty())
                    // такого не может быть, продолжаем
                    return true;
                // прописываем путь до текущего изменяемого элемента
                auto curr_path = ctx.currentDicomPath(path);
                std::string str;
                OFCondition cond_ = m_expression->asString(str, ctx);
                // возвращаем текущий путь обратно
                ctx.currentDicomPath(std::move(curr_path));
                if (cond_.bad())
                {
                    // возвращаем код ошибки, прерываем сценарий
                    cond2 = condition(cond_);
                    return false;
                }
                cond_ = data.insertElement(path.nodes().back(), str);
                if (cond_.bad())
                {
                    // возвращаем код ошибки, прерываем сценарий
                    cond2 = condition(cond_);
                    return false;
                }
                // продолжаем обход
                return true;
            });

        if (cond.bad())
            return cond;

        if (cond2.bad())
            return cond2;

        return EC_Normal;
    }

private:
    std::unique_ptr<Expression> m_expression;
};

class ActionDicomModify : public ActionDicom
{
public:
    ActionDicomModify(size_t lineno,
        std::string doc_name,
        std::unique_ptr<Expression> path_expr,
        DcmEVR evr,
        std::unique_ptr<Expression> expression)
    : ActionDicom(lineno, doc_name, std::move(path_expr), false, evr)
    , m_expression(std::move(expression))
    {
    }

    ActionDicomModify(const ActionDicomModify& that) : ActionDicom(that), m_expression(that.m_expression->clone())
    {
    }

    ActionDicomModify(ActionDicomModify&& that) = default;

    std::unique_ptr<Action> clone() const override
    {
        return std::make_unique<ActionDicomModify>(*this);
    }

    OFCondition execute(Context& ctx) const override
    {
        somi::data::object* mo = ctx.getDicom(m_doc_name, true);
        if (!mo)
        {
            return error(EAction_IllegalParameter,
                "There is no DICOM document named '" + (m_doc_name.length() ? m_doc_name : ctx.defDicomDocumentName())
                    + "' in the context");
        }

        OFCondition cond, cond2 = EC_Normal;
        cond = iterate(ctx,
            *mo,
            [this, &ctx, &cond2](const somi::dicom::Path& path, somi::data::object& data) -> bool
            {
                if (path.empty())
                    // такого не может быть, продолжаем
                    return true;

                if (!data.checkExists(path.nodes().back()))
                    // поля не существует, хорошо, продолжаем обход
                    return true;

                // прописываем путь до текущего изменяемого элемента
                auto curr_path = ctx.currentDicomPath(path);
                std::string str;
                OFCondition cond_ = m_expression->asString(str, ctx);
                // возвращаем текущий путь обратно
                ctx.currentDicomPath(std::move(curr_path));
                if (cond_.bad())
                {
                    // возвращаем код ошибки, прерываем сценарий
                    cond2 = condition(cond_);
                    return false;
                }
                cond_ = data.setElement(path.nodes().back(), str);
                if (cond_.bad())
                {
                    // возвращаем код ошибки, прерываем сценарий
                    cond2 = condition(cond_);
                    return false;
                }
                // продолжаем обход
                return true;
            });

        if (cond.bad())
            return cond;

        if (cond2.bad())
            return cond2;

        return EC_Normal;
    }

private:
    std::unique_ptr<Expression> m_expression;
};

class ActionDicomRemove : public ActionDicom
{
public:
    ActionDicomRemove(size_t lineno, std::string doc_name, std::unique_ptr<Expression> path_expr, DcmEVR evr)
    : ActionDicom(lineno, doc_name, std::move(path_expr), true, evr)
    {
    }

    ActionDicomRemove(const ActionDicomRemove& that) = default;

    ActionDicomRemove(ActionDicomRemove&& that) = default;

    std::unique_ptr<Action> clone() const override
    {
        return std::make_unique<ActionDicomRemove>(*this);
    }

    OFCondition execute(Context& ctx) const override
    {
        somi::data::object* mo = ctx.getDicom(m_doc_name, false);
        if (!mo)
        {
            return error(EAction_IllegalParameter,
                "There is no DICOM document named '" + (m_doc_name.length() ? m_doc_name : ctx.defDicomDocumentName())
                    + "' in the context");
        }

        somi::dicom::Path path;
        OFCondition cond = get_path(ctx, path);
        if (cond.bad())
            return condition(cond);

        cond = mo->removeElement(path);
        if (cond.bad() && cond != EC_TagNotFound)
            return condition(cond);

        return EC_Normal;
    }
};

class ActionHL7 : public Action
{
public:
    ActionHL7(size_t lineno, std::string doc_name, std::unique_ptr<Expression> path_expr)
    : Action(lineno)
    , m_doc_name(doc_name)
    , m_path_expr(std::move(path_expr))
    {
        if (!m_path_expr->requireContext())
        {
            Context ctx;

            std::string path_str;
            OFCondition cond = m_path_expr->asString(path_str, ctx);
            if (cond.bad())
                throw std::invalid_argument(std::string("Invalid HL7 path: ") + cond.text());

            m_hl7_path = somi::hl7::Path(path_str);
            m_path_cached = true;
        }
        else
            m_path_cached = true;
    }

    ActionHL7(const ActionHL7& that)
    : Action(that)
    , m_doc_name(that.m_doc_name)
    , m_path_expr(that.m_path_expr->clone())
    , m_hl7_path(that.m_hl7_path)
    , m_path_cached(that.m_path_cached)
    {
    }

    ActionHL7(ActionHL7&& that) = default;

    OFCondition get_path(const Context& ctx, somi::hl7::Path& path) const
    {
        if (m_path_cached)
        {
            path = m_hl7_path;
            return EC_Normal;
        }

        try
        {
            std::string str;
            OFCondition cond = m_path_expr->asString(str, ctx);
            if (cond.bad())
                return cond;

            path = somi::hl7::Path(str);
        }
        catch (const std::exception& e)
        {
            return error(EAction_IllegalParameter, std::string("Invalid HL7 path: ") + e.what());
        }

        return EC_Normal;
    }

protected:
    std::string m_doc_name;

private:
    std::unique_ptr<Expression> m_path_expr;
    somi::hl7::Path m_hl7_path;
    bool m_path_cached;
};

class ActionHL7Create : public ActionHL7
{
public:
    ActionHL7Create(
        size_t lineno, std::string doc_name, std::unique_ptr<Expression> path_expr, std::unique_ptr<Expression> expression)
    : ActionHL7(lineno, doc_name, std::move(path_expr))
    , m_expression(std::move(expression))
    {
    }

    ActionHL7Create(const ActionHL7Create& that) : ActionHL7(that), m_expression(that.m_expression->clone())
    {
    }

    ActionHL7Create(ActionHL7Create&& that) = default;

    std::unique_ptr<Action> clone() const override
    {
        return std::make_unique<ActionHL7Create>(*this);
    }

    OFCondition execute(Context& ctx) const override
    {
        auto msg = ctx.getHL7(m_doc_name, true);
        if (!msg)
        {
            return error(EAction_IllegalParameter,
                "There is no HL7 document named '" + (m_doc_name.length() ? m_doc_name : ctx.defHL7DocumentName())
                    + "' in the context");
        }

        somi::hl7::Path hl7_path;

        OFCondition cond = get_path(ctx, hl7_path);
        if (cond.bad())
            return cond;

        if (!hl7_path.empty() && msg->exists(hl7_path))
            return EC_Normal;

        std::string str;

        cond = m_expression->asString(str, ctx);
        if (cond.bad())
            return cond;

        bool r = msg->set(hl7_path, str);

        return r ? EC_Normal : EC_IllegalParameter;
    }

private:
    std::unique_ptr<Expression> m_expression;
};

class ActionHL7Set : public ActionHL7
{
public:
    ActionHL7Set(
        size_t lineno, std::string doc_name, std::unique_ptr<Expression> path_expr, std::unique_ptr<Expression> expression)
    : ActionHL7(lineno, doc_name, std::move(path_expr))
    , m_expression(std::move(expression))
    {
    }

    ActionHL7Set(const ActionHL7Set& that) : ActionHL7(that), m_expression(that.m_expression->clone())
    {
    }

    ActionHL7Set(ActionHL7Set&& that) = default;

    std::unique_ptr<Action> clone() const override
    {
        return std::make_unique<ActionHL7Set>(*this);
    }

    OFCondition execute(Context& ctx) const override
    {
        auto msg = ctx.getHL7(m_doc_name, true);
        if (!msg)
        {
            return error(EAction_IllegalParameter,
                "There is no HL7 document named '" + (m_doc_name.length() ? m_doc_name : ctx.defHL7DocumentName())
                    + "' in the context");
        }

        std::string str;

        OFCondition cond = m_expression->asString(str, ctx);
        if (cond.bad())
            return cond;

        somi::hl7::Path hl7_path;

        cond = get_path(ctx, hl7_path);
        if (cond.bad())
            return cond;

        bool r = msg->set(hl7_path, str);

        return r ? EC_Normal : EC_IllegalParameter;
    }

private:
    std::unique_ptr<Expression> m_expression;
};

class ActionHL7Modify : public ActionHL7
{
public:
    ActionHL7Modify(
        size_t lineno, std::string doc_name, std::unique_ptr<Expression> path_expr, std::unique_ptr<Expression> expression)
    : ActionHL7(lineno, doc_name, std::move(path_expr))
    , m_expression(std::move(expression))
    {
    }

    ActionHL7Modify(const ActionHL7Modify& that) : ActionHL7(that), m_expression(that.m_expression->clone())
    {
    }

    ActionHL7Modify(ActionHL7Modify&& that) = default;

    std::unique_ptr<Action> clone() const override
    {
        return std::make_unique<ActionHL7Modify>(*this);
    }

    OFCondition execute(Context& ctx) const override
    {
        auto msg = ctx.getHL7(m_doc_name, true);
        if (!msg)
        {
            return error(EAction_IllegalParameter,
                "There is no HL7 document named '" + (m_doc_name.length() ? m_doc_name : ctx.defHL7DocumentName())
                    + "' in the context");
        }

        somi::hl7::Path hl7_path;

        OFCondition cond = get_path(ctx, hl7_path);
        if (cond.bad())
            return cond;

        if (!msg->exists(hl7_path))
            return EC_Normal;

        std::string str;

        cond = m_expression->asString(str, ctx);
        if (cond.bad())
            return cond;

        bool r = msg->set(hl7_path, str);

        return r ? EC_Normal : EC_IllegalParameter;
    }

private:
    std::unique_ptr<Expression> m_expression;
};

class ActionHL7Insert : public ActionHL7
{
public:
    ActionHL7Insert(
        size_t lineno, std::string doc_name, std::unique_ptr<Expression> path_expr, std::unique_ptr<Expression> expression)
    : ActionHL7(lineno, doc_name, std::move(path_expr))
    , m_expression(std::move(expression))
    {
    }

    ActionHL7Insert(const ActionHL7Insert& that) : ActionHL7(that), m_expression(that.m_expression->clone())
    {
    }

    ActionHL7Insert(ActionHL7Insert&& that) = default;

    std::unique_ptr<Action> clone() const override
    {
        return std::make_unique<ActionHL7Insert>(*this);
    }

    OFCondition execute(Context& ctx) const override
    {
        auto msg = ctx.getHL7(m_doc_name, true);
        if (!msg)
        {
            return error(EAction_IllegalParameter,
                "There is no HL7 document named '" + (m_doc_name.length() ? m_doc_name : ctx.defHL7DocumentName())
                    + "' in the context");
        }

        std::string str;

        OFCondition cond = m_expression->asString(str, ctx);
        if (cond.bad())
            return cond;

        somi::hl7::Path hl7_path;

        cond = get_path(ctx, hl7_path);
        if (cond.bad())
            return cond;

        bool r = msg->insert(hl7_path, str);

        return r ? EC_Normal : EC_IllegalParameter;
    }

private:
    std::unique_ptr<Expression> m_expression;
};

class ActionHL7Remove : public ActionHL7
{
public:
    ActionHL7Remove(size_t lineno, std::string doc_name, std::unique_ptr<Expression> path)
    : ActionHL7(lineno, doc_name, std::move(path))
    {
    }

    ActionHL7Remove(const ActionHL7Remove& that) = default;

    ActionHL7Remove(ActionHL7Remove&& that) = default;

    std::unique_ptr<Action> clone() const override
    {
        return std::make_unique<ActionHL7Remove>(*this);
    }

    OFCondition execute(Context& ctx) const override
    {
        auto msg = ctx.getHL7(m_doc_name, false);
        if (!msg)
        {
            return error(EAction_IllegalParameter,
                "There is no HL7 document named '" + (m_doc_name.length() ? m_doc_name : ctx.defHL7DocumentName())
                    + "' in the context");
        }

        somi::hl7::Path hl7_path;

        OFCondition cond = get_path(ctx, hl7_path);
        if (cond.bad())
            return cond;

        msg->remove(hl7_path);

        return EC_Normal;
    }
};

class ActionKeyValue : public Action
{
public:
    ActionKeyValue(size_t lineno, std::unique_ptr<Expression> key_path) : Action(lineno), m_key_path(std::move(key_path))
    {
    }

    ActionKeyValue(const ActionKeyValue& that) : Action(that), m_key_path(that.m_key_path->clone())
    {
    }

    ActionKeyValue(ActionKeyValue&& that) = default;

    OFCondition keypath(std::string& str, const Context& ctx) const
    {
        return m_key_path->asString(str, ctx);
    }

protected:
    std::unique_ptr<Expression> m_key_path;

private:
};

class ActionKeyValueCreate : public ActionKeyValue
{
public:
    ActionKeyValueCreate(
        size_t lineno, std::unique_ptr<Expression> key_path, unsigned int lifetime, std::unique_ptr<Expression> expression)
    : ActionKeyValue(lineno, std::move(key_path))
    , m_expression(std::move(expression))
    , m_lifetime(lifetime)
    {
    }

    ActionKeyValueCreate(const ActionKeyValueCreate& that)
    : ActionKeyValue(that)
    , m_expression(that.m_expression->clone())
    , m_lifetime(that.m_lifetime)
    {
    }

    ActionKeyValueCreate(ActionKeyValueCreate&& that) = default;

    std::unique_ptr<Action> clone() const override
    {
        return std::make_unique<ActionKeyValueCreate>(*this);
    }

    OFCondition execute(Context& ctx) const override
    {
        if (!ctx.keyValues())
        {
            return makeOFCondition(OFM_somicond, EAction_InternalError, OF_error, "Key Values engine is not defined");
        }

        std::string key;
        OFCondition cond = keypath(key, ctx);
        if (cond.bad())
            return cond;

        bool exists = false;
        cond = ctx.keyValues()->checkExists(key, exists);
        if (cond.bad())
            return cond;

        if (exists)
            return EC_Normal;

        std::string value;
        cond = m_expression->asString(value, ctx);
        if (cond.bad())
            return cond;

        return ctx.keyValues()->setValue(key, m_lifetime, value);
    }

private:
    std::unique_ptr<Expression> m_expression;
    unsigned int m_lifetime;
};

class ActionKeyValueSet : public ActionKeyValue
{
public:
    ActionKeyValueSet(
        size_t lineno, std::unique_ptr<Expression> key_path, unsigned int lifetime, std::unique_ptr<Expression> expression)
    : ActionKeyValue(lineno, std::move(key_path))
    , m_expression(std::move(expression))
    , m_lifetime(lifetime)
    {
    }

    ActionKeyValueSet(const ActionKeyValueSet& that)
    : ActionKeyValue(that)
    , m_expression(that.m_expression->clone())
    , m_lifetime(that.m_lifetime)
    {
    }

    ActionKeyValueSet(ActionKeyValueSet&& that) = default;

    std::unique_ptr<Action> clone() const override
    {
        return std::make_unique<ActionKeyValueSet>(*this);
    }

    OFCondition execute(Context& ctx) const override
    {
        if (!ctx.keyValues())
        {
            return makeOFCondition(OFM_somicond, EAction_InternalError, OF_error, "Key Values engine is not defined");
        }

        std::string key;
        OFCondition cond = keypath(key, ctx);
        if (cond.bad())
            return cond;

        std::string value;
        cond = m_expression->asString(value, ctx);
        if (cond.bad())
            return cond;

        return ctx.keyValues()->setValue(key, m_lifetime, value);
    }

private:
    std::unique_ptr<Expression> m_expression;
    unsigned int m_lifetime;
};

class ActionOrder : public Action
{
public:
    ActionOrder(size_t lineno, std::unique_ptr<Expression> storage_name, std::unique_ptr<Expression> order_uid)
    : Action(lineno)
    , m_storage_name(std::move(storage_name))
    , m_order_uid(std::move(order_uid))
    {
    }

    ActionOrder(const ActionOrder&) = default;

    ActionOrder(ActionOrder&&) = default;

protected:
    CachedStringExpression m_storage_name;
    CachedStringExpression m_order_uid;

private:
};

class ActionOrderCreate : public ActionOrder
{
public:
    ActionOrderCreate(
        size_t lineno, std::unique_ptr<Expression> storage_name, std::unique_ptr<Expression> order_uid, std::string doc_name)
    : ActionOrder(lineno, std::move(storage_name), std::move(order_uid))
    , m_doc_name(doc_name)
    {
    }

    ActionOrderCreate(ActionOrderCreate&&) = default;

    ActionOrderCreate(const ActionOrderCreate&) = default;

    std::unique_ptr<Action> clone() const override
    {
        return std::make_unique<ActionOrderCreate>(*this);
    }

    OFCondition execute(Context& ctx) const override
    {
        if (!ctx.action_ups_ncreate())
            return makeOFCondition(
                OFM_somitran, EAction_IllegalContext, OF_error, "Action context does not contain UPS N-CREATE action handler");

        std::string storage_name, order_uid;

        OFCondition cond = m_storage_name.asString(storage_name, ctx);
        if (cond.bad())
            return makeOFCondition(OFM_somitran,
                EAction_IllegalParameter,
                OF_error,
                (std::string("CREATE ORDER invalid <storage name> parameter: ") + cond.text()).c_str());

        cond = m_order_uid.asString(order_uid, ctx);
        if (cond.bad())
            return makeOFCondition(OFM_somitran,
                EAction_IllegalParameter,
                OF_error,
                (std::string("CREATE ORDER invalid <order uid> parameter: ") + cond.text()).c_str());

        const somi::data::object* mo = ctx.getDicom(m_doc_name, true);
        if (!mo || !mo->getDset())
            return makeOFCondition(OFM_somitran,
                EAction_IllegalParameter,
                OF_error,
                ("Incorrect or non-existent document '" + m_doc_name + "'").c_str());

        return ctx.action_ups_ncreate()(storage_name, order_uid, *(mo->getDset()));
    }

protected:
private:
    std::string m_doc_name;
};

class ActionOrderModify : public ActionOrder
{
public:
    ActionOrderModify(
        size_t lineno, std::unique_ptr<Expression> storage_name, std::unique_ptr<Expression> order_uid, std::string doc_name)
    : ActionOrder(lineno, std::move(storage_name), std::move(order_uid))
    , m_doc_name(doc_name)
    {
    }

    ActionOrderModify(ActionOrderModify&&) = default;

    ActionOrderModify(const ActionOrderModify&) = default;

    std::unique_ptr<Action> clone() const override
    {
        return std::make_unique<ActionOrderModify>(*this);
    }

    OFCondition execute(Context& ctx) const override
    {
        if (!ctx.action_ups_nset())
            return makeOFCondition(
                OFM_somitran, EAction_IllegalContext, OF_error, "Action context does not contain UPS N-SET action handler");

        std::string storage_name, order_uid;

        OFCondition cond = m_storage_name.asString(storage_name, ctx);
        if (cond.bad())
            return makeOFCondition(OFM_somitran,
                EAction_IllegalParameter,
                OF_error,
                (std::string("SET ORDER invalid <storage name> parameter: ") + cond.text()).c_str());

        cond = m_order_uid.asString(order_uid, ctx);
        if (cond.bad())
            return makeOFCondition(OFM_somitran,
                EAction_IllegalParameter,
                OF_error,
                (std::string("SET ORDER invalid <order uid> parameter: ") + cond.text()).c_str());

        const somi::data::object* mo = ctx.getDicom(m_doc_name, true);
        if (!mo || !mo->getDset())
            return makeOFCondition(OFM_somitran,
                EAction_IllegalParameter,
                OF_error,
                ("Incorrect or non-existent document '" + m_doc_name + "'").c_str());

        return ctx.action_ups_nset()(storage_name, order_uid, *(mo->getDset()));
    }

protected:
private:
    std::string m_doc_name;
};

class ActionOrderRemove : public ActionOrder
{
public:
    ActionOrderRemove(size_t lineno, std::unique_ptr<Expression> storage_name, std::unique_ptr<Expression> order_uid)
    : ActionOrder(lineno, std::move(storage_name), std::move(order_uid))
    {
    }

    ActionOrderRemove(ActionOrderRemove&&) = default;

    ActionOrderRemove(const ActionOrderRemove&) = default;

    std::unique_ptr<Action> clone() const override
    {
        return std::make_unique<ActionOrderRemove>(*this);
    }

    OFCondition execute(Context& ctx) const override
    {
        if (!ctx.action_ups_ndelete())
            return makeOFCondition(
                OFM_somitran, EAction_IllegalContext, OF_error, "Action context does not contain UPS N-DELETE action handler");

        std::string storage_name, order_uid;

        OFCondition cond = m_storage_name.asString(storage_name, ctx);
        if (cond.bad())
            return makeOFCondition(OFM_somitran,
                EAction_IllegalParameter,
                OF_error,
                (std::string("DELETE ORDER invalid <storage name> parameter: ") + cond.text()).c_str());

        cond = m_order_uid.asString(order_uid, ctx);
        if (cond.bad())
            return makeOFCondition(OFM_somitran,
                EAction_IllegalParameter,
                OF_error,
                (std::string("DELETE ORDER invalid <order uid> parameter: ") + cond.text()).c_str());

        return ctx.action_ups_ndelete()(storage_name, order_uid);
    }

protected:
private:
};

class ActionContextDoc : public Action
{
public:
    ActionContextDoc(size_t lineno, std::string doc_name) : Action(lineno), m_doc_name(doc_name)
    {
    }

    ActionContextDoc(const ActionContextDoc&) = default;

    ActionContextDoc(ActionContextDoc&&) = default;

protected:
    const std::string& get_docname() const
    {
        return m_doc_name;
    }

private:
    std::string m_doc_name;
};

class ActionContextDocCreate : public ActionContextDoc
{
public:
    ActionContextDocCreate(size_t lineno, std::string doc_name, std::unique_ptr<Expression> expr)
    : ActionContextDoc(lineno, doc_name)
    , m_expr(std::move(expr))
    {
    }

    ActionContextDocCreate(ActionContextDocCreate&&) = default;

    ActionContextDocCreate(const ActionContextDocCreate& that) : ActionContextDoc(that)
    {
        if (that.m_expr != nullptr)
        {
            m_expr = that.m_expr->clone();
        }
    }

    std::unique_ptr<Action> clone() const override
    {
        return std::make_unique<ActionContextDocCreate>(*this);
    }

    OFCondition execute(Context& ctx) const override
    {
        if (m_expr == nullptr)
            return condition(EC_IllegalParameter);

        // параметр указывает на документ контекста ?
        if (m_expr->typeOf() == ExpressionType::document)
        {
            // можем так сделать потому что проверили через typeOf
            // rtti для бедных
            const std::string& doc_name_src = reinterpret_cast<ExpressionContextDocument*>(m_expr.get())->get_docname();

            somi::data::AutomationContainer::DataType doc;
            OFCondition cond = ctx.data().clone(doc, doc_name_src, 0);
            if (cond.bad())
                return cond;

            if (ctx.data().size(get_docname()))
            {
// пока в случае существования целевого документа ничего не делаем и ошибку не производим
#if 0
            return makeOFCondition(OFM_somitran,
                EAction_ActionFailed,
                OF_error,
                (std::string("CREATE CONTEXT DOCUMENT, target doc '") + get_docname() + "' already exists: " + cond.text()).c_str());
//            return ctx.data().replace(std::move(doc), get_docname(), 0);
#else
                return EC_Normal;
#endif
            }
            return ctx.data().insert(std::move(doc), get_docname(), 0);
        }

        std::string value;

        OFCondition cond = m_expr->asString(value, ctx);
        if (cond.bad())
            return makeOFCondition(OFM_somitran,
                EAction_IllegalParameter,
                OF_error,
                (std::string("CREATE CONTEXT DOCUMENT invalid <value> parameter: ") + cond.text()).c_str());

        somi::data::AutomationContainer::DataType doc(value);
        if (ctx.data().size(get_docname()))
        {
// пока в случае существования целевого документа ничего не делаем и ошибку не производим
#if 0
            return makeOFCondition(OFM_somitran,
                EAction_ActionFailed,
                OF_error,
                (std::string("CREATE CONTEXT DOCUMENT, target doc '") + get_docname() + "' already exists: " + cond.text()).c_str());
#else
            return EC_Normal;
#endif
        }

        return ctx.data().insert(std::move(doc), get_docname(), 0);
    }

protected:
private:
    std::unique_ptr<Expression> m_expr;
};

class ActionContextDocSet : public ActionContextDoc
{
public:
    ActionContextDocSet(size_t lineno, std::string doc_name, std::unique_ptr<Expression> expr)
    : ActionContextDoc(lineno, doc_name)
    , m_expr(std::move(expr))
    {
    }

    ActionContextDocSet(ActionContextDocSet&&) = default;

    ActionContextDocSet(const ActionContextDocSet& that) : ActionContextDoc(that)
    {
        if (that.m_expr != nullptr)
        {
            m_expr = that.m_expr->clone();
        }
    }

    std::unique_ptr<Action> clone() const override
    {
        return std::make_unique<ActionContextDocSet>(*this);
    }

    OFCondition execute(Context& ctx) const override
    {
        if (m_expr == nullptr)
            return condition(EC_IllegalParameter);

        // параметр указывает на документ контекста ?
        if (m_expr->typeOf() == ExpressionType::document)
        {
            // можем так сделать потому что проверили через typeOf
            // rtti для бедных
            const std::string& doc_name_src = reinterpret_cast<ExpressionContextDocument*>(m_expr.get())->get_docname();

            somi::data::AutomationContainer::DataType doc;
            OFCondition cond = ctx.data().clone(doc, doc_name_src, 0);
            if (cond.bad())
                return cond;

            if (ctx.data().size(get_docname()))
            {
                //            return ctx.data().replace(std::move(doc), get_docname(), 0);
                return makeOFCondition(OFM_somitran,
                    EAction_ActionFailed,
                    OF_error,
                    (std::string("CREATE CONTEXT DOCUMENT, target doc '") + get_docname() + "' already exists: " + cond.text())
                        .c_str());
            }

            return ctx.data().insert(std::move(doc), get_docname(), 0);
        }

        // работаем как со строковым выражением
        std::string value;

        OFCondition cond = m_expr->asString(value, ctx);
        if (cond.bad())
            return makeOFCondition(OFM_somitran,
                EAction_IllegalParameter,
                OF_error,
                (std::string("CREATE CONTEXT DOCUMENT invalid <value> parameter: ") + cond.text()).c_str());

        somi::data::AutomationContainer::DataType doc(value);
        if (ctx.data().size(get_docname()))
        {
            return ctx.data().replace(std::move(doc), get_docname(), 0);
        }

        return ctx.data().insert(std::move(doc), get_docname(), 0);
    }

protected:
private:
    std::unique_ptr<Expression> m_expr;
};

class ActionContextDocRemove : public ActionContextDoc
{
public:
    ActionContextDocRemove(size_t lineno, std::string doc_name) : ActionContextDoc(lineno, doc_name)
    {
    }

    ActionContextDocRemove(ActionContextDocRemove&&) = default;

    ActionContextDocRemove(const ActionContextDocRemove&) = default;

    std::unique_ptr<Action> clone() const override
    {
        return std::make_unique<ActionContextDocRemove>(*this);
    }

    OFCondition execute(Context& ctx) const override
    {
        return ctx.data().remove(get_docname(), 0);
    }

protected:
private:
};

class ActionExecutor : public Executor, public actionParserBaseListener
{
public:
    ActionExecutor()
    {
    }

    ActionExecutor(ActionExecutor&& that) = default;

    ActionExecutor(const ActionExecutor& that) : expressions_()
    {
        std::transform(that.actions_.cbegin(),
            that.actions_.cend(),
            std::back_inserter(actions_),
            [](const auto& a)
            {
                return a->clone();
            });
    }

    bool empty() const override
    {
        return actions_.empty();
    }

    ~ActionExecutor() override
    {
    }

    std::unique_ptr<Executor> clone() const override
    {
        return std::make_unique<ActionExecutor>(*this);
    }

    OFCondition execute(Context& ctx) const override
    {
        OFCondition cond = EC_Normal;

        for (const auto& a : actions_)
        {
            OFCondition rc = a->execute(ctx);
            if (rc.bad() && cond.good())
                cond = rc;
        }
        return cond;
    }

protected:
    void exitExpressionString(actionParser::ExpressionStringContext* ctx) override
    {
        std::string val = somi::strutil::unescape(trim_quotes(ctx->STRING()->getText()));

        expressions_.emplace(new ExpressionString(ctx->getStart()->getLine(), val));
    }

    void exitExpressionDecimalNumber(actionParser::ExpressionDecimalNumberContext* ctx) override
    {
        std::string val = ctx->DEC_NUMBER()->getText();

        expressions_.emplace(
            new ExpressionInteger(ctx->getStart()->getLine(), static_cast<int64_t>(std::stoll(val, nullptr, 10))));
    }

    void exitExpressionHexNumber(actionParser::ExpressionHexNumberContext* ctx) override
    {
        std::string val = ctx->HEX_NUMBER()->getText();

        expressions_.emplace(
            new ExpressionInteger(ctx->getStart()->getLine(), static_cast<int64_t>(std::stoll(val, nullptr, 16))));
    }

    void exitExpressionOctalNumber(actionParser::ExpressionOctalNumberContext* ctx) override
    {
        std::string val = ctx->OCT_NUMBER()->getText();

        expressions_.emplace(
            new ExpressionInteger(ctx->getStart()->getLine(), static_cast<int64_t>(std::stoll(val, nullptr, 8))));
    }

    void exitExpressionConcatenation(actionParser::ExpressionConcatenationContext* ctx) override
    {
        // выражение на основе слияния двух других выражений, на стеке два исходных выражения
        auto e2(std::move(expressions_.top()));
        expressions_.pop();

        auto e1(std::move(expressions_.top()));
        expressions_.pop();

        expressions_.emplace(new ExpressionConcat(ctx->getStart()->getLine(), std::move(e1), std::move(e2)));
    }

    void exitExpressionDicomField(actionParser::ExpressionDicomFieldContext* ctx) override
    {
        // обращение к данным DICOM

        DcmEVR evr = EVR_UNKNOWN;
        std::unique_ptr<Expression> defvalue;

        for (const auto& opt : ctx->dicomfield()->dicomfieldoption())
        {
            if (opt->VR())
            {
                std::string vr = trim_quotes(opt->STRING()->getText());
                evr = DcmVR(vr.c_str()).getEVR();
                if (evr == EVR_UNKNOWN)
                    throw std::invalid_argument("Invalid DICOM VR [" + vr + "]");
            }
            else if (opt->OPDEF())
            {
                // мх можно указать несколько но нас интересует только одно
                defvalue = std::move(expressions_.top());
                expressions_.pop();
            }
        }

        auto path(std::move(expressions_.top()));
        expressions_.pop();

        std::string doc_name;
        if (ctx->dicomfield()->docname())
        {
            doc_name = trim_quotes(ctx->dicomfield()->docname()->getText());
        }

        expressions_.emplace(
            new ExpressionDicomField(ctx->getStart()->getLine(), doc_name, std::move(path), evr, std::move(defvalue)));
    }

    void exitExpressionHL7Field(actionParser::ExpressionHL7FieldContext* ctx) override
    {
        // обращение к данным HL7

        std::unique_ptr<Expression> defvalue;
        for (const auto& opt : ctx->hl7field()->hl7fieldoption())
        {
            if (opt->OPDEF())
            {
                // мх можно указать несколько но нас интересует только одно
                defvalue = std::move(expressions_.top());
                expressions_.pop();
            }
        }

        auto path(std::move(expressions_.top()));
        expressions_.pop();

        std::string doc_name;
        if (ctx->hl7field()->docname())
        {
            doc_name = trim_quotes(ctx->hl7field()->docname()->getText());
        }

        expressions_.emplace(
            new ExpressionHL7Field(ctx->getStart()->getLine(), doc_name, std::move(path), std::move(defvalue)));
    }


    void exitExpressionKeyValue(actionParser::ExpressionKeyValueContext* ctx) override
    {
        // обращение к механизму ключевых значений, на стеке у нас одно выражение для пути и, возможно, второе для значения
        // по умолчанию

        unsigned int lifetime = 0;

        if (ctx->kvsource()->kvlifetime())
            lifetime = static_cast<unsigned int>(std::stoul(ctx->kvsource()->kvlifetime()->getText()));

        // обращение к данным KEYVALUE, на стеке у нас одно или два выражения принадлежащих этому оператору
        if (ctx->kvsource()->kvdefvalue())
        {
            auto defvalue(std::move(expressions_.top()));
            expressions_.pop();

            auto path(std::move(expressions_.top()));
            expressions_.pop();

            expressions_.emplace(
                new ExpressionKeyValue(ctx->getStart()->getLine(), std::move(path), std::move(defvalue), lifetime));
        }
        else
        {
            auto path(std::move(expressions_.top()));
            expressions_.pop();

            expressions_.emplace(
                new ExpressionKeyValue(ctx->getStart()->getLine(), std::move(path), std::make_unique<Expression>(), lifetime));
        }
    }

    void exitExpressionAutoSequence(actionParser::ExpressionAutoSequenceContext* ctx) override
    {
        // обращение к механизму автоматических секвенций, на стеке - выражение с именем

        auto seqname(std::move(expressions_.top()));
        expressions_.pop();

        expressions_.emplace(new ExpressionAutoSequence(ctx->getStart()->getLine(), std::move(seqname)));
    }

    void exitExpressionScript(actionParser::ExpressionScriptContext* ctx) override
    {
        // выражение вычисляемое LUA скриптом

        std::string script;

        for (const auto& s : ctx->script()->SCRIPT_BODY())
        {
            script += s->getText();
        }
        somi::strutil::replaceAll(script, "\\{", "{");
        somi::strutil::replaceAll(script, "\\}", "}");

        expressions_.emplace(new ExpressionScript(ctx->getStart()->getLine(), script));
    }

    void exitExpressionContextDocument(actionParser::ExpressionContextDocumentContext* ctx) override
    {
        // выражение получаемое на основе документа или сам документ

        std::string doc_name = trim_quotes(ctx->contextdoc()->docname()->getText());

        expressions_.emplace(new ExpressionContextDocument(ctx->getStart()->getLine(), doc_name));
    }

    void exitExpressionRegularExpression(actionParser::ExpressionRegularExpressionContext* ctx) override
    {
        // выражение вычисляемое применением правила замены регулярного выражения к выражению на стеке

        auto left(std::move(expressions_.top()));
        expressions_.pop();

        std::string opcode = ctx->regexreplace()->regexpreplaceOpcode()->getText();
        std::string expression = ctx->regexreplace()->regexPattern()->getText().substr(1);
        std::string replacement = ctx->regexreplace()->regexReplacement()->getText().substr(1);
        std::string options = ctx->regexreplace()->regexpreplaceOptions()->getText().substr(1);

        if (options.find_first_of("u") != std::string::npos)
        {
            expressions_.emplace(new ExpressionRegexSearchReplaceUTF8(
                ctx->getStart()->getLine(), std::move(left), opcode, expression, replacement, options));
        }
        else
        {
            expressions_.emplace(new ExpressionRegexSearchReplace(
                ctx->getStart()->getLine(), std::move(left), opcode, expression, replacement, options));
        }
    }

    void exitExpressionFunction(actionParser::ExpressionFunctionContext* ctx) override
    {
        // выражение вычисляемое функцией на основе переданных параметров
        std::vector<std::unique_ptr<Expression>> params;

        if (ctx->func()->parameterList())
        {
            size_t num_params = ctx->func()->parameterList()->parameterDeclaration().size();

            while (num_params-- && expressions_.size())
            {
                params.insert(params.begin(), std::move(expressions_.top()));
                expressions_.pop();
            }
        }

        expressions_.emplace(new ExpressionFunction(
            ctx->getStart()->getLine(), ctx->func()->funcname()->getStart()->getType(), std::move(params)));
    }

    void exitScriptAction(actionParser::ScriptActionContext* ctx) override
    {
        std::string script;

        for (const auto& s : ctx->script()->SCRIPT_BODY())
        {
            script += s->getText();
        }
        somi::strutil::replaceAll(script, "\\{", "{");
        somi::strutil::replaceAll(script, "\\}", "}");
        actions_.emplace_back(new ActionScript(ctx->getStart()->getLine(), script));
    }

    void exitCreateObjectAction(actionParser::CreateObjectActionContext* ctx) override
    {
        if (ctx->object()->order())
        {
            auto order_uid = std::move(expressions_.top());
            expressions_.pop();

            auto storage_name = std::move(expressions_.top());
            expressions_.pop();

            std::string doc_name = trim_quotes(ctx->contextdoc()->docname()->getText());

            actions_.emplace_back(
                new ActionOrderCreate(ctx->getStart()->getLine(), std::move(storage_name), std::move(order_uid), doc_name));
        }
    }

    void exitModifyObjectAction(actionParser::ModifyObjectActionContext* ctx) override
    {
        if (ctx->object()->order())
        {
            auto order_uid = std::move(expressions_.top());
            expressions_.pop();

            auto storage_name = std::move(expressions_.top());
            expressions_.pop();

            std::string doc_name = trim_quotes(ctx->contextdoc()->docname()->getText());

            actions_.emplace_back(
                new ActionOrderModify(ctx->getStart()->getLine(), std::move(storage_name), std::move(order_uid), doc_name));
        }
    }

    void exitRemoveObjectAction(actionParser::RemoveObjectActionContext* ctx) override
    {
        if (ctx->object()->order())
        {
            auto order_uid = std::move(expressions_.top());
            expressions_.pop();

            auto storage_name = std::move(expressions_.top());
            expressions_.pop();

            actions_.emplace_back(
                new ActionOrderRemove(ctx->getStart()->getLine(), std::move(storage_name), std::move(order_uid)));
        }
    }

    void exitCreateContextDocAction(actionParser::CreateContextDocActionContext* ctx) override
    {
        std::string doc_name = trim_quotes(ctx->contextdoc()->docname()->getText());

        auto value = std::move(expressions_.top());
        expressions_.pop();

        actions_.emplace_back(new ActionContextDocCreate(ctx->getStart()->getLine(), doc_name, std::move(value)));
    }

    void exitSetContextDocAction(actionParser::SetContextDocActionContext* ctx) override
    {
        std::string doc_name = trim_quotes(ctx->contextdoc()->docname()->getText());

        auto value = std::move(expressions_.top());
        expressions_.pop();

        actions_.emplace_back(new ActionContextDocSet(ctx->getStart()->getLine(), doc_name, std::move(value)));
    }

    void exitRemoveContextDocAction(actionParser::RemoveContextDocActionContext* ctx) override
    {
        std::string doc_name = trim_quotes(ctx->contextdoc()->docname()->getText());

        actions_.emplace_back(new ActionContextDocRemove(ctx->getStart()->getLine(), doc_name));
    }

    void exitCreateAction(actionParser::CreateActionContext* ctx) override
    {
        // действие создания данных если они не существуют
        std::string doc;

        if (ctx->field()->dicomfield())
        {
            auto value = std::move(expressions_.top());
            expressions_.pop();

            DcmEVR evr = EVR_UNKNOWN;

            for (const auto& opt : ctx->field()->dicomfield()->dicomfieldoption())
            {
                if (opt->VR())
                {
                    std::string vr = trim_quotes(opt->STRING()->getText());
                    evr = DcmVR(vr.c_str()).getEVR();
                    if (evr == EVR_UNKNOWN)
                        throw std::invalid_argument("Invalid DICOM VR [" + vr + "]");
                }
                else if (opt->OPDEF())
                {
                    // в действии эта опция пока не нужна
                    expressions_.pop();
                }
            }

            auto addr = std::move(expressions_.top());
            expressions_.pop();

            if (ctx->field()->dicomfield()->docname())
            {
                doc = trim_quotes(ctx->field()->dicomfield()->docname()->getText());
            }

            actions_.emplace_back(
                new ActionDicomCreate(ctx->getStart()->getLine(), doc, std::move(addr), evr, std::move(value)));
        }
        else if (ctx->field()->hl7field())
        {
            auto value = std::move(expressions_.top());
            expressions_.pop();

            for (const auto& opt : ctx->field()->hl7field()->hl7fieldoption())
            {
                if (opt->OPDEF())
                {
                    // в действии эта опция пока не нужна
                    expressions_.pop();
                }
            }

            auto addr = std::move(expressions_.top());
            expressions_.pop();

            if (ctx->field()->hl7field()->docname())
            {
                doc = trim_quotes(ctx->field()->hl7field()->docname()->getText());
            }

            actions_.emplace_back(new ActionHL7Create(ctx->getStart()->getLine(), doc, std::move(addr), std::move(value)));
        }
        else if (ctx->field()->kvdest())
        {
            unsigned int lifetime = static_cast<unsigned int>(std::stoul(ctx->field()->kvdest()->kvlifetime()->getText()));

            auto value = std::move(expressions_.top());
            expressions_.pop();

            auto addr = std::move(expressions_.top());
            expressions_.pop();

            actions_.emplace_back(
                new ActionKeyValueCreate(ctx->getStart()->getLine(), std::move(addr), lifetime, std::move(value)));
        }
    }

    void exitSetAction(actionParser::SetActionContext* ctx) override
    {
        // действие установки данных
        std::string doc;

        if (ctx->field()->dicomfield())
        {
            auto value = std::move(expressions_.top());
            expressions_.pop();

            DcmEVR evr = EVR_UNKNOWN;

            for (const auto& opt : ctx->field()->dicomfield()->dicomfieldoption())
            {
                if (opt->VR())
                {
                    std::string vr = trim_quotes(opt->STRING()->getText());
                    evr = DcmVR(vr.c_str()).getEVR();
                    if (evr == EVR_UNKNOWN)
                        throw std::invalid_argument("Invalid DICOM VR [" + vr + "]");
                }
                else if (opt->OPDEF())
                {
                    // в действии эта опция пока не нужна
                    expressions_.pop();
                }
            }

            auto addr = std::move(expressions_.top());
            expressions_.pop();

            if (ctx->field()->dicomfield()->docname())
            {
                doc = trim_quotes(ctx->field()->dicomfield()->docname()->getText());
            }

            actions_.emplace_back(new ActionDicomSet(ctx->getStart()->getLine(), doc, std::move(addr), evr, std::move(value)));
        }
        else if (ctx->field()->hl7field())
        {
            auto value = std::move(expressions_.top());
            expressions_.pop();

            for (const auto& opt : ctx->field()->hl7field()->hl7fieldoption())
            {
                if (opt->OPDEF())
                {
                    // в действии эта опция пока не нужна
                    expressions_.pop();
                }
            }

            auto addr = std::move(expressions_.top());
            expressions_.pop();

            if (ctx->field()->hl7field()->docname())
            {
                doc = trim_quotes(ctx->field()->hl7field()->docname()->getText());
            }

            actions_.emplace_back(new ActionHL7Set(ctx->getStart()->getLine(), doc, std::move(addr), std::move(value)));
        }
        else if (ctx->field()->kvdest())
        {
            unsigned int lifetime = static_cast<unsigned int>(std::stoul(ctx->field()->kvdest()->kvlifetime()->getText()));

            auto value = std::move(expressions_.top());
            expressions_.pop();

            auto addr = std::move(expressions_.top());
            expressions_.pop();

            actions_.emplace_back(
                new ActionKeyValueSet(ctx->getStart()->getLine(), std::move(addr), lifetime, std::move(value)));
        }
    }

    void exitModifyAction(actionParser::ModifyActionContext* ctx) override
    {
        std::string doc;

        if (ctx->field()->dicomfield())
        {
            auto value = std::move(expressions_.top());
            expressions_.pop();

            DcmEVR evr = EVR_UNKNOWN;

            for (const auto& opt : ctx->field()->dicomfield()->dicomfieldoption())
            {
                if (opt->VR())
                {
                    std::string vr = trim_quotes(opt->STRING()->getText());
                    evr = DcmVR(vr.c_str()).getEVR();
                    if (evr == EVR_UNKNOWN)
                        throw std::invalid_argument("Invalid DICOM VR [" + vr + "]");
                }
                else if (opt->OPDEF())
                {
                    // в действии эта опция пока не нужна
                    expressions_.pop();
                }
            }

            auto addr = std::move(expressions_.top());
            expressions_.pop();

            if (ctx->field()->dicomfield()->docname())
            {
                doc = trim_quotes(ctx->field()->dicomfield()->docname()->getText());
            }

            actions_.emplace_back(
                new ActionDicomModify(ctx->getStart()->getLine(), doc, std::move(addr), evr, std::move(value)));
        }
        else if (ctx->field()->hl7field())
        {
            auto value = std::move(expressions_.top());
            expressions_.pop();

            for (const auto& opt : ctx->field()->hl7field()->hl7fieldoption())
            {
                if (opt->OPDEF())
                {
                    // в действии эта опция пока не нужна
                    expressions_.pop();
                }
            }

            auto addr = std::move(expressions_.top());
            expressions_.pop();

            if (ctx->field()->hl7field()->docname())
            {
                doc = trim_quotes(ctx->field()->hl7field()->docname()->getText());
            }

            actions_.emplace_back(new ActionHL7Modify(ctx->getStart()->getLine(), doc, std::move(addr), std::move(value)));
        }
    }

    void exitInsertAction(actionParser::InsertActionContext* ctx) override
    {
        std::string doc;

        if (ctx->field()->dicomfield())
        {
            auto value = std::move(expressions_.top());
            expressions_.pop();

            DcmEVR evr = EVR_UNKNOWN;

            for (const auto& opt : ctx->field()->dicomfield()->dicomfieldoption())
            {
                if (opt->VR())
                {
                    std::string vr = trim_quotes(opt->STRING()->getText());
                    evr = DcmVR(vr.c_str()).getEVR();
                    if (evr == EVR_UNKNOWN)
                        throw std::invalid_argument("Invalid DICOM VR [" + vr + "]");
                }
                else if (opt->OPDEF())
                {
                    // в действии эта опция пока не нужна
                    expressions_.pop();
                }
            }

            auto addr = std::move(expressions_.top());
            expressions_.pop();

            if (ctx->field()->dicomfield()->docname())
            {
                doc = trim_quotes(ctx->field()->dicomfield()->docname()->getText());
            }

            actions_.emplace_back(
                new ActionDicomInsert(ctx->getStart()->getLine(), doc, std::move(addr), evr, std::move(value)));
        }
        else if (ctx->field()->hl7field())
        {
            auto value = std::move(expressions_.top());
            expressions_.pop();

            for (const auto& opt : ctx->field()->hl7field()->hl7fieldoption())
            {
                if (opt->OPDEF())
                {
                    // в действии эта опция пока не нужна
                    expressions_.pop();
                }
            }

            auto addr = std::move(expressions_.top());
            expressions_.pop();

            if (ctx->field()->hl7field()->docname())
            {
                doc = trim_quotes(ctx->field()->hl7field()->docname()->getText());
            }

            actions_.emplace_back(new ActionHL7Insert(ctx->getStart()->getLine(), doc, std::move(addr), std::move(value)));
        }
    }

    void exitRemoveAction(actionParser::RemoveActionContext* ctx) override
    {
        std::string doc;

        if (ctx->field()->dicomfield())
        {
            if (ctx->field()->dicomfield()->docname())
            {
                doc = trim_quotes(ctx->field()->dicomfield()->docname()->getText());
            }

            DcmEVR evr = EVR_UNKNOWN;

            for (const auto& opt : ctx->field()->dicomfield()->dicomfieldoption())
            {
                if (opt->VR())
                {
                    std::string vr = trim_quotes(opt->STRING()->getText());
                    evr = DcmVR(vr.c_str()).getEVR();
                    if (evr == EVR_UNKNOWN)
                        throw std::invalid_argument("Invalid DICOM VR [" + vr + "]");
                }
                else if (opt->OPDEF())
                {
                    // в действии эта опция пока не нужна
                    expressions_.pop();
                }
            }

            auto addr = std::move(expressions_.top());
            expressions_.pop();

            actions_.emplace_back(new ActionDicomRemove(ctx->getStart()->getLine(), doc, std::move(addr), evr));
        }
        else if (ctx->field()->hl7field())
        {
            for (const auto& opt : ctx->field()->hl7field()->hl7fieldoption())
            {
                if (opt->OPDEF())
                {
                    // в действии эта опция пока не нужна
                    expressions_.pop();
                }
            }

            auto addr = std::move(expressions_.top());
            expressions_.pop();

            if (ctx->field()->hl7field()->docname())
            {
                doc = trim_quotes(ctx->field()->hl7field()->docname()->getText());
            }

            actions_.emplace_back(new ActionHL7Remove(ctx->getStart()->getLine(), doc, std::move(addr)));
        }
    }

    void exitDefDocAction(actionParser::DefDocActionContext* ctx) override
    {
        std::string docname;

        docname = trim_quotes(ctx->docname()->getText());

        if (ctx->doctype()->DICOM())
        {
            actions_.emplace_back(new ActionSetDefDicom(ctx->getStart()->getLine(), docname));
        }
        else
        {
            actions_.emplace_back(new ActionSetDefHL7(ctx->getStart()->getLine(), docname));
        }
    }

private:
    // temporary storage for parser
    std::stack<std::unique_ptr<Expression>> expressions_;

    // constant storage for actions
    std::list<std::unique_ptr<Action>> actions_;
};

class ExceptionErrorListener : public antlr4::BaseErrorListener
{
public:
    virtual void syntaxError([[maybe_unused]] antlr4::Recognizer* recognizer,
        [[maybe_unused]] antlr4::Token* offendingSymbol,
        size_t line,
        size_t charPositionInLine,
        const std::string& msg,
        std::exception_ptr e) override
    {
        e = nullptr;
        std::ostringstream oss;
        oss << "line: " << line << ":" << charPositionInLine << " " << msg;
        error_msg = oss.str();
        throw antlr4::ParseCancellationException(error_msg);
    }

private:
    std::string error_msg;
};

OFCondition Interpreter::execute(Context& ctx) const
{
    if (executor_ == nullptr)
        return EC_IllegalCall;

    return executor_->execute(ctx);
}

Interpreter::Interpreter() : expression_{}, executor_(std::make_unique<ActionExecutor>())
{
}

Interpreter::Interpreter(const std::string& expression)
: expression_(expression)
, executor_{ std::make_unique<ActionExecutor>() }
{
    std::stringstream istr(expression);

    antlr4::ANTLRInputStream input(istr);

    // lexer
    actionLexer lexer(&input);
    ExceptionErrorListener lex_err_listener;

    lexer.removeErrorListeners();
    lexer.addErrorListener(&lex_err_listener);

    // tokenizer
    antlr4::CommonTokenStream tokens(&lexer);

    // parser
    actionParser parser(&tokens);
    ExceptionErrorListener parser_err_listener;

    parser.removeErrorListeners();
    parser.addErrorListener(&parser_err_listener);

    antlr4::tree::ParseTree* tree = nullptr;

    // parse the input, can produce exception
    tree = parser.somiactions();

    antlr4::tree::IterativeParseTreeWalker walker;

    walker.walk(reinterpret_cast<ActionExecutor*>((executor_.get())), tree);
}

}
}