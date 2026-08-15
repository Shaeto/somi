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

#include <somi/scripting/interpreter.h>
#include <dcmtk/dcmdata/dcdeftag.h>
#include <dcmtk/dcmdata/dcuid.h>
#include <somi/dataobj.h>
#include <somi/utils/fsutils.h>
#include <somi/utils/sysutils.h>
#include <dcmtk/dcmdata/dcdatset.h>
#include <dcmtk/dcmdata/dcfilefo.h>
#include <dcmtk/dcmdata/dcxfer.h>
#include <dcmtk/ofstd/ofcond.h>
#include <dcmtk/ofstd/offile.h>
#include <dcmtk/ofstd/ofstd.h>
#include <stddef.h>
#include <unistd.h>
#include <somi/scripting/module.h>
#include <somi/vendor.h>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

#include "lua_mod_conversion.h"
#include "lua_mod_dicom.h"
#include "lauxlib.h"
#include "lua.h"

static int renderImage(lua_State* L);              // Dataset to PDF
static int convertTSVideoContainer(lua_State* L);  // TS video container to MPEG4

namespace somi
{

namespace lua
{

ModuleConversion::ModuleConversion()
{
    m_class_methods = {
        { "toimage", renderImage },
        { "ts2mp4", convertTSVideoContainer },
    };
}

std::vector<std::string> ModuleConversion::names() const
{
    return { VENDOR_SPECIFIC_LUA_NAMESPACE ".Conversion" };
}

}
}

static int _renderPDFToImage(lua_State* L)
{
    const somi::lua::DicomContainer* mo = somi::lua::ModuleDicom::get_object(L, 1);
    if (!mo)
    {
        return luaL_error(L, "Invalid dicom object");
    }

    // step 1. Check document type
    std::string strRes;
    mo->cobject()->getElementAsString(strRes, DCM_MIMETypeOfEncapsulatedDocument);

    // current version supports PDF to Jpeg only
    if (strRes != "application/pdf")
    {
        lua_pushnil(L);
        lua_pushfstring(L, "Unsupported Document MIME Type [%s]", strRes.c_str());
        return 2;
    }

    // step 2. store object to temp file
    const somi::lua::Interpreter* interp = somi::lua::Module::interpreter(L);
    std::string work_path = "/var/" VENDOR_SPECIFIC_PATH "/work/";
    if (interp)
        work_path = interp->getWorkPath();

    std::string sourceFile = somi::fsutil::getTempFileName(work_path);
    std::string destinationFile = somi::fsutil::getTempFileName(work_path);

    OFCondition cond = mo->cobject()->writeDicomWithCurrentTransferSyntax(sourceFile);
    if (!cond.good())
    {
        lua_pushnil(L);
        lua_pushfstring(L, "Failed to store dicom object to %s (%s)", sourceFile.c_str(), cond.text());
        return 2;
    }

    // step 2. call renderer cli or script
    int nExecTout = 60;  // in seconds
    const char* program = "/usr/bin/somi_dcmpdf2img";
    char* argv[] = {
        const_cast<char*>(program), const_cast<char*>(sourceFile.c_str()), const_cast<char*>(destinationFile.c_str()), NULL
    };

    std::string conv_stdout, conv_stderr;
    int res_status = -1;
    // limit execution time to N seconds maximum
    if (!exec_stdio(
            nExecTout,
            program,
            argv,
            [](unsigned char*, size_t)
            {
                // nothing to say convertor
                return 0;
            },
            [&conv_stdout](unsigned char* buf, size_t num)
            {
                // collect converter stdout to string
                conv_stdout.append(reinterpret_cast<const char*>(buf), num);
                return num;
            },
            [&conv_stderr](unsigned char* buf, size_t num)
            {
                // collect converter stderr to string
                conv_stderr.append(reinterpret_cast<const char*>(buf), num);
                return num;
            },
            res_status))
    {
        lua_pushnil(L);
        lua_pushfstring(L,
            "Conversion failed:  %s %s %s:\n%s\n%s",
            program,
            sourceFile.c_str(),
            destinationFile.c_str(),
            conv_stdout.c_str(),
            conv_stderr.c_str());
        return 2;
    }

    // step 3. load new object
    std::unique_ptr<somi::data::object> moOut;

    if (OFStandard::fileExists(destinationFile))
    {
        moOut = std::make_unique<somi::data::object>(new DcmFileFormat(), mo->cobject()->getStorageName().c_str(), true);

        cond = moOut->readDicom(destinationFile, true);
        if (cond.bad())
        {
            lua_pushnil(L);
            lua_pushfstring(L, "Failed to load dicom object %s : %s", destinationFile.c_str(), cond.text());
            ::unlink(sourceFile.c_str());
            ::unlink(destinationFile.c_str());
            return 2;
        }
    }
    else
    {
        lua_pushnil(L);
        lua_pushfstring(L, "Input file [%s] does not exist", destinationFile.c_str());
        ::unlink(sourceFile.c_str());
        ::unlink(destinationFile.c_str());
        return 2;
    }

    // step4. cleanup
    ::unlink(sourceFile.c_str());
    ::unlink(destinationFile.c_str());

    // step5. return result
    // pushDicom

    if (moOut == nullptr)
    {
        lua_pushnil(L);
    }
    else
    {
        somi::lua::ModuleDicom::put_object(L, new somi::lua::DicomContainer(moOut.release(), true));
    }

    return 1;
}

