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

#include <somi/scripting/interpreter.h>
#include <somi/utils/fsutils.h>
#include <somi/dataobj.h>
#include <json/reader.h>
#include <dcmtk/ofstd/ofcond.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <somi/scripting/module.h>
#include <somi/vendor.h>
#include <exception>
#include <fstream>
#include <stdexcept>
#include <vector>

#include "lua_mod_ocr.h"
#include "lua_mod_dicom.h"
#include "json/value.h"
#include "lauxlib.h"
#include "lua.h"

static int callOCR(lua_State* L);
static int Dicom_OCR(lua_State* L);

namespace somi
{

namespace lua
{

ModuleOCR::ModuleOCR()
{
    m_glob_methods = { { "ocr", callOCR } };

    m_class_methods = { { "recognise", Dicom_OCR } };
}

std::vector<std::string> ModuleOCR::names() const
{
    return { VENDOR_SPECIFIC_LUA_NAMESPACE ".OCR" };
}

}
}

static int callOCR(lua_State* L)
{
    const char* sourceFile = luaL_checkstring(L, 1);

    // deploy dcmp here
    std::string command = "/usr/bin/ocr/dcmp -i=\"";
    command += sourceFile;
    command += "\"";

    if (system(command.c_str()))
    {
        luaL_error(L, "calling OCR failed: %s", command.c_str());
        return 0;
    }

    std::string res = sourceFile;
    res += ".json";
    lua_pushlstring(L, res.c_str(), res.length());
    return 1;
}

static std::string jGetString(Json::Value& jVal, const char* name)
{
    if (jVal.isMember(name) && jVal[name].isConvertibleTo(Json::ValueType::stringValue))
    {
        return jVal[name].asString();
    }
    else
    {
        return std::string("");
    }
}

// Dicom_OCR helper
static void addResultToTable(Json::Value& jVal, const char* name, lua_State* L, int& columnID)
{
    std::string sVal = jGetString(jVal, name);
    lua_pushnumber(L, ++columnID);
    lua_pushlstring(L, sVal.c_str(), sVal.length());
    lua_settable(L, -3);
}

