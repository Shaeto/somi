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
#include <somi/dataobj.h>
#include <somi/frames/frames.h>
#include <dcmtk/dcmdata/dcdeftag.h>
#include <dcmtk/dcmdata/dcspchrs.h>
#include <dcmtk/dcmdata/dcpixel.h>
#include <dcmtk/dcmimgle/dcmimage.h>
#include <dcmtk/dcmimgle/didocu.h>
#include <dcmtk/dcmdata/dcuid.h> /* for dcmGenerateUniqueIdentifier() */
#include <dcmtk/config/osconfig.h>
#include <dcmtk/dcmdata/dcdatset.h>
#include <dcmtk/dcmdata/dcelem.h>
#include <dcmtk/dcmdata/dcfilefo.h>
#include <dcmtk/dcmdata/dcitem.h>
#include <dcmtk/dcmdata/dctypes.h>
#include <dcmtk/dcmdata/dcvr.h>
#include <dcmtk/dcmdata/dcxfer.h>
#include <dcmtk/dcmimgle/diutils.h>
#include <dcmtk/dcmimage/diybrimg.h>
#include <dcmtk/ofstd/ofcast.h>
#include <dcmtk/ofstd/ofcond.h>
#include <dcmtk/ofstd/offile.h>
#include <dcmtk/ofstd/ofstd.h>
#include <dcmtk/ofstd/oftypes.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <somi/dicom/path.h>
#include <somi/logfactory.h>
#include <somi/net/session.h>
#include <somi/scripting/module.h>
#include <somi/vendor.h>
#include <algorithm>
#include <memory>
#include <vector>

#include "lua_mod_dicom.h"
#include "lua_utils.h"
#include "lauxlib.h"

static int newuid(lua_State* L);
static int Dicom_new(lua_State* L);
static int Dicom_store(lua_State* L);
static int Dicom_load(lua_State* L);
static int Dicom_load_new(lua_State* L);
static int Dicom_reject(lua_State* L);
static int Dicom_getn(lua_State* L);
static int Dicom_get(lua_State* L);
static int Dicom_getPixelFrameData(lua_State* L);
static int Dicom_getPixelFrameBitsPerSample(lua_State* L);
static int Dicom_geti(lua_State* L);
static int Dicom_put(lua_State* L);
static int Dicom_remove(lua_State* L);
static int Dicom_check_exists(lua_State* L);
static int Dicom_get_num(lua_State* L);
static int Dicom_get_storage_name(lua_State* L);
static int Dicom_get_src_ae(lua_State* L);
static int Dicom_get_src_host(lua_State* L);
static int Dicom_get_local_addr(lua_State* L);
static int Dicom_get_local_ae(lua_State* L);
static int Dicom_get_local_port(lua_State* L);
static int Dicom_dest_host(lua_State* L);
static int Dicom_dest_ae(lua_State* L);
static int Dicom_dest_port(lua_State* L);
static int Dicom_gc(lua_State* L);
static int Dicom_tostring(lua_State* L);
static int Dicom_toRGB(lua_State* L);
static int Dicom_toYBR(lua_State* L);
static int Dicom_toRGB8bit(lua_State* L);
static int Dicom_toYBR8bit(lua_State* L);
static int Dicom_resize(lua_State* L);
static int Dicom_chooseRepresentation(lua_State* L);
static int Dicom_getRepresentation(lua_State* L);
static int Dicom_compress(lua_State* L);
template<typename T>
static void fillRectMono(T* data, Uint16 cols, int x, int y, int w, int h, Uint32 pixsize, T color);
template<typename T>
static void fillRect(
    T* data, Uint16 cols, int x, int y, int w, int h, Uint32 delta, Uint32 pixsize, T color1, T color2, T color3);
template<typename T>
static void calcRectAvgColorMono(T* data, Uint16 cols, int x, int y, int w, int h, Uint32 pixsize, T& color);
template<typename T>
static void calcRectAvgColor(
    T* data, Uint16 cols, int x, int y, int w, int h, Uint32 delta, Uint32 pixsize, T& color1, T& color2, T& color3);
static int Dicom_maskRects(lua_State* L);
static int Dicom_fillRectAvgColor(lua_State* L);
static int Dicom_pixelateRect(lua_State* L);
static int Dicom_decompress(lua_State* L);
static int Dicom_convertCharacterSet(lua_State* L);

#ifdef HAVE_PROTOTYPE_STRCASECMP
#define STRCOMPARE_NOCASE strcasecmp
#elif defined(HAVE_PROTOTYPE__STRICMP)
#define STRCOMPARE_NOCASE _stricmp
#else
#define STRCOMPARE_NOCASE strcmp
#endif

namespace somi
{

namespace lua
{

const char* ModuleDicom::CLASS_TYPE = VENDOR_SPECIFIC_LUA_NAMESPACE ".Dicom";

ModuleDicom::ModuleDicom()
{
    m_meta_methods = { { "__gc", Dicom_gc },
        { "__tostring", Dicom_tostring },
        //    {"__index",       Dicom_get},
        { "__newindex", Dicom_put },
        { "get", Dicom_get },
        { "getn", Dicom_getn },
        { "geti", Dicom_geti },
        { "put", Dicom_put },
        { "remove", Dicom_remove },
        { "checkExists", Dicom_check_exists },
        { "exists", Dicom_check_exists },
        { "num", Dicom_get_num },
        { "storageName", Dicom_get_storage_name },
        { "srcAE", Dicom_get_src_ae },
        { "srcHost", Dicom_get_src_host },
        { "localAddr", Dicom_get_local_addr },
        { "localAE", Dicom_get_local_ae },
        { "localPort", Dicom_get_local_port },
        { "destAE", Dicom_dest_ae },
        { "destHost", Dicom_dest_host },
        { "destPort", Dicom_dest_port },
        { "load", Dicom_load },
        { "store", Dicom_store },
        { "toRGB", Dicom_toRGB },
        { "toYBR", Dicom_toYBR },
        { "toRGB8bit", Dicom_toRGB8bit },
        { "toYBR8bit", Dicom_toYBR8bit },
        { "compress", Dicom_compress },
        { "decompress", Dicom_decompress },
        { "fillRectAvgColor", Dicom_fillRectAvgColor },
        { "pixelateRect", Dicom_pixelateRect },
        { "maskRects", Dicom_maskRects },
        { "getPixelFrameData", Dicom_getPixelFrameData },
        { "getPixelFrameBitsPerSample", Dicom_getPixelFrameBitsPerSample },
        { "reject", Dicom_reject },
        { "resize", Dicom_resize },
        { "chooseRepresentation", Dicom_chooseRepresentation },
        { "getRepresentation", Dicom_getRepresentation },
        { "convertCharacterSet", Dicom_convertCharacterSet } };

    m_class_methods = { { "new", Dicom_new }, { "load", Dicom_load_new } };

    m_glob_methods = { { "newuid", newuid } };
}

std::vector<std::string> ModuleDicom::names() const
{
    return { "Dicom", VENDOR_SPECIFIC_LUA_NAMESPACE ".Dicom" };
}

bool ModuleDicom::is_dicom_object(lua_State* state, int index)
{
    if (lua_type(state, index) != LUA_TUSERDATA)
        return false;

    somi::lua::DicomContainer** pi
        = reinterpret_cast<somi::lua::DicomContainer**>(luaL_testudata(state, index, somi::lua::ModuleDicom::CLASS_TYPE));

    return pi != nullptr && *pi != nullptr && (*pi)->cobject() != nullptr;
}

somi::lua::DicomContainer* ModuleDicom::get_object(lua_State* state, int index)
{
    if (lua_type(state, index) != LUA_TUSERDATA)
        return nullptr;

    somi::lua::DicomContainer** pi
        = reinterpret_cast<somi::lua::DicomContainer**>(luaL_testudata(state, index, somi::lua::ModuleDicom::CLASS_TYPE));

    if (pi == nullptr || *pi == nullptr || (*pi)->cobject() == nullptr)
        return nullptr;

    return *pi;
}

void ModuleDicom::put_object(lua_State* state, somi::lua::DicomContainer* p)
{
    somi::lua::DicomContainer** pi
        = reinterpret_cast<somi::lua::DicomContainer**>(lua_newuserdata(state, sizeof(somi::lua::DicomContainer*)));
    *pi = p;
    luaL_getmetatable(state, somi::lua::ModuleDicom::CLASS_TYPE);
    lua_setmetatable(state, -2);
}

}
}

static somi::lua::DicomContainer* checkDicom(lua_State* L, int index)
{
    somi::lua::DicomContainer** pi;
    luaL_checktype(L, index, LUA_TUSERDATA);
    pi = reinterpret_cast<somi::lua::DicomContainer**>(luaL_checkudata(L, index, somi::lua::ModuleDicom::CLASS_TYPE));
    if (pi == nullptr || *pi == nullptr || (*pi)->cobject() == nullptr)
    {
        luaL_error(
            L, "bad argument (USERDATA(%s) expected, got %s)", somi::lua::ModuleDicom::CLASS_TYPE, luaL_typename(L, index));
        return nullptr;
    }
    return *pi;
}

static void pushDicom(lua_State* L, somi::lua::DicomContainer* p)
{
    somi::lua::DicomContainer** pi
        = reinterpret_cast<somi::lua::DicomContainer**>(lua_newuserdata(L, sizeof(somi::lua::DicomContainer*)));
    *pi = p;
    luaL_getmetatable(L, somi::lua::ModuleDicom::CLASS_TYPE);
    lua_setmetatable(L, -2);
}

static int newuid(lua_State* L)
{
    char uid[128];

    lua_pushstring(L, dcmGenerateUniqueIdentifier(uid));

    return 1;
}

static int Dicom_new(lua_State* L)
{
    int argc = lua_gettop(L);

    switch (argc)
    {
        case 0:
            pushDicom(L, new somi::lua::DicomContainer(new somi::data::object(new DcmFileFormat(), nullptr, true), true));
            break;
        case 1:
        {
            const somi::lua::DicomContainer* mo = checkDicom(L, 1);
            if (mo)
            {
                pushDicom(L, new somi::lua::DicomContainer(new somi::data::object(*(mo->cobject())), true));
            }
        }
        break;
        default:
            return luaL_error(L, "wrong number of arguments %d", argc);
    }

    return 1;
}

