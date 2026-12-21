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

#include <somi/globals.h>
#include <somi/utils/strutil.h>
#include <somi/aes.h>
#include <somi/remoteaes.h>
#include <somi/storages.h>
#include <dcmtk/ofstd/ofdatime.h>
#include <somi/net/address.h>
#include <somi/scripting/module.h>
#include <somi/storagebase.h>
#include <somi/vendor.h>
#include <functional>
#include <memory>
#include <vector>

#include "lua_mod_dcm_queue.h"
#include "lua_utils.h"
#include "lauxlib.h"
#include "lua.h"

static int DicomQueue_send(lua_State* L);
static int DicomQueue_sendstatus(lua_State* L);
static int DicomQueue_new(lua_State* L);
static int DicomQueue_gc(lua_State* L);

// dicom network scripting
namespace somi
{

namespace lua
{

const char* ModuleDicomQueue::CLASS_TYPE = VENDOR_SPECIFIC_LUA_NAMESPACE ".Dicom.Queue";

ModuleDicomQueue::ModuleDicomQueue()
{
    m_meta_methods = { { "send", DicomQueue_send }, { "sendstatus", DicomQueue_sendstatus }, { "__gc", DicomQueue_gc } };

    m_class_methods = { { "new", DicomQueue_new } };
}

std::vector<std::string> ModuleDicomQueue::names() const
{
    return { VENDOR_SPECIFIC_LUA_NAMESPACE ".Dicom.Queue" };
}

}
}

class SomiDicomQueueContainer
{
public:
    SomiDicomQueueContainer()
    {
    }

    bool send(std::string storageName, std::string callStudyUID, somi::net::Address calledAddress)
    {
        // check if we have correct credentials
        if (storageName.length() == 0)
        {
            m_lastErrStr = "Invalid storageName parameter (empty)";
            return false;
        }

        if (callStudyUID.length() == 0)
        {
            m_lastErrStr = "Invalid StudyUID parameter (empty)";
            return false;
        }

        if (calledAddress.path().defined())
        {
            m_lastErrStr = "Invalid called AE title parameter (empty)";
            return false;
        }

        std::string sRemoteUID;

        if (!getAES()->getRemoteAEManager()->findEntry(SomiAeRemoteManager::MatchType::kAnySchemaSameAE_HostOrPort,
                calledAddress,
                [&sRemoteUID, &calledAddress](const auto&, const auto& entry)
                {
                    sRemoteUID = entry.uid;
                    calledAddress = entry.address;
                }))
        {
            somi::strutil::format(m_lastErrStr, 1024, "Unable to find remote device '%s'", calledAddress.toString().c_str());
            return false;
        }

        auto storage = getStorageManager()->getStorageByName(storageName);

        if (!storage)
        {
            somi::strutil::format(m_lastErrStr, 1024, "Invalid storage :  %s", storageName.c_str());
            return false;
        }

        bool bRet = false;
        SomiStorageStudy* study = storage->getStudy(callStudyUID, true);
        if (!study)
        {
            somi::strutil::format(
                m_lastErrStr, 1024, "Couldn't open study %s in storage: %s", callStudyUID.c_str(), storageName.c_str());
        }
        else
        {
            SomiStorageItemLocker study_lock(study, true, true, true);
            // create loguid
            OFDateTime dateTime;
            std::string logUid;
            dateTime.setCurrentDateTime();
            dateTime.getISOFormattedDateTime(logUid, true, true, true, true, true);
            bRet = study->sendStudy("log " + logUid, sRemoteUID, calledAddress, 0);
            if (!bRet)
            {
                somi::strutil::format(m_lastErrStr, 1024, "Couldn't sendStudy to %s", calledAddress.toString().c_str());
            }
        }
        return bRet;
    }

    bool sendstatus(std::string storageName, std::string callStudyUID, somi::net::Address calledAddress, std::string& sStatus)
    {
        // check if we have correct credentials
        if (storageName.length() == 0)
        {
            m_lastErrStr = "Invalid storageName parameter (empty)";
            return false;
        }

        if (callStudyUID.length() == 0)
        {
            m_lastErrStr = "Invalid StudyUID parameter (empty)";
            return false;
        }

        if (!calledAddress.path().defined())
        {
            m_lastErrStr = "Invalid called AE title parameter (empty)";
            return false;
        }

        std::string sRemoteUID;

        if (!getAES()->getRemoteAEManager()->findEntry(SomiAeRemoteManager::MatchType::kAnySchemaSameAE_HostOrPort,
                calledAddress,
                [&sRemoteUID, &calledAddress](const auto&, const auto& entry)
                {
                    sRemoteUID = entry.uid;
                    calledAddress = entry.address;
                }))
        {
            somi::strutil::format(m_lastErrStr, 1024, "Unable to find remote device '%s'", calledAddress.toString().c_str());
            return false;
        }

        auto storage = getStorageManager()->getStorageByName(storageName);

        if (!storage)
        {
            somi::strutil::format(m_lastErrStr, 1024, "Invalid storage :  %s", storageName.c_str());
            return false;
        }

        bool bRet = false;
        SomiStorageStudy* study = storage->getStudy(callStudyUID, false);
        if (!study)
        {
            somi::strutil::format(
                m_lastErrStr, 1024, "Couldn't open study %s in storage: %s", callStudyUID.c_str(), storageName.c_str());
        }
        else
        {
            SomiStorageItemLocker study_lock(study, false, false, true);
            bRet = study->getSendStatus(calledAddress, sStatus);
        }
        return bRet;
    }

