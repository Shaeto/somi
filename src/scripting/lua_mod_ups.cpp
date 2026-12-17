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

#include <somi/dcmdb.h>
#include <somi/dataobj.h>
#include <somi/vendor.h>
#include <dcmtk/dcmnet/diutil.h>
#include <somi/scripting/interpreter.h>
#include <assert.h>
#include <dcmtk/dcmdata/dcdatset.h>
#include <dcmtk/dcmdata/dcuid.h>
#include <dcmtk/dcmnet/dimse.h>
#include <dcmtk/ofstd/ofcond.h>
#include <somi/dcmqrdbs.h>
#include <somi/logfactory.h>
#include <somi/net/session.h>
#include <somi/scripting/module.h>
#include <memory>
#include <vector>

#include "lua_mod_ups.h"
#include "lua_mod_dicom.h"
#include "lua_utils.h"
#include "lauxlib.h"
#include "lua.h"

static int UPS_query(lua_State* L);
static int UPS_create(lua_State* L);
static int UPS_update(lua_State* L);
static int UPS_retrieve(lua_State* L);
static int UPS_delete(lua_State* L);

namespace somi
{

namespace lua
{

const char* ModuleUPS::CLASS_TYPE = VENDOR_SPECIFIC_LUA_NAMESPACE ".UPS";

ModuleUPS::ModuleUPS()
{
    m_class_methods = { { "query", UPS_query },
        { "create", UPS_create },
        { "update", UPS_update },
        { "retrieve", UPS_retrieve },
        { "delete", UPS_delete } };
}

std::vector<std::string> ModuleUPS::names() const
{
    return { VENDOR_SPECIFIC_LUA_NAMESPACE ".UPS" };
}

}
}

// Unified Procedure Step (Worklist)

/**
 * @brief NS.UPS.query(storage, dicom)
 * @param storage - string, name of somi router storage
 * @param dicom   - instance of NS.Dicom, template data for searching
 * @return table of UPS objects or nil plus an error message as a second result
 *
 * This function search UPS objects by specified template
 */
static int UPS_query(lua_State* L)
{
    std::string storage = luaL_checkstdstring(L, 1);
    const somi::lua::DicomContainer* request = somi::lua::ModuleDicom::get_object(L, 2);
    if (request == nullptr)
        return luaL_error(L, "Invalid DICOM object");

    DcmDataset* requestIdentifiers = request->cobject()->getDset();
    if (!requestIdentifiers)
    {
        return luaL_argerror(L, 2, "Dicom dataset object is required");
    }

    SomiDcmDb db(storage);
    somi::lua::Interpreter* inter = somi::lua::Module::interpreter(L);
    if (inter && inter->logger())
        inter->logger()->chainLog(&db);

    somi::net::DicomSession session;
    if (!db.open(session))
    {
        lua_pushnil(L);
        lua_pushfstring(L, "Failed to open database, storage [%s]", storage.c_str());
        return 2;
    }

    // Use workaround -- set status as PENDING right here. Because startUPSWorklistRequest will
    // NOT change status in case if all ok. I think it can be mistake but it uses in other code and looks
    // it can be legacy
    DcmQueryRetrieveDatabaseStatus dbStatus(STATUS_FIND_Pending_MatchesAreContinuing);
    unsigned int result_limit = 100;
    OFCondition dbcond
        = db.startUPSWorklistRequest(UID_UnifiedProcedureStepPullSOPClass, *requestIdentifiers, &dbStatus, result_limit);

    if (dbcond.bad())
    {
        lua_pushnil(L);
        lua_pushfstring(L, "Failed to query UPS database (%s) (%s)", DU_cfindStatusString(dbStatus.status()), dbcond.text());
        return 2;
    }

    std::vector<std::unique_ptr<somi::data::object>> recs;
    while (DICOM_PENDING_STATUS(dbStatus.status()))
    {
        DcmDataset* responseIdentifiers = nullptr;
        dbcond = db.nextUPSWorklistResponse(&responseIdentifiers, &dbStatus);

        if (dbcond.bad())
        {
            lua_pushnil(L);
            lua_pushfstring(L, "Failed to fetch UPS record (%s) (%s)", DU_cfindStatusString(dbStatus.status()), dbcond.text());
            // Think that if condition is bad so responseIdentifiers is nullptr too and we HAVE NOT to delete it
            assert(responseIdentifiers == nullptr);
            return 2;
        }

        // nextUPSWorklistResponse at the ending return SUCCESS status and nullpt in responseIdentifiers, so just check it
        if (responseIdentifiers)
        {
            // we are responsible for responseIdentifiers, so, we can move it
            recs.push_back(std::make_unique<somi::data::object>(responseIdentifiers, nullptr, nullptr, true));
        }
    }

    // create table
    lua_createtable(L, static_cast<int>(recs.size()), 0);

    int idx = 1;
    // fill table
    for (auto& mo : recs)
    {
        somi::lua::ModuleDicom::put_object(L, new somi::lua::DicomContainer(mo.release(), true));
        lua_rawseti(L, -2, idx++);
    }

    return 1;
}

/**
 * @brief NS.UPS.create(storage, uid, dicom)
 * @param storage - string, name of somi router storage
 * @param uid     - string, SOP Instance UID for UPS
 * @param dicom   - instance of NS.Dicom
 * @return true or nil plus an error message as a second result
 *
 * This function create new UPS object
 */