static int Dicom_store(lua_State* L)
{
    const somi::lua::DicomContainer* mo = checkDicom(L, 1);
    std::string path = luaL_checkstdstring(L, 2);

    if (path.length())
    {
        OFCondition cond = mo->cobject()->writeDicomWithCurrentTransferSyntax(path);
        if (!cond.good())
        {
            return luaL_error(L, "Failed to store dicom to %s (%s)", path.c_str(), cond.text());
        }
    }
    else
    {
        return luaL_error(L, "Invalid output file name");
    }

    return 0;
}

static int Dicom_load(lua_State* L)
{
    const somi::lua::DicomContainer* mo = checkDicom(L, 1);
    if (mo->object() == nullptr)
        return luaL_error(L, "read only dicom object");

    std::string path = luaL_checkstdstring(L, 2);

    if (path.length() && OFStandard::fileExists(path))
    {
        OFCondition cond = mo->object()->readDicom(path);
        if (cond.bad())
        {
            return luaL_error(L, "Failed to load dicom from %s (%s)", path.c_str(), cond.text());
        }
    }
    else
    {
        return luaL_error(L, "Invalid input file name '%s'", path.c_str());
    }

    return 0;
}

static int Dicom_load_new(lua_State* L)
{
    std::string path = luaL_checkstdstring(L, 1);

    if (path.length() && OFStandard::fileExists(path))
    {
        std::unique_ptr<somi::data::object> obj = std::make_unique<somi::data::object>(new DcmFileFormat(), nullptr, true);
        OFCondition cond = obj->readDicom(path);
        if (cond.bad())
        {
            return luaL_error(L, "Failed to load dicom from %s (%s)", path.c_str(), cond.text());
        }
        pushDicom(L, new somi::lua::DicomContainer(obj.release(), true));
    }
    else
    {
        return luaL_error(L, "Invalid input file name '%s'", path.c_str());
    }

    return 1;
}

static int Dicom_reject(lua_State* L)
{
    const somi::lua::DicomContainer* mo = checkDicom(L, 1);

    mo->object()->reject(1);

    return 0;
}

// get dsi "str" element value
static int Dicom_getn(lua_State* L)
{
    int num_res = 0;
    int argc = lua_gettop(L);
    const somi::lua::DicomContainer* mo = checkDicom(L, 1);
    std::string path = luaL_checkstdstring(L, 2);
    const char* def_value = nullptr;

    if (argc == 3)
    {
        def_value = luaL_checkstring(L, 3);
    }

    if (path.length())
    {
        somi::data::object::get_result_type res;
        mo->cobject()->getDsiNamedElement(path, res);

        std::visit(
            [&num_res, &L, &def_value](auto&& arg)
            {
                using T = std::decay_t<decltype(arg)>;
                constexpr std::size_t lua_int_bits = sizeof(lua_Integer) * CHAR_BIT;
                if constexpr (std::is_same_v<T, int64_t>)
                {
                    num_res = 1;
                    if constexpr (lua_int_bits >= 64)
                    {
                        lua_pushinteger(L, static_cast<lua_Integer>(arg));
                    }
                    else
                    {
                        lua_pushnumber(L, static_cast<lua_Number>(arg));
                    }
                }
                else if constexpr (std::is_same_v<T, uint64_t>)
                {
                    num_res = 1;
                    if constexpr (lua_int_bits >= 64)
                    {
                        lua_pushinteger(L, static_cast<lua_Integer>(arg));
                    }
                    else
                    {
                        lua_pushnumber(L, static_cast<lua_Number>(arg));
                    }
                }
                else if constexpr (std::is_same_v<T, double>)
                {
                    num_res = 1;
                    lua_pushnumber(L, static_cast<lua_Number>(arg));
                }
                else if constexpr (std::is_same_v<T, std::string>)
                {
                    num_res = 1;
                    lua_pushlstring(L, arg.c_str(), arg.length());
                }
                else
                {
                    if (def_value)
                    {
                        lua_pushfstring(L, def_value);
                        num_res = 1;
                    }
                }
            },
            res);
    }
    return num_res;
}

static int Dicom_get(lua_State* L)
{
    int num_res = 0;
    int argc = lua_gettop(L);
    const somi::lua::DicomContainer* mo = checkDicom(L, 1);
    std::string path = luaL_checkstdstring(L, 2);
    const char* def_value = NULL;

    if (argc == 3)
    {
        def_value = luaL_checkstring(L, 3);
    }

    if (path.length())
    {
        somi::dicom::Path dcm_path;

        if (dcm_path.parse(path, false).good())
        {
            somi::data::object::get_result_type res;

            mo->cobject()->getElement(dcm_path, res);
            std::visit(
                [&argc, &mo, &num_res, &L, &def_value](auto&& arg)
                {
                    using T = std::decay_t<decltype(arg)>;
                    constexpr std::size_t lua_int_bits = sizeof(lua_Integer) * CHAR_BIT;
                    if constexpr (std::is_same_v<T, int64_t>)
                    {
                        num_res = 1;
                        if constexpr (lua_int_bits >= 64)
                        {
                            lua_pushinteger(L, static_cast<lua_Integer>(arg));
                        }
                        else
                        {
                            lua_pushnumber(L, static_cast<lua_Number>(arg));
                        }
                    }
                    else if constexpr (std::is_same_v<T, uint64_t>)
                    {
                        num_res = 1;
                        if constexpr (lua_int_bits >= 64)
                        {
                            lua_pushinteger(L, static_cast<lua_Integer>(arg));
                        }
                        else
                        {
                            lua_pushnumber(L, static_cast<lua_Number>(arg));
                        }
                    }
                    else if constexpr (std::is_same_v<T, double>)
                    {
                        num_res = 1;
                        lua_pushnumber(L, arg);
                    }
                    else if constexpr (std::is_same_v<T, std::string>)
                    {
                        num_res = 1;
                        if (argc == 4)
                        {
                            std::string enc_opts = luaL_checkstdstring(L, 4);
                            // encode string to utf-8
                            DcmSpecificCharacterSet* enc = NULL;
                            if (enc_opts.length() == 0)
                            {
                                // load character set from dicom
                                somi::data::object::get_result_type res2;
                                mo->cobject()->getElement(DCM_SpecificCharacterSet, res2);
                                if (std::holds_alternative<std::string>(res2))
                                {
                                    enc = new DcmSpecificCharacterSet();
                                    if (enc->selectCharacterSet(std::get<std::string>(res2)).bad())
                                    {
                                        delete enc;
                                        enc = NULL;
                                    }
                                }
                            }
                            else
                            {
                                enc = new DcmSpecificCharacterSet();
                                if (enc->selectCharacterSet(enc_opts).bad())
                                {
                                    delete enc;
                                    enc = NULL;
                                }
                            }

                            if (enc)
                            {
                                std::string enc_strRes;
                                if (enc->convertString(arg, enc_strRes).good())
                                {
                                    arg = enc_strRes;
                                }
                                delete enc;
                            }
                            lua_pushlstring(L, arg.c_str(), arg.length());
                        }
                        else
                            lua_pushlstring(L, arg.c_str(), arg.length());
                    }
                    else
                    {
                        if (def_value)
                        {
                            lua_pushfstring(L, def_value);
                            num_res = 1;
                        }
                    }
                },
                res);
        }
    }

    return num_res;
}

static int Dicom_getPixelFrameData(lua_State* L)
{
    int argc = lua_gettop(L);
    const somi::lua::DicomContainer* mo = checkDicom(L, 1);

    DcmDataset* dset = mo->cobject()->getDset();

    if (dset == NULL)
    {
        return luaL_error(L, "null Dicom Dataset");
    }

    lua_Integer frame = 0;
    lua_Integer max_size = -1;

    if (argc >= 2)
    {
        frame = luaL_checkinteger(L, 2);
        if (frame < 0)
            return luaL_error(L, "negative frame number");
    }
    if (argc >= 3)
    {
        max_size = luaL_checkinteger(L, 3);
    }

    somi::lua::Interpreter* inter = somi::lua::Module::interpreter(L);

    SomiFrameAccess fa;

    if (inter && inter->logger())
        inter->logger()->chainLog(&fa);

    void* buf = NULL;
    uint64_t size = 0;

    if (fa.getFrameData(dset, &buf, size, static_cast<unsigned int>(frame), max_size > 0 ? 0 : -1, max_size > 0 ? max_size : -1)
            .bad())
    {
        if (inter && inter->logger())
            inter->logger()->extVLOG(DELL_warning, NULL, 0, "Failed to get pixel frame %d data", static_cast<int>(frame));
        return 0;
    }

    lua_pushlstring(L, reinterpret_cast<char*>(buf), size);

    free(buf);

    return 1;
}

static int Dicom_getPixelFrameBitsPerSample(lua_State* L)
{
    int argc = lua_gettop(L);
    const somi::lua::DicomContainer* mo = checkDicom(L, 1);

    DcmDataset* dset = mo->cobject()->getDset();

    if (dset == NULL)
    {
        return luaL_error(L, "null Dicom Dataset");
    }

    lua_Integer frame = 0;

    if (argc >= 2)
    {
        frame = luaL_checkinteger(L, 2);
        if (frame < 0)
            return luaL_error(L, "negative frame number");
    }

    somi::lua::Interpreter* inter = somi::lua::Module::interpreter(L);

    SomiFrameAccess fa;

    if (inter && inter->logger())
        inter->logger()->chainLog(&fa);

    lua_pushnumber(L, fa.getFrameBitsPerSample(dset, static_cast<unsigned int>(frame)));

    return 1;
}

// return element meta information (group, element, vr, vm, size)
// in: element position 0..n (card)