    void close()
    {
    }

    ~SomiDicomQueueContainer()
    {
    }

    const std::string& getLastErrorStr() const
    {
        return m_lastErrStr;
    }

private:
    std::string m_lastErrStr;
};

static SomiDicomQueueContainer* checkDicomQueue(lua_State* L, int index)
{
    SomiDicomQueueContainer** pi;
    luaL_checktype(L, index, LUA_TUSERDATA);
    pi = reinterpret_cast<SomiDicomQueueContainer**>(luaL_checkudata(L, index, somi::lua::ModuleDicomQueue::CLASS_TYPE));
    if (pi == nullptr || *pi == nullptr)
    {
        luaL_error(L,
            "bad argument (USERDATA(%s) expected, got %s)",
            somi::lua::ModuleDicomQueue::CLASS_TYPE,
            luaL_typename(L, index));
        return nullptr;
    }
    return *pi;
}

// params
// NS.Queue.send(<storage name>, <study uid>, <ae title>, <port number>)
// NS.Queue.send(<storage name>, <study uid>, <ae title>, <host name>, <port number>)
static int DicomQueue_send(lua_State* L)
{
    int argc = lua_gettop(L);
    SomiDicomQueueContainer* qc = checkDicomQueue(L, 1);
    std::string sRes;
    std::string storageName = luaL_checkstdstring(L, 2);
    std::string callStudyUID = luaL_checkstdstring(L, 3);
    std::string calledAET = luaL_checkstdstring(L, 4);

    bool bRes = false;

    if (callStudyUID.length() && calledAET.length() && argc >= 5)
    {
        std::string host;
        std::string port;

        if (argc == 5)
        {
            port = luaL_checkstdstring(L, 5);
        }
        else
        {
            host = luaL_checkstdstring(L, 5);
            port = luaL_checkstdstring(L, 6);
        }

        bRes = qc->send(storageName, callStudyUID, somi::net::Address(somi::net::Scheme::Type::any, calledAET, host, port));
        if (!bRes)
        {
            sRes = qc->getLastErrorStr().c_str();
        }
    }
    else
    {
        sRes = "Invalid parameters";
    }

    lua_pushboolean(L, bRes);
    lua_pushlstring(L, sRes.c_str(), sRes.length());
    return 2;  // 2 values
}

// params
// NS.Queue.sendstatus(<storage name>, <study uid>, <ae title>, <port number>)
// NS.Queue.sendstatus(<storage name>, <study uid>, <ae title>, <host name>, <port number>)
static int DicomQueue_sendstatus(lua_State* L)
{
    int argc = lua_gettop(L);
    SomiDicomQueueContainer* qc = checkDicomQueue(L, 1);
    std::string sRes;

    std::string storageName = luaL_checkstdstring(L, 2);
    std::string callStudyUID = luaL_checkstdstring(L, 3);
    std::string calledAET = luaL_checkstdstring(L, 4);

    bool bRes = false;

    if (callStudyUID.length() && calledAET.length() && argc >= 5)
    {
        std::string host;
        std::string port;

        if (argc == 5)
        {
            port = luaL_checkstdstring(L, 5);
        }
        else
        {
            host = luaL_checkstdstring(L, 5);
            port = luaL_checkstdstring(L, 6);
        }

        std::string sStatus;
        bRes = qc->sendstatus(
            storageName, callStudyUID, somi::net::Address(somi::net::Scheme::Type::any, calledAET, host, port), sStatus);
        if (!bRes)
        {
            sRes = qc->getLastErrorStr();
        }
        else
        {
            sRes = sStatus;
        }
    }
    else
    {
        sRes = "Invalid parameters";
    }

    lua_pushboolean(L, bRes);
    lua_pushlstring(L, sRes.c_str(), sRes.length());
    return 2;  // 2 values
}

static SomiDicomQueueContainer** pushDicomQueue(lua_State* L, SomiDicomQueueContainer* di)
{
    SomiDicomQueueContainer** pi
        = reinterpret_cast<SomiDicomQueueContainer**>(lua_newuserdata(L, sizeof(SomiDicomQueueContainer*)));
    *pi = di;
    luaL_getmetatable(L, somi::lua::ModuleDicomQueue::CLASS_TYPE);
    lua_setmetatable(L, -2);

    return pi;
}

static int DicomQueue_new(lua_State* L)
{
    int argc = lua_gettop(L);

    switch (argc)
    {
        case 0:
            pushDicomQueue(L, new SomiDicomQueueContainer());
            break;
        default:
            luaL_error(L, "wrong number of arguments %d", argc);
    }

    return 1;
}

static int DicomQueue_gc(lua_State* L)
{
    SomiDicomQueueContainer* di = checkDicomQueue(L, 1);

    if (di)
        delete di;

    return 0;
}