static int UPS_create(lua_State* L)
{
    std::string storage = luaL_checkstdstring(L, 1);
    std::string uid = luaL_checkstdstring(L, 2);
    const somi::lua::DicomContainer* mo = somi::lua::ModuleDicom::get_object(L, 3);
    if (mo == nullptr)
        return luaL_error(L, "Invalid DICOM object");
    DcmDataset* dset = mo->cobject()->getDset();
    if (dset == nullptr)
    {
        return luaL_argerror(L, 3, "Dicom dataset object is required");
    }

    SomiDcmDb db(storage);
    somi::net::DicomSession session;

    somi::lua::Interpreter* inter = somi::lua::Module::interpreter(L);

    if (inter && inter->logger())
        inter->logger()->chainLog(&db);

    if (!db.open(session))
    {
        lua_pushnil(L);
        lua_pushfstring(L, "Failed to open database, storage [%s]", storage.c_str());
        return 2;
    }

    OFCondition dbcond = db.upsCreateRequest(uid, *dset);
    if (dbcond.bad())
    {
        lua_pushnil(L);
        lua_pushfstring(L, "Failed to create UPS record (%s)", dbcond.text());
        return 2;
    }

    lua_pushboolean(L, 1);

    return 1;
}

/**
 * @brief NS.UPS.update(storage, uid, dicom)
 * @param storage - string, name of somi router storage
 * @param uid     - string, SOP Instance UID for UPS
 * @param dicom   - instance of NS.Dicom
 * @return true or nil plus an error message as a second result
 *
 * This function update UPS
 */
static int UPS_update(lua_State* L)
{
    std::string storage = luaL_checkstdstring(L, 1);
    std::string uid = luaL_checkstdstring(L, 2);
    const somi::lua::DicomContainer* mo = somi::lua::ModuleDicom::get_object(L, 3);
    if (mo == nullptr)
        return luaL_error(L, "Invalid DICOM object");
    DcmDataset* dset = mo->cobject()->getDset();
    if (dset == nullptr)
    {
        return luaL_argerror(L, 3, "Dicom dataset object is required");
    }

    SomiDcmDb db(storage);
    somi::net::DicomSession session;

    somi::lua::Interpreter* inter = somi::lua::Module::interpreter(L);

    if (inter && inter->logger())
        inter->logger()->chainLog(&db);

    if (!db.open(session))
    {
        lua_pushnil(L);
        lua_pushfstring(L, "Failed to open database, storage [%s]", storage.c_str());
        return 2;
    }

    OFCondition dbcond = db.upsUpdateRequest(uid, *dset);
    if (dbcond.bad())
    {
        lua_pushnil(L);
        lua_pushfstring(L, "Failed to update UPS record (%s)", dbcond.text());
        return 2;
    }

    lua_pushboolean(L, 1);

    return 1;
}

/**
 * @brief NS.UPS.retrieve(storage, uid, dicom)
 * @param storage - string, name of somi router storage
 * @param uid     - string, SOP Instance UID for UPS
 * @return dicom dataset or nil plus an error message as a second result
 *
 * This function retrieve UPS object
 */
static int UPS_retrieve(lua_State* L)
{
    std::string storage = luaL_checkstdstring(L, 1);
    std::string uid = luaL_checkstdstring(L, 2);

    SomiDcmDb db(storage);
    somi::net::DicomSession session;

    somi::lua::Interpreter* inter = somi::lua::Module::interpreter(L);

    if (inter && inter->logger())
        inter->logger()->chainLog(&db);

    if (!db.open(session))
    {
        lua_pushnil(L);
        lua_pushfstring(L, "Failed to open database, storage [%s]", storage.c_str());
        return 2;
    }

    auto mo = std::make_unique<somi::data::object>(new DcmDataset, nullptr, nullptr, true);
    OFCondition dbcond = db.upsRetrieveRequest(uid, *mo->getDset());
    if (dbcond.bad())
    {
        lua_pushnil(L);
        lua_pushfstring(L, "Failed to retrieve UPS record (%s)", dbcond.text());
        return 2;
    }

    somi::lua::ModuleDicom::put_object(L, new somi::lua::DicomContainer(mo.release(), true));

    return 1;
}

/**
 * @brief NS.UPS.delete(storage, uid)
 * @param storage - string, name of somi router storage
 * @param uid     - string, SOP Instance UID for UPS
 * @return true or nil plus an error message as a second result
 *
 * This function delete UPS object
 */
static int UPS_delete(lua_State* L)
{
    std::string storage = luaL_checkstdstring(L, 1);
    std::string uid = luaL_checkstdstring(L, 2);

    SomiDcmDb db(storage);
    somi::lua::Interpreter* inter = somi::lua::Module::interpreter(L);
    if (inter && inter->logger())
        inter->logger()->chainLog(&db);

    somi::net::DicomSession session;
    if (!db.open(session))
    {
        lua_pushnil(L);
        lua_pushfstring(L, "Failed to open database, storage [%s]", storage.c_str());
        return 2;
    }

    OFCondition dbcond = db.upsDeleteRequest(uid);
    if (dbcond.bad())
    {
        lua_pushnil(L);
        lua_pushfstring(L, "Failed to delete UPS record (%s)", dbcond.text());
        return 2;
    }

    lua_pushboolean(L, 1);

    return 1;
}