static int Dicom_geti(lua_State* L)
{
    int num_res = 0;
    int argc = lua_gettop(L);
    const somi::lua::DicomContainer* mo = checkDicom(L, 1);
    std::string path = luaL_checkstdstring(L, 2);
    bool get_value = false;

    if (argc >= 3)
        get_value = luaL_checkinteger(L, 3) ? true : false;

    if (path.length())
    {
        somi::dicom::Path dcm_path;

        if (dcm_path.parse(path, false).good())
        {
            auto me = mo->cobject()->getElement(dcm_path);

            if (me)
            {
                const char* vr = me->getVR().getVRName();
                std::string name = me->getName();
                Uint32 len = me->getLength();
                Uint32 vm = me->getVM();

                lua_pushinteger(L, me->getGTag());
                lua_pushinteger(L, me->getETag());
                lua_pushstring(L, name.c_str());
                lua_pushstring(L, vr);
                lua_pushinteger(L, vm);
                lua_pushinteger(L, len);

                num_res = 6;

                if (get_value)
                {
                    std::string rv;
                    me->getAsBytes(rv, -1);
                    lua_pushlstring(L, rv.c_str(), rv.length());
                    num_res++;
                }
            }
        }
    }

    if (!num_res)
    {
        lua_pushnil(L);
        num_res++;
    }

    return num_res;
}

static int Dicom_put(lua_State* L)
{
    int argc = lua_gettop(L);

    const somi::lua::DicomContainer* mo = checkDicom(L, 1);
    if (mo->object() == nullptr)
        return luaL_error(L, "read only dicom object");

    std::string path = luaL_checkstdstring(L, 2);
    size_t value_len = 0;
    const char* value = lua_tolstring(L, 3, &value_len);
    DcmEVR evr = EVR_UNKNOWN;
    bool checkPrivateReservations = true;

    if (argc > 3)
    {
        if (!lua_isnil(L, 4))
        {
            if (lua_istable(L, 4))
            {
                lua_pushnil(L); /* first key */
                while (lua_next(L, 4) != 0)
                {
                    if (lua_type(L, -2) == LUA_TSTRING)
                    {
                        const char* key = lua_tostring(L, -2);
                        if (key)
                        {
                            if (strcmp(key, "checkPrivateReservations") == 0)
                            {
                                checkPrivateReservations = lua_toboolean(L, -1) == 0 ? false : true;
                            }
                            else if (strcmp(key, "VR") == 0)
                            {
                                const char* vrstr = lua_tostring(L, -1);

                                evr = DcmVR(vrstr).getEVR();
                            }
                        }
                    }
                    /* removes 'value'; keeps 'key' for next iteration */
                    lua_pop(L, 1);
                }
            }
            else
            {
                std::string vrstr = luaL_checkstdstring(L, 4);

                evr = DcmVR(vrstr.c_str()).getEVR();
            }
        }
    }

    if (path.length() && value)
    {
        somi::dicom::Path dcm_path;

        if (dcm_path.parse(path, false).good())
        {
            std::string strRes(value, value_len);
            if (evr != EVR_UNKNOWN && !path.empty())
                dcm_path.nodes().back().setEVR(evr);

            mo->object()->setElement(dcm_path, strRes, &checkPrivateReservations);
        }
    }

    return 0;
}

static int Dicom_remove(lua_State* L)
{
    const somi::lua::DicomContainer* mo = checkDicom(L, 1);
    if (mo->object() == nullptr)
        return luaL_error(L, "read only dicom object");

    std::string path = luaL_checkstdstring(L, 2);

    if (path.length())
    {
        somi::dicom::Path dcm_path;

        if (dcm_path.parse(path, false).good())
        {
            mo->object()->removeElement(dcm_path);
        }
    }

    return 0;
}

static int Dicom_check_exists(lua_State* L)
{
    bool bExists = false;
    const somi::lua::DicomContainer* mo = checkDicom(L, 1);
    std::string path = luaL_checkstdstring(L, 2);

    if (path.length())
    {
        somi::dicom::Path dcm_path;

        if (dcm_path.parse(path, false).good())
        {
            bExists = mo->cobject()->checkExists(dcm_path);
        }
    }

    lua_pushboolean(L, bExists);

    return 1;
}

static int Dicom_get_num(lua_State* L)
{
    int num = 0;
    int argc = lua_gettop(L);
    const somi::lua::DicomContainer* mo = checkDicom(L, 1);
    const char* path = "";

    if (argc == 2)
    {
        path = luaL_checkstring(L, 2);
    }

    if (path)
    {
        somi::dicom::Path dcm_path;

        if (dcm_path.parse(path, false).good())
        {
            num = static_cast<int>(mo->cobject()->getNumElements(dcm_path));
        }
    }

    lua_pushinteger(L, num);

    return 1;
}

static int Dicom_get_storage_name(lua_State* L)
{
    std::string value;
    const somi::lua::DicomContainer* mo = checkDicom(L, 1);

    if (mo)
    {
        value = mo->cobject()->getStorageName();
    }

    lua_pushlstring(L, value.c_str(), value.length());

    return 1;
}

static int Dicom_get_src_ae(lua_State* L)
{
    int argc = lua_gettop(L);

    std::string value;
    const somi::lua::DicomContainer* mo = checkDicom(L, 1);
    if (mo)
    {
        if (argc > 1)
        {
            // set functionality
            if (mo->object() == nullptr)
                return luaL_error(L, "read only dicom object");
            std::string new_value = luaL_checkstdstring(L, 2);
            if (new_value.length())
            {
                mo->object()->setNetworkParams().callingAE(new_value);
            }
        }

        value = mo->cobject()->getNetworkParams().callingAE();
    }

    lua_pushlstring(L, value.c_str(), value.length());

    return 1;
}

static int Dicom_get_src_host(lua_State* L)
{
    int argc = lua_gettop(L);

    std::string value;
    const somi::lua::DicomContainer* mo = checkDicom(L, 1);
    if (mo)
    {
        if (argc > 1)
        {
            // set functionality
            if (mo->object() == nullptr)
                return luaL_error(L, "read only dicom object");
            std::string new_value = luaL_checkstdstring(L, 2);
            if (new_value.length())
            {
                mo->object()->setNetworkParams().callingHost(new_value);
            }
        }

        value = mo->cobject()->getNetworkParams().callingHost();
    }

    lua_pushlstring(L, value.c_str(), value.length());

    return 1;
}

static int Dicom_get_local_addr(lua_State* L)
{
    std::string value;
    const somi::lua::DicomContainer* mo = checkDicom(L, 1);

    if (mo)
    {
        value = mo->cobject()->getNetworkParams().calledHost();
    }

    lua_pushlstring(L, value.c_str(), value.length());

    return 1;
}

static int Dicom_get_local_ae(lua_State* L)
{
    std::string value;
    const somi::lua::DicomContainer* mo = checkDicom(L, 1);

    if (mo)
    {
        value = mo->cobject()->getNetworkParams().calledAE();
    }

    lua_pushlstring(L, value.c_str(), value.length());

    return 1;
}

static int Dicom_get_local_port(lua_State* L)
{
    int value = 0;
    const somi::lua::DicomContainer* mo = checkDicom(L, 1);

    if (mo)
    {
        value = mo->cobject()->getNetworkParams().calledPort();
    }

    lua_pushinteger(L, value);

    return 1;
}

static int Dicom_dest_host(lua_State* L)
{
    int argc = lua_gettop(L);

    std::string value;
    const somi::lua::DicomContainer* mo = checkDicom(L, 1);
    if (mo)
    {
        if (argc > 1)
        {
            // set functionality
            if (mo->object() == nullptr)
                return luaL_error(L, "read only dicom object");
            std::string new_value = luaL_checkstdstring(L, 2);
            if (new_value.length())
            {
                mo->object()->setNetworkParams().destHost(new_value);
            }
        }

        value = mo->cobject()->getNetworkParams().destHost();
    }

    lua_pushlstring(L, value.c_str(), value.length());

    return 1;
}

static int Dicom_dest_ae(lua_State* L)
{
    int argc = lua_gettop(L);

    std::string value;
    const somi::lua::DicomContainer* mo = checkDicom(L, 1);
    if (mo)
    {
        if (argc > 1)
        {
            // set functionality
            if (mo->object() == nullptr)
                return luaL_error(L, "read only dicom object");
            std::string new_value = luaL_checkstdstring(L, 2);
            if (new_value.length())
            {
                mo->object()->setNetworkParams().destAE(new_value);
            }
        }

        value = mo->cobject()->getNetworkParams().destAE();
    }

    lua_pushlstring(L, value.c_str(), value.length());

    return 1;
}

static int Dicom_dest_port(lua_State* L)
{
    int argc = lua_gettop(L);

    int value = 0;
    const somi::lua::DicomContainer* mo = checkDicom(L, 1);
    if (mo)
    {
        if (argc > 1)
        {
            // set functionality
            if (mo->object() == nullptr)
                return luaL_error(L, "read only dicom object");
            lua_Integer new_value = luaL_checkinteger(L, 2);
            mo->object()->setNetworkParams().destPort(static_cast<int>(new_value));
        }
        value = mo->cobject()->getNetworkParams().destPort();
    }

    lua_pushinteger(L, value);

    return 1;
}

static int Dicom_gc(lua_State* L)
{
    int index = 1;

    if (lua_type(L, index) == LUA_TUSERDATA)
    {
        somi::lua::DicomContainer** pi
            = reinterpret_cast<somi::lua::DicomContainer**>(luaL_checkudata(L, index, somi::lua::ModuleDicom::CLASS_TYPE));
        if (pi)
        {
            if (*pi)
                delete *pi;
        }
    }

    return 0;
}

static int Dicom_tostring(lua_State* L)
{
    const somi::lua::DicomContainer* di = checkDicom(L, 1);

    std::string value = di->cobject()->toString();

    lua_pushlstring(L, value.c_str(), value.length());

    return 1;
}