static int renderImage(lua_State* L)
{
    const somi::lua::DicomContainer* mo = somi::lua::ModuleDicom::get_object(L, 1);
    if (!mo)
    {
        return luaL_error(L, "Invalid dicom object");
    }

    std::string strRes;
    mo->cobject()->getElementAsString(strRes, DCM_SOPClassUID);

    if (strRes == UID_EncapsulatedPDFStorage)
    {
        return _renderPDFToImage(L);
    }
    else
    {
        lua_pushnil(L);
        lua_pushfstring(L, "Unsupported SOP Class [%s]", strRes.c_str());
        return 2;
    }

    return 0;
}


static int _convertTs2Mpeg4(lua_State* L)
{
    const somi::lua::DicomContainer* mo = somi::lua::ModuleDicom::get_object(L, 1);
    if (!mo)
    {
        return luaL_error(L, "Invalid dicom object");
    }

    // step 1. Store object to temp file
    const somi::lua::Interpreter* interp = somi::lua::Module::interpreter(L);
    std::string workPath = "/var/" VENDOR_SPECIFIC_PATH "/work/";
    if (interp)
        workPath = interp->getWorkPath();

    std::string srcFile = somi::fsutil::getTempFileName(workPath);
    std::string destFile = somi::fsutil::getTempFileName(workPath);

    OFCondition cond = mo->cobject()->writeDicomWithCurrentTransferSyntax(srcFile);
    if (!cond.good())
    {
        lua_pushnil(L);
        lua_pushfstring(L, "Failed to store dicom object to %s (%s)", srcFile.c_str(), cond.text());
        return 2;
    }

    // step 2. Call conversion script
    int nExecTout = 60;  // in seconds
    const char* program = "/usr/bin/somi_ts2mpeg4";
    char* argv[]
        = { const_cast<char*>(program), const_cast<char*>(srcFile.c_str()), const_cast<char*>(destFile.c_str()), NULL };

    std::string conv_stdout, conv_stderr;
    int res_status = -1;
    // limit execution time to N seconds maximum
    if (!exec_stdio(
            nExecTout,
            program,
            argv,
            [](unsigned char*, size_t)
            {
                // nothing to say convertor
                return 0;
            },
            [&conv_stdout](unsigned char* buf, size_t num)
            {
                // collect converter stdout to string
                conv_stdout.append(reinterpret_cast<const char*>(buf), num);
                return num;
            },
            [&conv_stderr](unsigned char* buf, size_t num)
            {
                // collect converter stderr to string
                conv_stderr.append(reinterpret_cast<const char*>(buf), num);
                return num;
            },
            res_status))
    {
        lua_pushnil(L);
        lua_pushfstring(L,
            "Conversion failed:  %s %s %s:\n%s\n%s",
            program,
            srcFile.c_str(),
            destFile.c_str(),
            conv_stdout.c_str(),
            conv_stderr.c_str());
        return 2;
    }

    // step 3. Upload new object
    std::unique_ptr<somi::data::object> moOut;

    if (OFStandard::fileExists(destFile))
    {
        moOut = std::make_unique<somi::data::object>(new DcmFileFormat(), mo->cobject()->getStorageName().c_str(), true);

        cond = moOut->readDicom(destFile, true);
        if (cond.bad())
        {
            lua_pushnil(L);
            lua_pushfstring(L, "Failed to load dicom object %s : %s", destFile.c_str(), cond.text());
            ::unlink(srcFile.c_str());
            ::unlink(destFile.c_str());
            return 2;
        }
    }
    else
    {
        lua_pushnil(L);
        lua_pushfstring(L, "Output file [%s] does not exist", destFile.c_str());
        ::unlink(srcFile.c_str());
        ::unlink(destFile.c_str());
        return 2;
    }

    // step 4. Clean up
    ::unlink(srcFile.c_str());
    ::unlink(destFile.c_str());

    // step 5. Return result
    if (moOut == nullptr)
    {
        lua_pushnil(L);
        lua_pushfstring(L, "Conversion failed");
        return 2;
    }

    somi::lua::ModuleDicom::put_object(L, new somi::lua::DicomContainer(moOut.release(), true));
    lua_pushfstring(L, "Conversion is successfully done!");

    return 2;
}


static int convertTSVideoContainer(lua_State* L)
{
    somi::lua::DicomContainer* mo = somi::lua::ModuleDicom::get_object(L, 1);
    if (!mo)
    {
        return luaL_error(L, "Invalid dicom object");
    }

    DcmDataset* dset = mo->cobject()->getDset();
    if (dset == NULL)
    {
        lua_pushnil(L);
        lua_pushstring(L, "null Dicom Dataset");
        return 2;
    }

    E_TransferSyntax xfer = dset->getCurrentXfer();

    if (xfer == EXS_MPEG4HighProfileLevel4_1 || xfer == EXS_MPEG4BDcompatibleHighProfileLevel4_1
        || xfer == EXS_MPEG4HighProfileLevel4_2_For2DVideo || xfer == EXS_MPEG4HighProfileLevel4_2_For3DVideo
        || xfer == EXS_MPEG4StereoHighProfileLevel4_2)
    {
        return _convertTs2Mpeg4(L);
    }
    else
    {
        lua_pushnil(L);
        lua_pushfstring(L, "Unsupported Transfer Syntax UID - %s", DcmXfer(xfer).getXferName());
        return 2;
    }
}