static int Dicom_OCR(lua_State* L)
{
    // step 1. get params and store object to temp file
    somi::lua::DicomContainer* mo = somi::lua::ModuleDicom::get_object(L, 1);
    if (!mo)
    {
        return luaL_error(L, "Invalid dicom object");
    }

    std::string sText;
    int nargs = lua_gettop(L);

    somi::lua::Interpreter* interp = somi::lua::Module::interpreter(L);
    std::string work_path = "/var/" VENDOR_SPECIFIC_PATH "/work/";
    if (interp)
        work_path = interp->getWorkPath();

    std::string sourceFile = somi::fsutil::getTempFileName(work_path);
    if (somi::fsutil::pathExists(sourceFile))
    {
        ::unlink(sourceFile.c_str());
    }

    std::string paramsFile = somi::fsutil::getTempFileName(work_path);
    if (somi::fsutil::pathExists(paramsFile))
    {
        ::unlink(paramsFile.c_str());
    }

    // write all parameters to '|' separated string containing text or tags
    // e.g.: 	0010,0010|0010,0020|HRUSKA|KATRINA

    for (int i = 2; i <= nargs; ++i)
    {
        sText += lua_tostring(L, i);
        sText += "|";
    }

    OFCondition cond = mo->cobject()->writeDicomWithCurrentTransferSyntax(sourceFile);
    if (!cond.good())
    {
        std::string sReport = "Failed to store dicom object to ";
        sReport += sourceFile;
        sReport += " : ";
        sReport += cond.text();

        lua_pushnil(L);
        lua_pushlstring(L, sReport.c_str(), sReport.length());
        return 2;
    }

    // step 2. call OCR cli
    std::string cmd = "/usr/bin/ocr/dcmp -i=\"";
    cmd += sourceFile;
    cmd += "\"";
    if (!sText.empty())
    {
        FILE* pFl = fopen(paramsFile.c_str(), "wb");
        if (pFl != nullptr)
        {
            // TODO: add fwrite result. If fwrite(...) != sText.size() then error
            fwrite(sText.c_str(), 1, sText.size(), pFl);
            fclose(pFl);

            cmd += " -t=\"";
            cmd += paramsFile;
            cmd += "\"";
        }
    }

    if (system(cmd.c_str()))
    {
        std::string sReport = "calling OCR failed : ";
        sReport += cmd;

        ::unlink(sourceFile.c_str());
        ::unlink(paramsFile.c_str());

        lua_pushnil(L);
        lua_pushlstring(L, sReport.c_str(), sReport.length());
        return 2;
    }
    // step 3. parse json

    std::string resultFile = sourceFile;
    resultFile += ".json";
    std::string errs;
    std::ifstream file_id;
    Json::Value jData;
    bool bOK = false;

    try
    {
        file_id.open(resultFile, std::ifstream::binary);
        if (file_id.is_open())
        {
            Json::CharReaderBuilder rbuilder;
            bOK = Json::parseFromStream(rbuilder, file_id, &jData, &errs);
            file_id.close();
        }
        else
        {
            errs = "Invalid or missing file: ";
            errs += resultFile;
        }
    }
    catch (std::exception& e)
    {
        errs = e.what();
    }

    if (!bOK)
    {
        lua_pushnil(L);
        lua_pushlstring(L, errs.c_str(), errs.length());

        ::unlink(sourceFile.c_str());
        ::unlink(paramsFile.c_str());

        return 2;
    }

    if (!jData.isMember("regions"))
    {
        std::string sReport = "Invalid file content: ";
        sReport += resultFile;
        lua_pushnil(L);
        lua_pushlstring(L, sReport.c_str(), sReport.length());

        ::unlink(sourceFile.c_str());
        ::unlink(paramsFile.c_str());

        return 2;
    }


    // step 4. parse response
    /* the response looks like this

    "regions" :
    [
        {
            "confidence" : 89.468849182128906, // 0-100%
            "frame" : 0, // frame idx for multi-frame image or overlay number
            "height" : 13,
            "idx" : 0,
            "processed" : "1",
            "text" : "nsh",
            "type" : "image", // image or overlay
            "width" : 35,
            "x" : 11,
            "y" : 19
        },
        {
            "confidence" : 88.614707946777344,
            "frame" : 0,
            "height" : 13,
            "idx" : 1,
            "processed" : "1",
            "text" : "tee",
            "type" : "image",
            "width" : 33,
            "x" : 49,
            "y" : 19
        },
        ................

    */


    try
    {
        Json::Value& jRegions = jData["regions"];

        lua_newtable(L);
        if (jRegions.isArray())
        {
            int recnum = 0;
            size_t numregs = jRegions.size();
            for (Json::ArrayIndex i = 0; i < static_cast<Json::ArrayIndex>(numregs); i++)
            {
                lua_pushnumber(L, ++recnum);
                lua_newtable(L);  // new table for every row
                {
                    int fieldnum = 0;
                    addResultToTable(jRegions[i], "x", L, fieldnum);
                    addResultToTable(jRegions[i], "y", L, fieldnum);
                    addResultToTable(jRegions[i], "width", L, fieldnum);
                    addResultToTable(jRegions[i], "height", L, fieldnum);
                    addResultToTable(jRegions[i], "frame", L, fieldnum);
                    addResultToTable(jRegions[i], "text", L, fieldnum);
                    addResultToTable(jRegions[i], "confidence", L, fieldnum);
                    addResultToTable(jRegions[i], "type", L, fieldnum);
                }
                lua_settable(L, -3);
            }
        }
    }
    catch (std::runtime_error& e)
    {
        std::string sReport = e.what();
        lua_pushnil(L);
        lua_pushlstring(L, sReport.c_str(), sReport.length());
        return 2;
    }

    // step5. cleanup
    ::unlink(resultFile.c_str());
    ::unlink(sourceFile.c_str());
    ::unlink(paramsFile.c_str());

    return 1;
}