static int Dicom_toRGB(lua_State* L)
{
    const somi::lua::DicomContainer* mo = checkDicom(L, 1);
    if (mo->object() == nullptr)
        return luaL_error(L, "read only dicom object");

    int res = 0;

    // Convert params
    // cppcheck-suppress variableScope
    std::string derivationDescription = "Converted to RGB";

    DcmDataset* dset = mo->object()->getDset();
    if (dset == NULL)
    {
        return luaL_error(L, "null Dicom Dataset");
    }

    const char* photometricInterpretation = NULL;
    dset->findAndGetString(DCM_PhotometricInterpretation, photometricInterpretation);

    // check that it has photometricInterpretation, and it is not RGB yet. And not MONOCRHOME -- it's not supported
    if ((photometricInterpretation != NULL) && (STRCOMPARE_NOCASE(photometricInterpretation, "RGB") != 0)
        && (STRCOMPARE_NOCASE(photometricInterpretation, "MONOCHROME1") != 0)
        && (STRCOMPARE_NOCASE(photometricInterpretation, "MONOCHROME2") != 0))
    {
        /* make sure that pixel data is loaded before output file is created */
        dset->loadAllDataIntoMemory();

        // use little endidn to get RGB image (otherwise it gets YBR image for YBR dicom)
        E_TransferSyntax xfer = EXS_LittleEndianImplicit;
        dset->chooseRepresentation(xfer, NULL);
        DicomImage* image = new DicomImage(dset, xfer);

        if (image != NULL)
        {
            if (image->getStatus() == EIS_Normal)
            {
                res = image->writeImageToDataset(*dset);
            }
            /* cleanup original image */
            delete image;
        }
        else
        {
            return luaL_error(L, "memory not found toRgb() error");
        }

        // ======================================================================
        // update some header attributes
        // update Derivation Description
        // cppcheck-suppress knownConditionTrueFalse
        if (res && (!derivationDescription.empty()))
        {
            const char* oldDerivation = NULL;
            if (dset->findAndGetString(DCM_DerivationDescription, oldDerivation).good() && oldDerivation != NULL)
            {
                // append old Derivation Description, if any
                derivationDescription += " [";
                derivationDescription += oldDerivation;
                derivationDescription += "]";
                if (derivationDescription.length() > 1024)
                {
                    // ST is limited to 1024 characters, cut off tail
                    derivationDescription.erase(1020);
                    derivationDescription += "...]";
                }
            }
            dset->putAndInsertString(DCM_DerivationDescription, derivationDescription.c_str());
        }
    }

    lua_pushboolean(L, res);
    return 1;
}

static int writeImage8BitToDataset(DicomImage* image, DcmItem& dataset, const uint16_t planar)
{
    int result = 0;

    /* create new pixel data element */
    DcmPixelData* pixel = new DcmPixelData(DCM_PixelData);
    if (pixel != NULL)
    {
        bool ok = false;
        /* number of samples */
        const unsigned long count = image->getOutputDataSize(8);

        /* write 8 bit pixel data (OB) */
        Uint8* data = NULL;
        if (pixel->createUint8Array(static_cast<uint32_t>(count), data).good()
            && image->getOutputData(OFstatic_cast(void*, data), OFstatic_cast(size_t, count), 8, 0, planar))
        {
            ok = true;
        }

        /* check whether pixel data has been written and insert element into the dataset */
        if (ok && dataset.insert(pixel, true /*replaceOld*/).good())
        {
            // char numBuf[20];
            /* set color model */
            if (image->getPhotometricInterpretation() == EPI_YBR_Full)
                dataset.putAndInsertString(DCM_PhotometricInterpretation, "YBR_FULL");
            else
                dataset.putAndInsertString(DCM_PhotometricInterpretation, "RGB");
            dataset.putAndInsertUint16(DCM_SamplesPerPixel, 3);
            dataset.putAndInsertUint16(DCM_PlanarConfiguration, planar);
            /* set pixel encoding and data */
            dataset.putAndInsertUint16(DCM_BitsAllocated, 8);
            dataset.putAndInsertUint16(DCM_PixelRepresentation, 0);

            dataset.putAndInsertUint16(DCM_BitsStored, 8);
            dataset.putAndInsertUint16(DCM_HighBit, 8 - 1);
            /* update other DICOM attributes */
            result = 1;
        }
        else
        {
            /* pixel data element has not been inserted, thus delete it */
            delete pixel;
        }
    }

    return result;
}

static int Dicom_toYBR(lua_State* L)
{
    const somi::lua::DicomContainer* mo = checkDicom(L, 1);
    if (mo->object() == nullptr)
        return luaL_error(L, "read only dicom object");

    int res = 0;

    // Convert params
    // cppcheck-suppress variableScope
    std::string derivationDescription = "Converted to YBR_FULL";

    DcmDataset* dset = mo->object()->getDset();

    if (dset == NULL)
    {
        return luaL_error(L, "null Dicom Dataset");
    }
    else
    {
        const char* photometricInterpretation = NULL;
        dset->findAndGetString(DCM_PhotometricInterpretation, photometricInterpretation);

        // check that it has photometricInterpretation, and it is not RGB yet. And not MONOCRHOME -- it's not supported
        if ((photometricInterpretation != NULL) && (STRCOMPARE_NOCASE(photometricInterpretation, "YBR_FULL") != 0)
            && (STRCOMPARE_NOCASE(photometricInterpretation, "MONOCHROME1") != 0)
            && (STRCOMPARE_NOCASE(photometricInterpretation, "MONOCHROME2") != 0))
        {
            /* make sure that pixel data is loaded before output file is created */
            dset->loadAllDataIntoMemory();

            // At first convert to RGB because converting to YBR needs 3 samples per pixel

            // use little endidn to get RGB image (otherwise it gets YBR image for YBR dicom)
            E_TransferSyntax xfer = EXS_LittleEndianImplicit;
            dset->chooseRepresentation(xfer, NULL);
            DicomImage* image = new DicomImage(dset, xfer);

            if (image != NULL)
            {
                if (image->getStatus() == EIS_Normal)
                {
                    res = image->writeImageToDataset(*dset);
                }
                /* cleanup original image */
                delete image;
            }
            else
            {
                return luaL_error(L, "memory not found toYbr() error");
            }

            // convert to YBR
            DiDocument* doc = new DiDocument(dset, EXS_Unknown, CIF_KeepYCbCrColorModel /*| CIF_MayDetachPixelData*/, 0, 0);
            if (doc == NULL)
            {
                return luaL_error(L, "memory not found toYbr() error");
            }

            DiYBRImage* imageYBR = new DiYBRImage(doc, EIS_Normal);
            if (imageYBR != NULL)
            {
                if (imageYBR->getStatus() == EIS_Normal)
                {
                    res = imageYBR->writeImageToDataset(*dset, 0, 2);
                }
                /* cleanup original image */
                delete imageYBR;
            }
            else
            {
                return luaL_error(L, "memory not found toYbr() error");
            }

            delete doc;

            // ======================================================================
            // update some header attributes
            // update Derivation Description
            // cppcheck-suppress knownConditionTrueFalse
            if (res && (!derivationDescription.empty()))
            {
                const char* oldDerivation = NULL;
                if (dset->findAndGetString(DCM_DerivationDescription, oldDerivation).good() && oldDerivation != NULL)
                {
                    // append old Derivation Description, if any
                    derivationDescription += " [";
                    derivationDescription += oldDerivation;
                    derivationDescription += "]";
                    if (derivationDescription.length() > 1024)
                    {
                        // ST is limited to 1024 characters, cut off tail
                        derivationDescription.erase(1020);
                        derivationDescription += "...]";
                    }
                }
                dset->putAndInsertString(DCM_DerivationDescription, derivationDescription.c_str());
            }
        }
    }

    lua_pushboolean(L, res);
    return 1;
}

static int Dicom_toRGB8bit(lua_State* L)
{
    int argc = lua_gettop(L);

    const somi::lua::DicomContainer* mo = checkDicom(L, 1);
    if (mo->object() == nullptr)
        return luaL_error(L, "read only dicom object");

    int res = 0;
    lua_Integer planar = 2;

    if (argc == 2)
    {
        planar = luaL_checkinteger(L, 2);
    }

    // Convert params
    // cppcheck-suppress variableScope
    std::string derivationDescription = "Converted to RGB 8 bit";

    DcmDataset* dset = mo->object()->getDset();

    if (dset == NULL)
    {
        return luaL_error(L, "null Dicom Dataset");
    }
    else
    {
        const char* photometricInterpretation = NULL;
        dset->findAndGetString(DCM_PhotometricInterpretation, photometricInterpretation);

        // get planar configuration if needed
        if (planar == 2)
        {
            Uint16 imagePlanarConfiguration = 0;
            if ((dset->findAndGetUint16(DCM_PlanarConfiguration, imagePlanarConfiguration)).bad())
                imagePlanarConfiguration = 0;

            planar = imagePlanarConfiguration;
        }


        // check that it has photometricInterpretation, and it is not RGB yet. And not MONOCRHOME -- it's not supported
        if ((photometricInterpretation != NULL) && (STRCOMPARE_NOCASE(photometricInterpretation, "RGB") != 0)
            && (STRCOMPARE_NOCASE(photometricInterpretation, "MONOCHROME1") != 0)
            && (STRCOMPARE_NOCASE(photometricInterpretation, "MONOCHROME2") != 0))
        {
            /* make sure that pixel data is loaded before output file is created */
            dset->loadAllDataIntoMemory();

            // use little endidn to get RGB image (otherwise it gets YBR image for YBR dicom)
            E_TransferSyntax xfer = EXS_LittleEndianImplicit;
            dset->chooseRepresentation(xfer, NULL);
            DicomImage* image = new DicomImage(dset, xfer);

            if (image != NULL)
            {
                if (image->getStatus() == EIS_Normal)
                {
                    res = writeImage8BitToDataset(image, *dset, static_cast<uint16_t>(planar));
                }
                /* cleanup original image */
                delete image;
            }
            else
            {
                return luaL_error(L, "memory not found toRgb() error");
            }

            // ======================================================================
            // update some header attributes
            // update Derivation Description
            // cppcheck-suppress knownConditionTrueFalse
            if (res && (!derivationDescription.empty()))
            {
                const char* oldDerivation = NULL;
                if (dset->findAndGetString(DCM_DerivationDescription, oldDerivation).good() && oldDerivation != NULL)
                {
                    // append old Derivation Description, if any
                    derivationDescription += " [";
                    derivationDescription += oldDerivation;
                    derivationDescription += "]";
                    if (derivationDescription.length() > 1024)
                    {
                        // ST is limited to 1024 characters, cut off tail
                        derivationDescription.erase(1020);
                        derivationDescription += "...]";
                    }
                }
                dset->putAndInsertString(DCM_DerivationDescription, derivationDescription.c_str());
            }
        }
    }

    lua_pushboolean(L, res);
    return 1;
}

