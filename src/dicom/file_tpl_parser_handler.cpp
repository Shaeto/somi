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

#include <somi/dicom/file_tpl_parser_handler.h>
#include <somi/data/keyvalues.h>
#include <somi/scripting/context.h>
#include <dcmtk/dcmdata/dcerror.h>
#include <stdio.h>
#include <somi/data/container.h>
#include <somi/dicom/error.h>
#include <somi/interface/scripting.h>
#include <somi/logfactory.h>
#include <somi/net/address.h>
#include <somi/scripting/interpreter.h>
#include <unordered_map>
#include <cctype>
#include <ctime>
#include <exception>
#include <memory>
#include <utility>

SomiFileTplParserHandler::SomiFileTplParserHandler(
    const SomiLogger& logger, somi::lua::IInterpreterCreator* scripting, const somi::net::Address& address)
: SomiLogger(logger)
, m_scripting(scripting)
, m_address(address)
{
}

SomiFileTplParserHandler::~SomiFileTplParserHandler()
{
}


OFCondition SomiFileTplParserHandler::parserScriptHandler(DcmDataset* dataset, const std::string& script, std::string& response)
{
    if (m_scripting == nullptr)
        return EC_IllegalCall;

    response.clear();

    std::unique_ptr<somi::lua::Interpreter> dscr = m_scripting->allocate(this);
    OFCondition cond = dscr->loadString(script, "fs-script");
    if (cond.bad())
    {
        _somiVLOG_ERR("SomiFileTplParserHandler::scriptHandler: lua loadString error: %s", cond.text());
        return cond;
    }

    somi::lua::Context state(nullptr);

    state.data().insert(std::make_unique<somi::data::object>(dataset), "dicom", 0);

    cond = dscr->execute(state);

    if (cond.bad())
    {
        _somiVLOG_ERR("SomiFileTplParserHandler::scriptHandler: lua execute error: %s", cond.text());
        return cond;
    }

    state.data().take(response, "stack", -1);

    return EC_Normal;
}

OFCondition SomiFileTplParserHandler::parserDicomaddrHandler(DcmDataset* dataset,
    const std::unordered_map<std::string, std::string>& attributes,
    const std::string& dicom_path,
    std::string& value)
{
    somi::data::object match(dataset);

    unsigned int lifetime = 0;
    std::string cacheKey;

    if (!attributes.empty() && dicom_path != "StudyInstanceUID")
    {
        // there are optional attributes in DICOM[dicom_path,{attr1:val1,attr2:val2,...}]
        auto itCacheLifetime = attributes.find("cache");
        if (itCacheLifetime != attributes.end())
        {
            auto res = getMemoryCacheKey(match, dicom_path, cacheKey);
            if (res.bad())
            {
                _somiVLOG_ERR("SomiFileTplParserHandler::parserDicomaddrHandler: getMemoryCacheKey failed: %s", res.text());
                return res;
            }
            res = parseCacheLifetime(itCacheLifetime->second, lifetime);
            if (res.bad())
            {
                _somiVLOG_ERR("SomiFileTplParserHandler::parserDicomaddrHandler: calcCacheLifetime failed: %s", res.text());
                return res;
            }
            if (lifetime > 0)
            {
                _somiVLOG_DEBUG("SomiFileTplParserHandler::parserDicomaddrHandler: cache enabled: %s, lifetime: %u",
                    cacheKey.c_str(),
                    lifetime);
                if (somi::data::getKeyValues()->getValue(cacheKey + "_" + dicom_path, value).good())
                {
                    _somiVLOG_DEBUG("SomiFileTplParserHandler::parserDicomaddrHandler: cache hit: %s->%s",
                        dicom_path.c_str(),
                        value.c_str());
                    return EC_Normal;
                }
                _somiVLOG_DEBUG("SomiFileTplParserHandler::parserDicomaddrHandler: cache miss: %s", dicom_path.c_str());
            }
        }
    }

    somi::data::object::get_result_type res;
    std::string* strRes;
    if (match.getElement(dicom_path, res, true) == somi::data::object::morNotFound
        || !(strRes = std::get_if<std::string>(&res)))
    {
        _somiVLOG_ERR("SomiFileTplParserHandler::parserDicomaddrHandler: tag [%s] not found", dicom_path.c_str());
        return EC_TagNotFound;
    }

    if (cacheKey.length())
    {
        // there is a cache
        somi::data::getKeyValues()->setValue(cacheKey + "_" + dicom_path, lifetime, *strRes);
        _somiVLOG_DEBUG(
            "SomiFileTplParserHandler::parserDicomaddrHandler: cache set: %s->%s", dicom_path.c_str(), strRes->c_str());
    }

    return EC_Normal;
}