static int Dicom_toYBR8bit(lua_State* L)
{
    int argc = lua_gettop(L);

    const somi::lua::DicomContainer* mo = checkDicom(L, 1);
    if (mo->object() == nullptr)
        return luaL_error(L, "read only dicom object");

    int res = 0;
    lua_Integer planar = 2;

    if (argc == 2)
    {
        planar = luaL_checkinteger(L, 2);
    }

    // Convert params
    // cppcheck-suppress variableScope
    std::string derivationDescription = "Converted to YBR_FULL 8 bit";

    DcmDataset* dset = mo->object()->getDset();

    if (dset == NULL)
    {
        return luaL_error(L, "null Dicom Dataset");
    }
    else
    {
        const char* photometricInterpretation = NULL;
        dset->findAndGetString(DCM_PhotometricInterpretation, photometricInterpretation);

        // get planar configuration if needed
        if (planar == 2)
        {
            Uint16 imagePlanarConfiguration = 0;
            if ((dset->findAndGetUint16(DCM_PlanarConfiguration, imagePlanarConfiguration)).bad())
                imagePlanarConfiguration = 0;

            planar = imagePlanarConfiguration;
        }

        // check that it has photometricInterpretation, and it is not RGB yet. And not MONOCRHOME -- it's not supported
        if ((photometricInterpretation != NULL) && (STRCOMPARE_NOCASE(photometricInterpretation, "YBR_FULL") != 0)
            && (STRCOMPARE_NOCASE(photometricInterpretation, "MONOCHROME1") != 0)
            && (STRCOMPARE_NOCASE(photometricInterpretation, "MONOCHROME2") != 0))
        {
            /* make sure that pixel data is loaded before output file is created */
            dset->loadAllDataIntoMemory();

            // At first convert to RGB because converting to YBR needs 3 samples per pixel

            // use little endidn to get RGB image (otherwise it gets YBR image for YBR dicom)
            E_TransferSyntax xfer = EXS_LittleEndianImplicit;
            dset->chooseRepresentation(xfer, NULL);
            DicomImage* image = new DicomImage(dset, xfer);

            if (image != NULL)
            {
                if (image->getStatus() == EIS_Normal)
                {
                    res = writeImage8BitToDataset(image, *dset, static_cast<uint16_t>(planar));
                }
                /* cleanup original image */
                delete image;
            }
            else
            {
                return luaL_error(L, "memory not found toYbr() error");
            }

            // convert to YBR
            DiDocument* doc = new DiDocument(dset, EXS_Unknown, CIF_KeepYCbCrColorModel /*| CIF_MayDetachPixelData*/, 0, 0);
            if (doc == NULL)
            {
                return luaL_error(L, "memory not found toYbr() error");
            }

            DiYBRImage* imageYBR = new DiYBRImage(doc, EIS_Normal);
            if (imageYBR != NULL)
            {
                if (imageYBR->getStatus() == EIS_Normal)
                {
                    res = imageYBR->writeImageToDataset(*dset, 0, 2);
                }
                /* cleanup original image */
                delete imageYBR;
            }
            else
            {
                return luaL_error(L, "memory not found toYbr() error");
            }

            delete doc;

            // ======================================================================
            // update some header attributes
            // update Derivation Description
            // cppcheck-suppress knownConditionTrueFalse
            if (res && (!derivationDescription.empty()))
            {
                const char* oldDerivation = NULL;
                if (dset->findAndGetString(DCM_DerivationDescription, oldDerivation).good() && oldDerivation != NULL)
                {
                    // append old Derivation Description, if any
                    derivationDescription += " [";
                    derivationDescription += oldDerivation;
                    derivationDescription += "]";
                    if (derivationDescription.length() > 1024)
                    {
                        // ST is limited to 1024 characters, cut off tail
                        derivationDescription.erase(1020);
                        derivationDescription += "...]";
                    }
                }
                dset->putAndInsertString(DCM_DerivationDescription, derivationDescription.c_str());
            }
        }
    }

    lua_pushboolean(L, res);
    return 1;
}

/*
<result, message> Dicom.resize(new width, <optional new height>)

parameters:
* new width - integer, mandatory parameter defines width of resulting image
* new height - integer, optional parameter, method must calculate it if missed

return:
* non zero integer (true) if processed successfully
* pair: <zero (integer), message string> if something bad happened

this method should allow image downscale and upscale
*/
static int Dicom_resize(lua_State* L)
{
    int argc = lua_gettop(L);
    if (argc < 2)
    {
        return luaL_error(L, "invalid arguments");
    }

    // check params
    const somi::lua::DicomContainer* mo = checkDicom(L, 1);
    if (mo->object() == nullptr)
        return luaL_error(L, "read only dicom object");

    DcmDataset* dset = mo->object()->getDset();
    if (dset == NULL)
    {
        lua_pushboolean(L, false);
        lua_pushstring(L, "null Dicom Dataset");
        return 2;
    }

    lua_Integer width = luaL_checkinteger(L, 2);
    lua_Integer height = (argc > 2) ? luaL_checkinteger(L, 3) : 0;

    if (width <= 0 || height < 0)
    {
        lua_pushboolean(L, false);
        lua_pushstring(L, "invalid arguments width and height should be more than 0");
        return 2;
    }

    E_TransferSyntax xfer = dset->getCurrentXfer();

    /* make sure that pixel data is loaded before output file is created */
    OFCondition cond = dset->loadAllDataIntoMemory();
    if (cond.bad())
    {
        lua_pushboolean(L, false);
        lua_pushstring(L, "failed to load dataset");
        return 2;
    }

    std::unique_ptr<DicomImage> image = std::make_unique<DicomImage>(dset, dset->getCurrentXfer());
    if (image == nullptr || (image->getWidth() == 0) || (image->getHeight() == 0))
    {
        lua_pushboolean(L, false);
        lua_pushstring(L, "failed to load pixel data");
        return 2;
    }

    std::unique_ptr<DicomImage> scaledImage(
        image->createScaledImage(static_cast<unsigned long>(width), static_cast<unsigned long>(height)));
    image.reset();

    if (scaledImage == nullptr)
    {
        lua_pushboolean(L, false);
        lua_pushstring(L, "scale image error");
        return 2;
    }

    int res = scaledImage->writeImageToDataset(*dset);
    scaledImage.reset();

    // restore representation if needed
    // because in case of original compressed data it needs to compress
    cond = dset->chooseRepresentation(xfer, NULL);
    if (cond.bad())
    {
        lua_pushboolean(L, false);
        lua_pushstring(L, "failed to restore representation");
        return 2;
    }

    lua_pushboolean(L, res);
    if (res)
        lua_pushnil(L);
    else
        lua_pushstring(L, "write scaled image error");
    return 2;
}

/*
<result, message> Dicom.chooseRepresentation(target syntax)

 select a specific representation (compressed or uncompressed) of the dataset
 and create the representation if needed. This may cause compression or decompression
 to be applied to the pixel data in the dataset.

parameters:
* target syntax - optional parameter, defines transfer syntax uid

return:
* non zero integer (true) if processed successfully
* pair: <zero (integer), message string> if something bad happened

*/
static int Dicom_chooseRepresentation(lua_State* L)
{
    int argc = lua_gettop(L);

    const somi::lua::DicomContainer* mo = checkDicom(L, 1);
    if (mo->object() == nullptr)
        return luaL_error(L, "read only dicom object");

    DcmDataset* dset = mo->object()->getDset();
    if (dset == NULL)
    {
        return luaL_error(L, "null Dicom Dataset");
    }

    if (argc < 2)
    {
        return luaL_error(L, "invalid arguments");
    }

    DcmXfer pxfer(luaL_checkstring(L, 2));
    E_TransferSyntax xfer = pxfer.getXfer();

    if (xfer == EXS_Unknown)
    {
        lua_pushboolean(L, false);
        lua_pushstring(L, "can't recognize transfer syntax");
        return 2;
    }

    /* make sure that pixel data is loaded before output file is created */
    OFCondition cond = dset->loadAllDataIntoMemory();
    if (cond.good())
    {
        cond = dset->chooseRepresentation(xfer, NULL);
        dset->removeAllButCurrentRepresentations();
    }

    lua_pushboolean(L, cond.good());
    if (cond.good())
        lua_pushnil(L);
    else
        lua_pushstring(L, cond.text());
    return 2;
}

/*
<result> Dicom.getRepresentation()

 return the current transfer syntax

return:
* name of current transfer syntaxes or empty string otherwise

*/
static int Dicom_getRepresentation(lua_State* L)
{
    somi::lua::DicomContainer* mo = checkDicom(L, 1);

    DcmDataset* dset = mo->cobject()->getDset();
    if (!dset)
    {
        return luaL_error(L, "null Dicom Dataset");
    }

    DcmXfer* pxfer = new DcmXfer(dset->getCurrentXfer());
    if (!pxfer)
    {
        return luaL_error(L, "create xfer error");
    }
    std::string_view name = pxfer->getXferName();
    std::string_view uid = pxfer->getXferID();
    delete pxfer;

    lua_pushlstring(L, name.data(), name.length());
    lua_pushlstring(L, uid.data(), uid.length());
    return 2;
}

static int Dicom_compress(lua_State* L)
{
    int argc = lua_gettop(L);

    somi::lua::DicomContainer* mo = checkDicom(L, 1);
    if (mo->object() == nullptr)
        return luaL_error(L, "read only dicom object");

    DcmDataset* dset = mo->object()->getDset();
    int res = 0;

    if (dset == NULL)
    {
        return luaL_error(L, "null Dicom Dataset");
    }
    else
    {
        E_TransferSyntax xfer = EXS_JPEGProcess14SV1;

        if (argc == 2)
        {
            const char* ts = lua_tostring(L, 2);

            if (STRCOMPARE_NOCASE(ts, "jpeg") == 0)
            {
                xfer = EXS_JPEGProcess14SV1;
            }
            else if (STRCOMPARE_NOCASE(ts, "jpeg-ls") == 0)
            {
                xfer = EXS_JPEGLSLossless;
            }
            else if (STRCOMPARE_NOCASE(ts, "jpeg-2000") == 0)
            {
                xfer = EXS_JPEG2000;
            }
            else
            {
                xfer = EXS_Unknown;
            }
        }

        // DJ_RPLossy rp(50);
        // DcmXfer opt_oxferSyn(opt_oxfer);

        if (xfer != EXS_Unknown)
        {
            /* make sure that pixel data is loaded before output file is created */
            if (dset->loadAllDataIntoMemory().bad())
            {
                return luaL_error(L, "load all data error ");
            }

            // decompress before compress
            if (dset->chooseRepresentation(EXS_LittleEndianExplicit, NULL).good())
            {
                res = dset->chooseRepresentation(xfer, NULL).good();
            }
        }
    }

    lua_pushboolean(L, res);
    return 1;
}

template<typename T>
static void fillRectMono(T* data, Uint16 cols, int x, int y, int w, int h, Uint32 pixsize, T color)
{
    if (x < 0 || y < 0 || w < 0 || h < 0)
        return;

    for (size_t iy = static_cast<size_t>(y); iy < static_cast<size_t>(y + h); ++iy)
    {
        for (size_t ix = static_cast<size_t>(x); ix < static_cast<size_t>(x + w); ++ix)
        {
            data[(iy * cols + ix) * pixsize] = color;
        }
    }
}

template<typename T>
static void fillRect(
    T* data, Uint16 cols, int x, int y, int w, int h, Uint32 delta, Uint32 pixsize, T color1, T color2, T color3)
{
    if (x < 0 || y < 0 || w < 0 || h < 0)
        return;

    for (size_t iy = static_cast<size_t>(y); iy < static_cast<size_t>(y + h); ++iy)
    {
        for (size_t ix = static_cast<size_t>(x); ix < static_cast<size_t>(x + w); ++ix)
        {
            data[(iy * cols + ix) * pixsize] = color1;
            data[(iy * cols + ix) * pixsize + delta] = color2;
            data[(iy * cols + ix) * pixsize + delta * 2] = color3;
        }
    }
}

template<typename T>
static void calcRectAvgColorMono(T* data, Uint16 cols, int x, int y, int w, int h, Uint32 pixsize, T& color)
{
    if (x < 0 || y < 0 || w < 0 || h < 0)
        return;

    Uint32 d1 = 0;
    for (size_t iy = static_cast<size_t>(y); iy < static_cast<size_t>(y + h); ++iy)
    {
        for (size_t ix = static_cast<size_t>(x); ix < static_cast<size_t>(x + w); ++ix)
        {
            d1 += data[(iy * cols + ix) * pixsize];
        }
    }
    color = static_cast<T>(d1 / static_cast<unsigned int>(h) / static_cast<unsigned int>(w));
}

template<typename T>
static void calcRectAvgColor(
    T* data, Uint16 cols, int x, int y, int w, int h, Uint32 delta, Uint32 pixsize, T& color1, T& color2, T& color3)
{
    if (x < 0 || y < 0 || w < 0 || h < 0)
        return;

    Uint32 d1 = 0;
    Uint32 d2 = 0;
    Uint32 d3 = 0;

    for (size_t iy = static_cast<size_t>(y); iy < static_cast<size_t>(y + h); ++iy)
    {
        for (size_t ix = static_cast<size_t>(x); ix < static_cast<size_t>(x + w); ++ix)
        {
            d1 += data[(iy * cols + ix) * pixsize];
            d2 += data[(iy * cols + ix) * pixsize + delta];
            d3 += data[(iy * cols + ix) * pixsize + delta * 2];
        }
    }

    color1 = static_cast<T>(d1 / static_cast<unsigned int>(h) / static_cast<unsigned int>(w));
    color2 = static_cast<T>(d2 / static_cast<unsigned int>(h) / static_cast<unsigned int>(w));
    color3 = static_cast<T>(d3 / static_cast<unsigned int>(h) / static_cast<unsigned int>(w));
}

static int Dicom_maskRects(lua_State* L)
{
    int argc = lua_gettop(L);

    somi::lua::DicomContainer* mo = checkDicom(L, 1);
    if (mo == NULL)
    {
        return luaL_error(L, "invalid dicom argument");
    }
    if (mo->object() == nullptr)
        return luaL_error(L, "read only dicom object");

    if (argc < 2)
    {
        return luaL_error(L, "invalid argument");
    }

    // 1st argument must be a table (t)
    luaL_checktype(L, 2, LUA_TTABLE);

#if LUA_VERSION_NUM < 502
    int rectCount = static_cast<int>(lua_objlen(L, 2)); /* get size of table */
#else
    int rectCount = static_cast<int>(lua_rawlen(L, 2)); /* get size of table */
#endif

    DcmDataset* dset = mo->object()->getDset();
    if (dset == NULL)
    {
        return luaL_error(L, "get dataset error");
    }

    Uint16 rows = 0;
    Uint16 cols = 0;
    if (dset->findAndGetUint16(DCM_Rows, rows).bad())
    {
        return luaL_error(L, "get rows error");
    }
    if (dset->findAndGetUint16(DCM_Columns, cols).bad())
    {
        return luaL_error(L, "get cols error");
    }

    // parse list of rects
    struct _rect
    {
        int x;
        int y;
        int w;
        int h;
    };
    std::vector<_rect> rects;

    for (int i = 1; i <= rectCount; i++)
    {
        lua_rawgeti(L, 2, i);
        luaL_checktype(L, -1, LUA_TTABLE);
#if LUA_VERSION_NUM < 502
        int n1 = static_cast<int>(lua_objlen(L, -1)); /* get size of table */
#else
        int n1 = static_cast<int>(lua_rawlen(L, -1)); /* get size of table */
#endif
        if (n1 == 4)
        {
            // get data from lua array
            lua_rawgeti(L, -1, 1);
            lua_Integer x1 = luaL_checkinteger(L, -1);
            lua_pop(L, 1);
            lua_rawgeti(L, -1, 2);
            lua_Integer y1 = luaL_checkinteger(L, -1);
            lua_pop(L, 1);
            lua_rawgeti(L, -1, 3);
            lua_Integer x2 = x1 + luaL_checkinteger(L, -1);
            lua_pop(L, 1);
            lua_rawgeti(L, -1, 4);
            lua_Integer y2 = y1 + luaL_checkinteger(L, -1);
            lua_pop(L, 1);

            // clip rectangle to fit in image
            _rect r = { std::max(int{ 0 }, static_cast<int>(x1)),
                std::max(int{ 0 }, static_cast<int>(y1)),
                (std::min(static_cast<int>(x2), static_cast<int>(cols)) - r.x),
                (std::min(static_cast<int>(y2), static_cast<int>(rows)) - r.y) };

            if (r.x < cols && r.y < rows && r.w > 0 && r.h > 0)
            {
                rects.push_back(r);
            }
        }
        lua_pop(L, 1);
    }

    // no valid rectangles so just exit
    if (rects.empty())
    {
        lua_pushboolean(L, 1);
        return 1;
    }

    DcmXfer cur_xfer(dset->getCurrentXfer());
    // check if we have compressed data
    if (cur_xfer.isPixelDataCompressed())
    {
        /* make sure that pixel data is loaded before output file is created */
        if (dset->loadAllDataIntoMemory().bad())
        {
            return luaL_error(L, "load all data error ");
        }

        // decompress
        if (dset->chooseRepresentation(EXS_LittleEndianExplicit, NULL).bad())
        {
            return luaL_error(L, "decode error");
        }
    }

    DcmElement* element = NULL;

    Uint16 samplePerPixel = 0;
    Uint16 planarConfiguration = 0;
    Uint16 bitsAllocated = 0;
    long int numOfFrames = 0;

    if (dset->findAndGetUint16(DCM_SamplesPerPixel, samplePerPixel).bad())
    {
        return luaL_error(L, "get sampleperpixel error");
    }

    if (dset->findAndGetUint16(DCM_BitsAllocated, bitsAllocated).bad())
    {
        return luaL_error(L, "get bitsallocated error");
    }

    // no need to check if this tag is not presented -- just use default (0)
    dset->findAndGetUint16(DCM_PlanarConfiguration, planarConfiguration);

    if (dset->findAndGetLongInt(DCM_NumberOfFrames, numOfFrames).bad())
    {
        numOfFrames = 1;
    }

    const char* photometricInterpretation;
    if (dset->findAndGetString(DCM_PhotometricInterpretation, photometricInterpretation).bad()
        || photometricInterpretation == nullptr)
    {
        return luaL_error(L, "get photometricinterpretation error");
    }
    bool isMono = ((STRCOMPARE_NOCASE(photometricInterpretation, "MONOCHROME1") == 0)
        || (STRCOMPARE_NOCASE(photometricInterpretation, "MONOCHROME2") == 0));
    bool isPalette = (STRCOMPARE_NOCASE(photometricInterpretation, "PALETTE COLOR") == 0);

    if (dset->findAndGetElement(DCM_PixelData, element).bad())
    {
        return luaL_error(L, "get pixel data error");
    }

    DcmPixelData* pix = dynamic_cast<DcmPixelData*>(element);
    if (!pix)
    {
        return luaL_error(L, "get pixel data error");
    }

    // remove possible compressed data
    pix->removeAllButCurrentRepresentations();

    Uint8* data = NULL;
    if (pix->getUint8Array(data).bad() || data == nullptr)
    {
        return luaL_error(L, "get pixel data error");
    }

    Uint32 delta = planarConfiguration == 0 ? 1 : rows * cols;
    Uint32 pixsize = planarConfiguration == 0 ? samplePerPixel : 1;

    for (int f = 0; f < numOfFrames; ++f)
    {
        Uint8* frameData = data + f * rows * cols * samplePerPixel;

        for (size_t i = 0; i < rects.size(); ++i)
        {
            if (isPalette)
            {
                return luaL_error(L, "maskRects: Palette Image not supported");
            }
            else if (isMono)
            {
                if (bitsAllocated <= 8)
                {
                    Uint8 color = 0;
                    fillRectMono<Uint8>(frameData, cols, rects[i].x, rects[i].y, rects[i].w, rects[i].h, pixsize, color);
                }
                else if (bitsAllocated <= 16)
                {
                    Uint16 color = 0;
                    fillRectMono<Uint16>(reinterpret_cast<Uint16*>(frameData),
                        cols,
                        rects[i].x,
                        rects[i].y,
                        rects[i].w,
                        rects[i].h,
                        pixsize,
                        color);
                }
            }
            else
            {
                if (samplePerPixel <= 8)
                {
                    Uint8 color1 = 0, color2 = 0, color3 = 0;
                    fillRect<Uint8>(frameData,
                        cols,
                        rects[i].x,
                        rects[i].y,
                        rects[i].w,
                        rects[i].h,
                        delta,
                        pixsize,
                        color1,
                        color2,
                        color3);
                }
                else if (samplePerPixel <= 16)
                {
                    Uint16 color1 = 0, color2 = 0, color3 = 0;
                    fillRect<Uint16>(reinterpret_cast<Uint16*>(frameData),
                        cols,
                        rects[i].x,
                        rects[i].y,
                        rects[i].w,
                        rects[i].h,
                        delta,
                        pixsize,
                        color1,
                        color2,
                        color3);
                }
            }
        }
    }

    // restore encoding if needed
    if (cur_xfer.isPixelDataCompressed())
    {
        if (dset->chooseRepresentation(cur_xfer.getXfer(), NULL).bad())
        {
            return luaL_error(L, "encode error");
        }

        // remove all previouc representation to preven error with YBR_RCT
        dset->removeAllButCurrentRepresentations();
    }

    lua_pushboolean(L, 1);
    return 1;
}