OFCondition SomiFileTplParserHandler::parserFunctionHandler(DcmDataset* dataset,
    const std::unordered_map<std::string, std::string>& attributes,
    const std::string& func_name,
    std::string& value)
{
    std::string cacheKey;
    // 1 day default cache lifetime
    unsigned int lifetime = 24 * 3600;
    auto itCacheLifetime = attributes.find("cache");
    if (itCacheLifetime != attributes.end())
    {
        OFCondition res = parseCacheLifetime(itCacheLifetime->second, lifetime);
        if (res.bad())
        {
            _somiVLOG_ERR("SomiFileTplParserHandler::parserFunctionHandler: calcCacheLifetime failed: %s", res.text());
            return res;
        }
    }

    somi::data::object match(dataset);
    if (lifetime > 0)
    {
        auto res = getMemoryCacheKey(somi::data::object(dataset), func_name, cacheKey);
        if (res.bad())
        {
            _somiVLOG_ERR("SomiFileTplParserHandler::parserFunctionHandler: getMemoryCacheKey failed: %s", res.text());
            return res;
        }
        _somiVLOG_DEBUG(
            "SomiFileTplParserHandler::parserFunctionHandler: cache enabled: %s, lifetime: %u", cacheKey.c_str(), lifetime);
        if (somi::data::getKeyValues()->getValue(cacheKey + "_" + func_name, value).good())
        {
            _somiVLOG_DEBUG(
                "SomiFileTplParserHandler::parserFunctionHandler: cache hit: %s->%s", func_name.c_str(), value.c_str());
            return EC_Normal;
        }
        _somiVLOG_DEBUG("SomiFileTplParserHandler::parserFunctionHandler: cache miss: %s", func_name.c_str());
    }

    std::time_t t = std::time(0);
    struct tm now;

#ifdef _MSC_VER
    localtime_s(&now, &t);
#else
    localtime_r(&t, &now);
#endif

    char buf[32];

    if (func_name == "YEAR")
    {
        value = std::to_string(now.tm_year + 1900);
    }
    else if (func_name == "MONTH")
    {
        snprintf(buf, sizeof(buf), "%02d", now.tm_mon + 1);
        value = buf;
    }
    else if (func_name == "DAYOFMONTH")
    {
        snprintf(buf, sizeof(buf), "%02d", now.tm_mday);
        value = buf;
    }
    else if (func_name == "DAYOFWEEK")
    {
        value = std::to_string(now.tm_wday + 1);
    }
    else if (func_name == "WEEKOFMONTH")
    {
        auto week_of_month = now.tm_mday / 7 + 1;
        value = std::to_string(week_of_month);
    }
    else if (func_name == "DATE")
    {
        std::strftime(buf, sizeof(buf), "%Y%m%d", &now);  // YYYYMMDD, for example 20230904
        value = buf;
    }
    else
    {
        return EC_IllegalCall;
    }

    if (cacheKey.length())
    {
        // there is a cache
        somi::data::getKeyValues()->setValue(cacheKey + "_" + func_name, lifetime, value);
        _somiVLOG_DEBUG("SomiFileTplParserHandler::parserFunctionHandler: cache set: %s->%s", func_name.c_str(), value.c_str());
    }
    return EC_Normal;
}

OFCondition SomiFileTplParserHandler::parseCacheLifetime(const std::string& raw_cache_param, unsigned int& lifetime)
{
    if (raw_cache_param.empty())
    {
        _somiLOG_ERR("SomiFileTplParserHandler::calcCacheLifetime: cache parameter is empty");
        return EC_IllegalCall;
    }

    if (raw_cache_param[0] == '"' && raw_cache_param[raw_cache_param.size() - 1] == '"')
    {
        // string
        const auto cache_param = raw_cache_param.substr(1, raw_cache_param.size() - 2);
        if (cache_param.empty())
        {
            _somiLOG_ERR("SomiFileTplParserHandler::calcCacheLifetime: cache parameter is empty");
            return EC_IllegalCall;
        }
        char c = cache_param[cache_param.size() - 1];
        if (std::isdigit(c))
        {
            // no postfixes like 'y', 'd', 'h', 'm',...
            // parse as a number of seconds
            try
            {
                lifetime = static_cast<unsigned int>(std::stoul(cache_param));
                return EC_Normal;
            }
            catch (const std::exception& e)
            {
                _somiVLOG_ERR(
                    "SomiFileTplParserHandler::calcCacheLifetime: stoul(%s) failed: %s", cache_param.c_str(), e.what());
                return EC_IntParseError;
            }
        }

        unsigned int m = 1;
        switch (c)
        {
            case 'y':
                m = 365 * 24 * 3600;
                break;
            case 'w':
                m = 7 * 24 * 3600;
                break;
            case 'd':
                m = 24 * 3600;
                break;
            case 'h':
                m = 3600;
                break;
            case 'm':
                m = 60;
                break;
            case 's':
                m = 1;
                break;
            default:
                _somiVLOG_ERR("SomiFileTplParserHandler::calcCacheLifetime: wrong time postfix: %c", c);
                return EC_IllegalCall;
        }

        try
        {
            // remove last character
            lifetime = static_cast<unsigned int>(std::stoul(cache_param.substr(0, cache_param.size() - 1))) * m;
            return EC_Normal;
        }
        catch (const std::exception& e)
        {
            _somiVLOG_ERR("SomiFileTplParserHandler::calcCacheLifetime: %u * stoul(%s) failed: %s",
                m,
                cache_param.substr(0, cache_param.size() - 1).c_str(),
                e.what());
            return EC_IntParseError;
        }
    }
    else
    {
        // just a number of seconds
        try
        {
            lifetime = static_cast<unsigned int>(std::stoul(raw_cache_param));
            return EC_Normal;
        }
        catch (const std::exception& e)
        {
            _somiVLOG_ERR(
                "SomiFileTplParserHandler::calcCacheLifetime: stoul(%s) failed: %s", raw_cache_param.c_str(), e.what());
            return EC_IntParseError;
        }
    }
    _somiVLOG_ERR("SomiFileTplParserHandler::calcCacheLifetime: unknown cache parameter: %s", raw_cache_param.c_str());
    return EC_IllegalCall;
}

OFCondition SomiFileTplParserHandler::getMemoryCacheKey(
    const somi::data::object& match, const std::string& value_name, std::string& key)
{
    const std::string studyInstanceUID = match.getStudyInstanceUid();
    if (studyInstanceUID.empty())
    {
        _somiLOG_ERR("SomiFileTplParserHandler::getMemoryCacheKey: studyInstanceUID is empty or not found");
        return EC_InvalidTag;
    }
    key = studyInstanceUID + "|" + value_name + "|" + m_address.toString();
    return EC_Normal;
}