static int Dicom_fillRectAvgColor(lua_State* L)
{
    int argc = lua_gettop(L);

    somi::lua::DicomContainer* mo = checkDicom(L, 1);
    if (mo == NULL)
    {
        return luaL_error(L, "invalid dicom argument");
    }
    if (mo->object() == nullptr)
        return luaL_error(L, "read only dicom object");

    if (argc < 5)
    {
        return luaL_error(L, "invalid argument");
    }

    Uint16 rows = 0;
    Uint16 cols = 0;
    lua_Integer x1 = luaL_checkinteger(L, 2);
    lua_Integer y1 = luaL_checkinteger(L, 3);
    lua_Integer x2 = luaL_checkinteger(L, 4) + x1;
    lua_Integer y2 = luaL_checkinteger(L, 5) + y1;

    DcmDataset* dset = mo->object()->getDset();
    if (dset == NULL)
    {
        return luaL_error(L, "get dataset error");
    }

    if (dset->findAndGetUint16(DCM_Rows, rows).bad())
    {
        return luaL_error(L, "get rows error");
    }

    if (dset->findAndGetUint16(DCM_Columns, cols).bad())
    {
        return luaL_error(L, "get cols error");
    }

    int x = std::max(int{ 0 }, static_cast<int>(x1));
    int y = std::max(int{ 0 }, static_cast<int>(y1));
    int w = std::min(static_cast<int>(x2), static_cast<int>(cols)) - x;
    int h = std::min(static_cast<int>(y2), static_cast<int>(rows)) - y;

    if (x >= cols || y >= rows || w <= 0 || h <= 0)
    {
        lua_pushboolean(L, 1);
        return 1;
    }

    lua_Integer frame = -1;
    if (argc > 5)
    {
        frame = luaL_checkinteger(L, 6);
        if (frame < 0)
            return luaL_error(L, "negative frame number");
    }


    DcmXfer cur_xfer(dset->getCurrentXfer());
    // check if we have compressed data
    if (cur_xfer.isPixelDataCompressed())
    {
        /* make sure that pixel data is loaded before output file is created */
        if (dset->loadAllDataIntoMemory().bad())
        {
            return luaL_error(L, "load all data error ");
        }

        // decompress
        if (dset->chooseRepresentation(EXS_LittleEndianExplicit, NULL).bad())
        {
            return luaL_error(L, "decode error");
        }
    }

    DcmElement* element = NULL;
    Uint16 samplePerPixel = 0;
    Uint16 planarConfiguration = 0;
    Uint16 bitsAllocated = 0;

    if (dset->findAndGetUint16(DCM_SamplesPerPixel, samplePerPixel).bad())
    {
        return luaL_error(L, "get sampleperpixel error");
    }

    if (dset->findAndGetUint16(DCM_BitsAllocated, bitsAllocated).bad())
    {
        return luaL_error(L, "get bitsallocated error");
    }
    if (dset->findAndGetUint16(DCM_PlanarConfiguration, planarConfiguration).bad())
    {
        // return luaL_error(L, "get planarconfiguration error");
    }

    const char* photometricInterpretation;
    if (dset->findAndGetString(DCM_PhotometricInterpretation, photometricInterpretation).bad()
        || photometricInterpretation == nullptr)
    {
        return luaL_error(L, "get photometricinterpretation error");
    }
    bool isMono = ((STRCOMPARE_NOCASE(photometricInterpretation, "MONOCHROME1") == 0)
        || (STRCOMPARE_NOCASE(photometricInterpretation, "MONOCHROME2") == 0));
    bool isPalette = (STRCOMPARE_NOCASE(photometricInterpretation, "PALETTE COLOR") == 0);

    if (dset->findAndGetElement(DCM_PixelData, element).bad())
    {
        return luaL_error(L, "get pixel data error");
    }

    long int numOfFrames = 0;
    if (dset->findAndGetLongInt(DCM_NumberOfFrames, numOfFrames).bad())
    {
        numOfFrames = 1;
    }

    DcmPixelData* pix = dynamic_cast<DcmPixelData*>(element);
    if (!pix)
    {
        return luaL_error(L, "get pixel data error");
    }

    // remove possible compressed data
    pix->removeAllButCurrentRepresentations();

    Uint8* data = NULL;
    if (pix->getUint8Array(data).bad() || data == nullptr)
    {
        return luaL_error(L, "get pixel data error");
    }

    Uint32 delta = planarConfiguration == 0 ? 1 : rows * cols;
    Uint32 pixsize = planarConfiguration == 0 ? samplePerPixel : 1;

    int startFrame = (frame == -1) ? 1 : static_cast<int>(frame);
    int endFrame
        = (frame == -1) ? static_cast<int>(numOfFrames) : std::min(static_cast<int>(numOfFrames), static_cast<int>(frame));

    for (int f = startFrame - 1; f < endFrame; ++f)
    {
        Uint8* frameData = data + f * rows * cols * samplePerPixel;
        if (isPalette)
        {
            return luaL_error(L, "fillRectAvgColor: Palette Image not supported");
        }
        else if (isMono)
        {
            if (bitsAllocated <= 8)
            {
                Uint8 color = 0;
                calcRectAvgColorMono<Uint8>(frameData, cols, x, y, w, h, pixsize, color);
                fillRectMono<Uint8>(frameData, cols, x, y, w, h, pixsize, color);
            }
            else if (bitsAllocated <= 16)
            {
                Uint16 color = 0;
                calcRectAvgColorMono<Uint16>(reinterpret_cast<Uint16*>(frameData), cols, x, y, w, h, pixsize, color);
                fillRectMono<Uint16>(reinterpret_cast<Uint16*>(frameData), cols, x, y, w, h, pixsize, color);
            }
        }
        else
        {
            if (samplePerPixel <= 8)
            {
                Uint8 color1, color2, color3;
                calcRectAvgColor<Uint8>(frameData, cols, x, y, w, h, delta, pixsize, color1, color2, color3);
                fillRect<Uint8>(frameData, cols, x, y, w, h, delta, pixsize, color1, color2, color3);
            }
            else if (samplePerPixel <= 16)
            {
                Uint16 color1, color2, color3;
                calcRectAvgColor<Uint16>(
                    reinterpret_cast<Uint16*>(frameData), cols, x, y, w, h, delta, pixsize, color1, color2, color3);
                fillRect<Uint16>(
                    reinterpret_cast<Uint16*>(frameData), cols, x, y, w, h, delta, pixsize, color1, color2, color3);
            }
        }
    }

    // restore encoding if needed
    if (cur_xfer.isPixelDataCompressed())
    {
        if (dset->chooseRepresentation(cur_xfer.getXfer(), NULL).bad())
        {
            return luaL_error(L, "encode error");
        }

        // remove all previouc representation to preven error with YBR_RCT
        dset->removeAllButCurrentRepresentations();
    }

    lua_pushboolean(L, 1);
    return 1;
}

static int Dicom_pixelateRect(lua_State* L)
{
    int argc = lua_gettop(L);

    somi::lua::DicomContainer* mo = checkDicom(L, 1);
    if (mo == NULL)
    {
        return luaL_error(L, "invalid dicom argument");
    }
    if (mo->object() == nullptr)
        return luaL_error(L, "read only dicom object");

    if (argc < 5)
    {
        return luaL_error(L, "invalid argument");
    }

    int x = static_cast<int>(luaL_checkinteger(L, 2));
    int y = static_cast<int>(luaL_checkinteger(L, 3));
    int w = static_cast<int>(luaL_checkinteger(L, 4));
    int h = static_cast<int>(luaL_checkinteger(L, 5));

    int frame = -1;
    if (argc > 6)
    {
        frame = static_cast<int>(luaL_checkinteger(L, 7));
        if (frame < 0)
            return luaL_error(L, "negative frame number");
    }

    DcmDataset* dset = mo->object()->getDset();
    if (dset == NULL)
    {
        return luaL_error(L, "get dataset error");
    }

    DcmXfer cur_xfer(dset->getCurrentXfer());
    // check if we have compressed data
    if (cur_xfer.isPixelDataCompressed())
    {
        /* make sure that pixel data is loaded before output file is created */
        if (dset->loadAllDataIntoMemory().bad())
        {
            return luaL_error(L, "load all data error ");
        }

        // decompress
        if (dset->chooseRepresentation(EXS_LittleEndianExplicit, NULL).bad())
        {
            return luaL_error(L, "decode error");
        }
    }

    DcmElement* element = NULL;
    Uint16 rows = 0;
    Uint16 cols = 0;
    Uint16 samplePerPixel = 0;
    Uint16 bitsAllocated = 0;

    if (dset->findAndGetUint16(DCM_Rows, rows).bad())
    {
        return luaL_error(L, "get rows error");
    }

    if (dset->findAndGetUint16(DCM_Columns, cols).bad())
    {
        return luaL_error(L, "get cols error");
    }

    if (dset->findAndGetUint16(DCM_Rows, rows).bad())
    {
        return luaL_error(L, "get rows error");
    }

    if (dset->findAndGetUint16(DCM_SamplesPerPixel, samplePerPixel).bad())
    {
        return luaL_error(L, "get samplePerPixel error");
    }

    if (dset->findAndGetUint16(DCM_BitsAllocated, bitsAllocated).bad())
    {
        return luaL_error(L, "get bitsallocated error");
    }

    Uint16 planarConfiguration = 0;
    if (dset->findAndGetUint16(DCM_PlanarConfiguration, planarConfiguration).bad())
    {
        planarConfiguration = 0;
    }

    const char* photometricInterpretation;
    if (dset->findAndGetString(DCM_PhotometricInterpretation, photometricInterpretation).bad()
        || photometricInterpretation == nullptr)
    {
        return luaL_error(L, "get photometricinterpretation error");
    }
    bool isMono = ((STRCOMPARE_NOCASE(photometricInterpretation, "MONOCHROME1") == 0)
        || (STRCOMPARE_NOCASE(photometricInterpretation, "MONOCHROME2") == 0));
    bool isPalette = (STRCOMPARE_NOCASE(photometricInterpretation, "PALETTE COLOR") == 0);

    if (dset->findAndGetElement(DCM_PixelData, element).bad())
    {
        return luaL_error(L, "get pixel data error");
    }

    long int numOfFrames = 0;
    if (dset->findAndGetLongInt(DCM_NumberOfFrames, numOfFrames).bad())
    {
        numOfFrames = 1;
    }
    DcmPixelData* pix = dynamic_cast<DcmPixelData*>(element);
    if (!pix)
    {
        return luaL_error(L, "get pixel data error");
    }
    pix->removeAllButCurrentRepresentations();

    Uint8* data = NULL;
    if (pix->getUint8Array(data).bad() || data == nullptr)
    {
        return luaL_error(L, "memory allocation error");
    }

    Uint32 delta = planarConfiguration == 0 ? 1 : rows * cols;
    Uint32 pixsize = planarConfiguration == 0 ? samplePerPixel : 1;

    int startFrame = (frame == -1) ? 1 : frame;
    int endFrame = (frame == -1) ? static_cast<int>(numOfFrames) : std::min(static_cast<int>(numOfFrames), frame);

    // calc x, y, h and w (in case if it out of image)
    if (x < 0)
    {
        w += x;
        x = 0;
    }
    if (y < 0)
    {
        h += y;
        y = 0;
    }
    h = std::min(h, (rows - y));
    w = std::min(w, (cols - x));

    // auto calc pixel size if it isn't specified in param
    int rectSize = std::max(int{ 10 }, (std::min(w, h) / 5));
    if (argc > 5)
    {
        rectSize = static_cast<int>(luaL_checkinteger(L, 6));
    }

    for (int f = startFrame - 1; f < endFrame; ++f)
    {
        Uint8* frameData = data + (f * rows * cols * samplePerPixel * ((bitsAllocated - 1) / 8 + 1));
        for (int iy = 0; iy <= h / rectSize; ++iy)
        {
            for (int ix = 0; ix <= w / rectSize; ++ix)
            {
                int rectW = std::min(rectSize, w - (ix * rectSize));
                int rectH = std::min(rectSize, h - (iy * rectSize));

                if ((rectW > 0) && (rectH > 0))
                {
                    int rectX = std::max(0, x + ix * rectSize);
                    int rectY = std::max(0, y + iy * rectSize);
                    if (isPalette)
                    {
                        return luaL_error(L, "pixelateRect: Palette Image not supported");
                    }
                    else if (isMono)
                    {
                        if (bitsAllocated <= 8)
                        {
                            Uint8 color = 0;
                            calcRectAvgColorMono<Uint8>(frameData, cols, rectX, rectY, rectW, rectH, pixsize, color);
                            fillRectMono<Uint8>(frameData, cols, rectX, rectY, rectW, rectH, pixsize, color);
                        }
                        else if (bitsAllocated <= 16)
                        {
                            Uint16 color = 0;
                            calcRectAvgColorMono<Uint16>(
                                reinterpret_cast<Uint16*>(frameData), cols, rectX, rectY, rectW, rectH, pixsize, color);
                            fillRectMono<Uint16>(
                                reinterpret_cast<Uint16*>(frameData), cols, rectX, rectY, rectW, rectH, pixsize, color);
                        }
                    }
                    else
                    {
                        if (samplePerPixel <= 8)
                        {
                            Uint8 color1, color2, color3;
                            calcRectAvgColor<Uint8>(
                                frameData, cols, rectX, rectY, rectW, rectH, delta, pixsize, color1, color2, color3);
                            fillRect<Uint8>(
                                frameData, cols, rectX, rectY, rectW, rectH, delta, pixsize, color1, color2, color3);
                        }
                        else if (samplePerPixel <= 16)
                        {
                            Uint16 color1, color2, color3;
                            calcRectAvgColor<Uint16>(reinterpret_cast<Uint16*>(frameData),
                                cols,
                                rectX,
                                rectY,
                                rectW,
                                rectH,
                                delta,
                                pixsize,
                                color1,
                                color2,
                                color3);
                            fillRect<Uint16>(reinterpret_cast<Uint16*>(frameData),
                                cols,
                                rectX,
                                rectY,
                                rectW,
                                rectH,
                                delta,
                                pixsize,
                                color1,
                                color2,
                                color3);
                        }
                    }
                }
            }
        }
    }

    // restore encoding if needed
    if (cur_xfer.isPixelDataCompressed())
    {
        if (dset->chooseRepresentation(cur_xfer.getXfer(), NULL).bad())
        {
            return luaL_error(L, "encode error");
        }

        // remove all previouc representation to preven error with YBR_RCT
        dset->removeAllButCurrentRepresentations();
    }

    lua_pushboolean(L, 1);
    return 1;
}

static int Dicom_decompress(lua_State* L)
{
    somi::lua::DicomContainer* mo = checkDicom(L, 1);
    if (mo->object() == nullptr)
        return luaL_error(L, "read only dicom object");

    DcmDataset* dset = mo->object()->getDset();
    int res = 0;

    if (dset != NULL)
    {
        DcmXfer cur_xfer(dset->getCurrentXfer());
        // check if we have compressed data
        if (cur_xfer.isPixelDataCompressed())
        {
            /* make sure that pixel data is loaded before output file is created */
            if (dset->loadAllDataIntoMemory().bad())
            {
                return luaL_error(L, "load all data error ");
            }

            // decompress
            res = dset->chooseRepresentation(EXS_LittleEndianExplicit, NULL).good();
        }
    }
    else
    {
        return luaL_error(L, "null Dicom Dataset");
    }

    lua_pushboolean(L, res);
    return 1;
}

// dcmOut:convertCharacterSet("ISO_IR 192")
// dcmOut:convertCharacterSet("ISO_IR 100", { transliterate = 1, discardIllegal = 1 })
static int Dicom_convertCharacterSet(lua_State* L)
{
    int argc = lua_gettop(L);

    somi::lua::DicomContainer* mo = checkDicom(L, 1);
    if (mo->object() == nullptr)
        return luaL_error(L, "read only dicom object");

    std::string toCharset = luaL_checkstdstring(L, 2);

    DcmDataset* dset = mo->object()->getDset();
    if (dset == NULL)
    {
        return luaL_error(L, "null Dicom Dataset");
    }

    size_t flags = 0;

    if (argc >= 3)
    {
        if (lua_istable(L, 3))
        {
            int field_type_ = lua_getfield(L, 3, "transliterate");
            switch (field_type_)
            {
                case LUA_TNUMBER:
                case LUA_TSTRING:
                    if (lua_tointeger(L, -1))
                        flags |= DCMTypes::CF_transliterate;
                    break;
                case LUA_TBOOLEAN:
                    if (lua_toboolean(L, -1))
                        flags |= DCMTypes::CF_transliterate;
                    break;
            }
            lua_pop(L, 1);

            field_type_ = lua_getfield(L, 3, "discardIllegal");
            switch (field_type_)
            {
                case LUA_TNUMBER:
                case LUA_TSTRING:
                    if (lua_tointeger(L, -1))
                        flags |= DCMTypes::CF_discardIllegal;
                    break;
                case LUA_TBOOLEAN:
                    if (lua_toboolean(L, -1))
                        flags |= DCMTypes::CF_discardIllegal;
                    break;
            }
            lua_pop(L, 1);
        }
    }

    OFCondition cond = dset->convertCharacterSet(toCharset, flags);

    if (cond.bad())
    {
        lua_pushboolean(L, 0);
        lua_pushstring(L, cond.text());
        return 2;
    }

    lua_pushboolean(L, 1);
    return 1;
}
