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

#include <somi/logfactory.h>
#include <somi/scripting/interpreter.h>
#include <somi/scripting/context.h>
#include <somi/globals.h>
#include <somi/dataobj.h>
#include <somi/aes.h>
#include <somi/remoteaes.h>
#include <somi/dicom/scu.h>
#include <dcmtk/dcmnet/diutil.h>
#include <dcmtk/dcmdata/dcdeftag.h>
#include <dcmtk/dcmdata/dcdatutl.h>
#include <dcmtk/config/osconfig.h>
#include <dcmtk/dcmdata/dcdatset.h>
#include <dcmtk/dcmdata/dcobject.h>
#include <dcmtk/dcmdata/dctypes.h>
#include <dcmtk/dcmdata/dcuid.h>
#include <dcmtk/dcmdata/dcxfer.h>
#include <dcmtk/dcmnet/assoc.h>
#include <dcmtk/dcmnet/cond.h>
#include <dcmtk/dcmnet/dimse.h>
#include <dcmtk/ofstd/ofcond.h>
#include <string.h>
#include <somi/net/address.h>
#include <somi/scripting/module.h>
#include <somi/vendor.h>
#include <list>
#include <memory>
#include <sstream>
#include <string_view>
#include <vector>

#include "lua_mod_dcm_network.h"
#include "lua_mod_dicom.h"
#include "lua_utils.h"
#include "lauxlib.h"
#include "lua.h"

class SomiDicomNetworkContainer;

// static SomiDicomNetworkContainer* toDicomNetwork(lua_State* L, int index);
static SomiDicomNetworkContainer* checkDicomNetwork(lua_State* L, int index);
static SomiDicomNetworkContainer** pushDicomNetwork(lua_State* L, SomiDicomNetworkContainer* di);
static int DicomNetwork_new(lua_State* L);
static int DicomNetwork_open(lua_State* L);
static int DicomNetwork_open_new(lua_State* L);
static int DicomNetwork_echo(lua_State* L);
static int DicomNetwork_find(lua_State* L);
static int DicomNetwork_store(lua_State* L);
static int DicomNetwork_createMPPS(lua_State* L);
static int DicomNetwork_updateMPPS(lua_State* L);
static int DicomNetwork_nreportRQ(lua_State* L);
static int DicomNetwork_addReqContext(lua_State* L);
static int DicomNetwork_findReqContext(lua_State* L);
static int DicomNetwork_findNegContext(lua_State* L);
static int DicomNetwork_request(lua_State* L);
static int DicomNetwork_release(lua_State* L);
static int DicomNetwork_gc(lua_State* L);
static int DicomNetwork_tostring(lua_State* L);

static int DicomNetwork_parseAddress(lua_State* L);
static int DicomNetwork_resolveAddress(lua_State* L);

#ifdef HAVE_PROTOTYPE_STRCASECMP
#define STRCOMPARE_NOCASE strcasecmp
#elif defined(HAVE_PROTOTYPE__STRICMP)
#define STRCOMPARE_NOCASE _stricmp
#else
#define STRCOMPARE_NOCASE strcmp
#endif

// dicom network scripting
namespace somi
{

namespace lua
{

const char* ModuleDicomNetwork::CLASS_TYPE = VENDOR_SPECIFIC_LUA_NAMESPACE ".Network";

ModuleDicomNetwork::ModuleDicomNetwork()
{
    m_meta_methods = { { "open", DicomNetwork_open },
        { "echo", DicomNetwork_echo },
        { "find", DicomNetwork_find },
        { "store", DicomNetwork_store },
        { "createMPPS", DicomNetwork_createMPPS },
        { "updateMPPS", DicomNetwork_updateMPPS },
        { "addReqContext", DicomNetwork_addReqContext },
        { "findReqContext", DicomNetwork_findReqContext },
        { "findNegContext", DicomNetwork_findNegContext },
        { "nreportRQ", DicomNetwork_nreportRQ },
        { "request", DicomNetwork_request },
        { "release", DicomNetwork_release },
        { "__gc", DicomNetwork_gc },
        { "__tostring", DicomNetwork_tostring } };

    m_class_methods = { { "new", DicomNetwork_new },
        { "open", DicomNetwork_open_new },
        { "parseAddress", DicomNetwork_parseAddress },
        { "resolveAddress", DicomNetwork_resolveAddress } };
}

std::vector<std::string> ModuleDicomNetwork::names() const
{
    return { VENDOR_SPECIFIC_LUA_NAMESPACE ".Network" };
}

}
}

class SomiDcmFindSCUScriptCallback : public SomiDcmFindSCUCallback, public SomiLogger
{
public:
    SomiDcmFindSCUScriptCallback(std::vector<std::unique_ptr<DcmDataset>>& outlist, unsigned int cancelAfterNResponses)
    : cancelAfterNResponses_(cancelAfterNResponses)
    , m_outlist(outlist)
    {
        addLogMetainfo("", "NET");
    }

    /// destructor
    ~SomiDcmFindSCUScriptCallback() override
    {
    }

    void callback(
        T_DIMSE_C_FindRQ* request, int responseCount, T_DIMSE_C_FindRSP* rsp, DcmDataset* responseIdentifiers) override
    {
        /* dump delimiter */
        _somiLOG_INFO("---------------------------");

        /* dump response number */
        _somiVLOG_WARN("Find Response: %d (%s)", responseCount, DU_cfindStatusString(rsp->DimseStatus));

        if (responseIdentifiers)
        {
            /* dump data set which was received */
            std::stringstream stream;
            stream << DcmObject::PrintHelper(*responseIdentifiers);
            _somiLOG_WARN(stream.str());

            const char* qrLevel = NULL;

            if (responseIdentifiers->findAndGetString(DCM_QueryRetrieveLevel, qrLevel).bad() || qrLevel == NULL
                || !strlen(qrLevel))
            {
                // qrLevel = "STUDY";
            }
            if (cancelAfterNResponses_ == 0 || responseCount <= static_cast<int>(cancelAfterNResponses_))
                m_outlist.push_back(std::make_unique<DcmDataset>(*responseIdentifiers));
        }
        /* should we send a cancel back ?? */
        if (cancelAfterNResponses_ > 0)
        {
            if (static_cast<int>(cancelAfterNResponses_) == responseCount)
            {
                _somiVLOG_INFO("Sending Cancel Request, MsgID: %d, PresID: %d", request->MessageID, presId_);
                OFCondition cond = DIMSE_sendCancelRequest(assoc_, presId_, request->MessageID);
                if (cond.bad())
                {
                    std::string temp_str;
                    _somiVLOG_ERR("Cancel Request Failed: %s", DimseCondition::dump(temp_str, cond).c_str());
                }
            }
            else if (static_cast<int>(cancelAfterNResponses_) < (responseCount - 10))
            {
                // wtf? c-find-cancel was ignored
                ASC_dropAssociation(assoc_);
            }
        }
    }

private:
    /// if non-negative, a C-FIND-CANCEL will be issued after the given number of incoming C-FIND-RSP messages
    unsigned int cancelAfterNResponses_;
    std::vector<std::unique_ptr<DcmDataset>>& m_outlist;
};

class SomiDicomNetworkContainer
{
public:
    SomiDicomNetworkContainer() : m_scu(nullptr), m_opened(false), m_hasAssoc(false)
    {
    }

    bool open(somi::net::Address callingAddress, somi::net::Address calledAddress, unsigned int timeout)
    {
        close();

        if (!callingAddress.path().defined())
        {
            m_lastErrStr = "Invalid calling AE title parameter (empty)";
            return false;
        }
        if (!calledAddress.path().defined())
        {
            m_lastErrStr = "Invalid called AE title parameter (empty)";
            return false;
        }

        OFCondition cond = getAES()->getRemoteAEManager()->openSCU(
            SomiAeRemoteManager::MatchType::kFull, callingAddress, calledAddress, m_scu, timeout);

        if (cond.bad())
        {
            m_lastErrStr = cond.text();
            m_scu.reset();
            return false;
        }
        m_opened = true;
        return true;
    }

    bool echo()
    {
        if (!m_opened)
        {
            m_lastErrStr = "DICOM SCU is not opened";
            return false;
        }

        OFCondition cond;

        if (!m_hasAssoc)
        {
            cond = m_scu->createAssociation();
            if (cond.good())
            {
                /* Set the presentation contexts which will be negotiated */
                /* when the network connection will be established */
                m_scu->setNetworkTransferSyntax(EXS_LittleEndianImplicit);

                std::list<std::string> syntaxes;

                syntaxes.push_back(UID_LittleEndianImplicitTransferSyntax);

                cond = m_scu->addPresentationContext(UID_VerificationSOPClass, syntaxes);
                if (cond.good())
                    cond = m_scu->requestAssociation();
            }
        }

        if (cond.good())
            cond = m_scu->echo();

        m_lastErrStr = cond.text();

        if (!m_hasAssoc)
            m_scu->releaseAssociation(false);

        return cond.good();
    }

    T_ASC_PresentationContextID findReqContext(std::string sopClassUid, const char* transferSyntax) const
    {
        return m_scu->findRequestedPresentationContextID(sopClassUid, transferSyntax);
    }

    T_ASC_PresentationContextID findNegContext(std::string sopClassUid, const char* transferSyntax) const
    {
        return m_scu->findAcceptedPresentationContextID(sopClassUid.c_str(), transferSyntax);
    }

    bool find(std::vector<std::unique_ptr<DcmDataset>>& output,
        const somi::data::object& mo,
        std::string queryLevel,
        unsigned int maxresults)
    {
        if (!m_opened)
        {
            m_lastErrStr = "DICOM SCU is not opened";
            return false;
        }

        // копируем данные
        somi::data::object lo(mo);
        DcmDataset* dset = lo.getDset();

        if (!dset)
        {
            m_lastErrStr = "Invalid dataset object (NULL)";
            return false;
        }

        const char* SOPClassUid = UID_FINDStudyRootQueryRetrieveInformationModel;

        if (queryLevel == "WORKLIST")
        {
            queryLevel = "STUDY";
            SOPClassUid = UID_FINDModalityWorklistInformationModel;
        }

        dset->putAndInsertOFStringArray(DCM_QueryRetrieveLevel, queryLevel);

        OFCondition cond;
        if (!m_hasAssoc)
        {
            cond = m_scu->createAssociation();
            if (cond.good())
            {
                /* Set the presentation contexts which will be negotiated */
                /* when the network connection will be established */
                m_scu->setNetworkTransferSyntax(EXS_LittleEndianImplicit);

                std::list<std::string> syntaxes;
                syntaxes.push_back(UID_LittleEndianImplicitTransferSyntax);

                cond = m_scu->addPresentationContext(SOPClassUid, syntaxes);
                if (cond.good())
                    cond = m_scu->requestAssociation();
            }
        }

        if (cond.good())
        {
            SomiDcmFindSCUScriptCallback callback(output, maxresults);

            m_scu->chainLog(&callback);

            cond = m_scu->findSCU(*dset, SOPClassUid, DIMSE_PRIORITY_LOW, maxresults, NULL, &callback);
        }

        m_lastErrStr = cond.text();

        if (!m_hasAssoc)
            m_scu->releaseAssociation(false);

        return cond.good();
    }

    bool store(const somi::data::object& mo)
    {
        if (!m_opened)
        {
            m_lastErrStr = "DICOM SCU is not opened";
            return false;
        }

        somi::data::object lo(mo);
        DcmDataset* dset = lo.getDset();

        if (!dset)
        {
            m_lastErrStr = "Invalid dataset object (NULL)";
            return false;
        }

        OFCondition cond;
        E_TransferSyntax xfer = dset->getCurrentXfer();

        if (!m_hasAssoc)
        {
            cond = m_scu->createAssociation();
            if (cond.good())
            {
                /* Set the presentation contexts which will be negotiated */
                /* when the network connection will be established */
                m_scu->setNetworkTransferSyntax(xfer);

                std::string sopClassUID, sopInstanceUID, transferSyntaxUID;

                DcmDataUtil::getSOPInstanceFromDataset(dset, xfer, sopClassUID, sopInstanceUID, transferSyntaxUID);
                cond = m_scu->addPresentationContext(sopClassUID, {});

                if (cond.good())
                    cond = m_scu->requestAssociation();
            }
        }

        if (cond.good())
        {
            unsigned long size = dset->calcElementLength(xfer, EET_ExplicitLength);
            cond = m_scu->store(*dset, size);
        }

        m_lastErrStr = cond.text();

        if (!m_hasAssoc)
        {
            m_scu->releaseAssociation(false);
        }

        return cond.good();
    }

    bool createMPPS(
        const somi::data::object& mo, std::string mppsid, std::string ppsid, std::string status, std::string performedAe)
    {
        if (!m_opened)
        {
            m_lastErrStr = "DICOM SCU is not opened";
            return false;
        }

        somi::data::object lo(mo);
        DcmDataset* dset = lo.getDset();

        if (!dset)
        {
            m_lastErrStr = "Invalid dataset object (NULL)";
            return false;
        }

        OFCondition cond;
        E_TransferSyntax xfer = dset->getCurrentXfer();

        if (!m_hasAssoc)
        {
            cond = m_scu->createAssociation();
            if (cond.good())
            {
                /* Set the presentation contexts which will be negotiated */
                /* when the network connection will be established */
                m_scu->setNetworkTransferSyntax(xfer);

                cond = m_scu->addPresentationContext(UID_ModalityPerformedProcedureStepSOPClass, {});

                if (cond.good())
                    cond = m_scu->requestAssociation();
            }
        }

        if (cond.good())
        {
            std::string smppsid(mppsid);
            std::string sppsid(ppsid);
            cond = m_scu->createMPPS(smppsid, sppsid, performedAe, status, *dset);
        }

        m_lastErrStr = cond.text();

        if (!m_hasAssoc)
        {
            m_scu->releaseAssociation(false);
        }

        return cond.good();
    }

    bool updateMPPS(const somi::data::object& mo, std::string mppsid, std::string status)
    {
        if (!m_opened)
        {
            m_lastErrStr = "DICOM SCU is not opened";
            return false;
        }

        somi::data::object lo(mo);
        DcmDataset* dset = lo.getDset();

        if (!dset)
        {
            m_lastErrStr = "Invalid dataset object (NULL)";
            return false;
        }

        OFCondition cond;
        E_TransferSyntax xfer = dset->getCurrentXfer();

        if (!m_hasAssoc)
        {
            cond = m_scu->createAssociation();
            if (cond.good())
            {
                /* Set the presentation contexts which will be negotiated */
                /* when the network connection will be established */
                m_scu->setNetworkTransferSyntax(xfer);

                cond = m_scu->addPresentationContext(UID_ModalityPerformedProcedureStepSOPClass, {});

                if (cond.good())
                    cond = m_scu->requestAssociation();
            }
        }

        if (cond.good())
        {
            std::string smppsid(mppsid);
            cond = m_scu->updateMPPS(smppsid, status, *dset);
        }

        m_lastErrStr = cond.text();

        if (!m_hasAssoc)
        {
            m_scu->releaseAssociation(false);
        }

        return cond.good();
    }

    bool nreportRQ(const somi::data::object& mo,
        const std::string& SOPClassUID,
        const std::string& SOPInstanceUID,
        DIC_US eventTypeID,
        DIC_US& DimseStatus)
    {
        if (!m_opened)
        {
            m_lastErrStr = "DICOM SCU is not opened";
            return false;
        }

        somi::data::object lo(mo);
        DcmDataset* dset = lo.getDset();

        OFCondition cond;
        E_TransferSyntax xfer = dset->getCurrentXfer();

        if (!m_hasAssoc)
        {
            cond = m_scu->createAssociation();
            if (cond.good())
            {
                /* Set the presentation contexts which will be negotiated */
                /* when the network connection will be established */
                m_scu->setNetworkTransferSyntax(xfer);

                cond = m_scu->addPresentationContext(SOPClassUID, {});

                if (cond.good())
                    cond = m_scu->requestAssociation();
            }
        }

        if (cond.good())
        {
            cond = m_scu->nreportSCU(SOPClassUID, SOPInstanceUID, eventTypeID, dset, DimseStatus);
        }

        m_lastErrStr = cond.text();

        if (!m_hasAssoc)
        {
            m_scu->releaseAssociation(false);
        }

        return cond.good();
    }

    bool requestAssociation()
    {
        if (!m_opened || !m_scu)
        {
            m_lastErrStr = "DICOM SCU is not opened";
            return false;
        }

        OFCondition cond;
        if (!m_hasAssoc)
        {
            cond = m_scu->createAssociation();
            m_hasAssoc = cond.good();
        }

        if (cond.good())
            cond = m_scu->requestAssociation();

        m_lastErrStr = cond.text();

        return cond.good();
    }

    bool releaseAssociation()
    {
        if (!m_opened || !m_scu)
        {
            m_lastErrStr = "DICOM SCU is not opened";
            return false;
        }

        bool status = true;
        if (m_hasAssoc)
        {
            OFCondition cond = m_scu->releaseAssociation(false);
            status = cond.good();
            m_lastErrStr = cond.text();

            if (status)
                m_hasAssoc = false;
        }
        return status;
    }

    bool addPresentationContext(const std::string& sopClassUid, const std::list<std::string>& transferSyntaxes)
    {
        if (!m_opened || !m_scu)
        {
            m_lastErrStr = "DICOM SCU is not opened";
            return false;
        }

        OFCondition cond;
        if (!m_hasAssoc)
        {
            cond = m_scu->createAssociation();
            m_hasAssoc = cond.good();
        }

        if (cond.good())
            cond = m_scu->addPresentationContext(sopClassUid, transferSyntaxes);

        m_lastErrStr = cond.text();

        return cond.good();
    }

    void close()
    {
        if (m_scu)
        {
            if (m_hasAssoc)
                releaseAssociation();

            m_scu.reset();
        }
        m_opened = false;
    }

    ~SomiDicomNetworkContainer()
    {
        close();
    }

    const std::string& getLastErrorStr() const
    {
        return m_lastErrStr;
    }

protected:
private:
    std::unique_ptr<somi::dicom::scu> m_scu;
    std::string m_lastErrStr;
    bool m_opened;
    bool m_hasAssoc;
};

static SomiDicomNetworkContainer* checkDicomNetwork(lua_State* L, int index)
{
    SomiDicomNetworkContainer** pi;
    luaL_checktype(L, index, LUA_TUSERDATA);
    pi = reinterpret_cast<SomiDicomNetworkContainer**>(luaL_checkudata(L, index, somi::lua::ModuleDicomNetwork::CLASS_TYPE));
    if (pi == nullptr || *pi == nullptr)
    {
        luaL_error(L,
            "bad argument (USERDATA(%s) expected, got %s)",
            somi::lua::ModuleDicomNetwork::CLASS_TYPE,
            luaL_typename(L, index));
        return nullptr;
    }
    return *pi;
}

static SomiDicomNetworkContainer** pushDicomNetwork(lua_State* L, SomiDicomNetworkContainer* di)
{
    SomiDicomNetworkContainer** pi
        = reinterpret_cast<SomiDicomNetworkContainer**>(lua_newuserdata(L, sizeof(SomiDicomNetworkContainer*)));
    *pi = di;
    luaL_getmetatable(L, somi::lua::ModuleDicomNetwork::CLASS_TYPE);
    lua_setmetatable(L, -2);

    return pi;
}

static int DicomNetwork_new(lua_State* L)
{
    int argc = lua_gettop(L);

    switch (argc)
    {
        case 0:
            pushDicomNetwork(L, new SomiDicomNetworkContainer());
            break;
        default:
            return luaL_error(L, "wrong number of arguments %d", argc);
    }

    return 1;
}

static int DicomNetwork_open(lua_State* L)
{
    using namespace std::string_view_literals;

    int argc = lua_gettop(L);
    SomiDicomNetworkContainer* nc = checkDicomNetwork(L, 1);
    if (!nc)
        return 0;

    std::string callingae = luaL_checkstdstring(L, 2);
    std::string calledae = luaL_checkstdstring(L, 3);
    bool bOpened = false;

    if (callingae.length() && calledae.length())
    {
        std::string host;
        std::string port;
        lua_Integer timeout = 0;

        if (argc >= 4)
            host = luaL_checkstdstring(L, 4);

        if (argc >= 5)
            port = luaL_checkstdstring(L, 5);

        if (argc >= 6)
            timeout = luaL_checkinteger(L, 6);

        if (timeout < 0)
            return luaL_error(L, "Invalid argument timeout");

        bOpened = nc->open(somi::net::Address(somi::net::Scheme::Type::any, "*"sv, "*"sv, callingae),
            somi::net::Address(somi::net::Scheme::Type::any, host, port, calledae),
            static_cast<unsigned int>(timeout));
    }

    lua_pushboolean(L, bOpened);

    return 1;
}

static int DicomNetwork_open_new(lua_State* L)
{
    int argc = lua_gettop(L);

    std::unique_ptr<SomiDicomNetworkContainer> nc = std::make_unique<SomiDicomNetworkContainer>();

    std::string callingae = luaL_checkstdstring(L, 1);
    std::string calledae = luaL_checkstdstring(L, 2);
    bool bOpened = false;

    if (callingae.length() && calledae.length())
    {
        std::string host;
        std::string port;
        lua_Integer timeout = 0;

        if (argc >= 3)
            host = luaL_checkstdstring(L, 3);

        if (argc >= 4)
            port = luaL_checkstdstring(L, 4);

        if (argc >= 5)
            timeout = luaL_checkinteger(L, 5);

        if (timeout < 0)
            return luaL_error(L, "Invalid argument timeout");

        bOpened
            = nc->open(somi::net::Address(somi::net::Scheme::Type::any, somi::net::Host("*"), somi::net::Port("*"), callingae),
                somi::net::Address(somi::net::Scheme::Type::any, host, port, calledae),
                static_cast<unsigned int>(timeout));
    }

    if (bOpened)
    {
        pushDicomNetwork(L, nc.release());
        return 1;
    }

    lua_pushnil(L);
    lua_pushlstring(L, nc->getLastErrorStr().c_str(), nc->getLastErrorStr().length());

    return 2;
}

static int DicomNetwork_echo(lua_State* L)
{
    SomiDicomNetworkContainer* nc = checkDicomNetwork(L, 1);
    if (!nc)
        return 0;

    bool bRes = nc->echo();

    lua_pushboolean(L, bRes);
    lua_pushlstring(L, nc->getLastErrorStr().c_str(), nc->getLastErrorStr().length());

    return 2;
}

// find(req, maxresults, type)
// req - NS.Dicom object
// maxresults - <= 0 for no limit, 1..N, get only firsy N records
// type - "STUDY" for study level C-FIND request, "WORKLIST" for modality worklist request
static int DicomNetwork_find(lua_State* L)
{
    int argc = lua_gettop(L);
    SomiDicomNetworkContainer* nc = checkDicomNetwork(L, 1);
    if (!nc)
        return 0;

    const somi::lua::DicomContainer* mo = somi::lua::ModuleDicom::get_object(L, 2);
    if (mo == nullptr)
        return luaL_error(L, "Invalid DICOM object");

    lua_Integer maxresults = 0;
    std::string queryLevel = "STUDY";
    bool bRes = false;

    if (argc >= 3)
        maxresults = luaL_checkinteger(L, 3);

    if (maxresults < 0)
        return luaL_error(L, "Invalid argument max results");

    if (argc >= 4)
        queryLevel = luaL_checkstdstring(L, 4);

    if (queryLevel != "STUDY" && queryLevel != "WORKLIST" && queryLevel != "SERIES" && queryLevel != "IMAGE")
    {
        return luaL_error(
            L, "Unknown C-Find query level type (%s), only STUDY, SERIES, IMAGE or WORKLIST are accepted", queryLevel.c_str());
    }

    std::vector<std::unique_ptr<DcmDataset>> recs;
    somi::lua::Interpreter* interp = somi::lua::Module::interpreter(L);

    if (interp)
        interp->setExecutionTimeout(30);

    bRes = nc->find(recs, *(mo->cobject()), queryLevel, static_cast<unsigned int>(maxresults));
    if (bRes)
    {
        lua_createtable(L, 0, static_cast<int>(recs.size()));
        int idx = 1;

        for (auto& dset : recs)
        {
            somi::lua::ModuleDicom::put_object(L, new somi::lua::DicomContainer(new somi::data::object(dset.release()), true));
            lua_rawseti(L, -2, idx++);
        }
        lua_pushnil(L);
    }
    else
    {
        lua_pushnil(L);
        lua_pushlstring(L, nc->getLastErrorStr().c_str(), nc->getLastErrorStr().length());
    }

    return 2;
}

// store(dcm)
// dcm - NS.Dicom object
static int DicomNetwork_store(lua_State* L)
{
    SomiDicomNetworkContainer* nc = checkDicomNetwork(L, 1);
    if (nc == nullptr)
        return 0;

    const somi::lua::DicomContainer* mo = somi::lua::ModuleDicom::get_object(L, 2);
    if (mo == nullptr)
        return luaL_error(L, "Invalid DICOM object");
    if (mo->object() == nullptr)
        return luaL_error(L, "read only DICOM object");

    bool bRes = false;

    somi::lua::Interpreter* interp = somi::lua::Module::interpreter(L);

    if (interp)
        interp->setExecutionTimeout(30);

    bRes = nc->store(*(mo->object()));

    lua_pushboolean(L, bRes);
    if (!bRes)
        lua_pushlstring(L, nc->getLastErrorStr().c_str(), nc->getLastErrorStr().length());
    else
        lua_pushnil(L);

    return 2;
}

// NS.Network.createMPPS(<dicom object>, <mpps uid>, <pps id>, <pps status>, <perfomed ae>)
// * <dicom object> -instance of NS.Dicom
// * <mpps uid> -string, unique identifier for MPPS record
// * <pps id> -string, as i know this is "message identifier", please check Table F.7.2 - 1
// * <pps status> -string, PPS status, usually "IN PROGRESS", "COMPLETED" etc see standard
// * <perfomed ae> -string, AE of perfoming station
// return: pair <bool, string>. bool is action result, string is empty or contains error / warning message

static int DicomNetwork_createMPPS(lua_State* L)
{
    int argc = lua_gettop(L);
    SomiDicomNetworkContainer* nc = checkDicomNetwork(L, 1);
    if (nc == nullptr)
        return 0;

    const somi::lua::DicomContainer* mo = somi::lua::ModuleDicom::get_object(L, 2);
    if (mo == nullptr)
        return luaL_error(L, "Invalid DICOM object");

    bool bRes = false;

    if (argc < 6)
    {
        luaL_error(L, "wrong number of arguments %d", argc);
        return 0;
    }

    std::string mppsId = luaL_checkstdstring(L, 3);
    std::string ppsId = luaL_checkstdstring(L, 4);
    std::string ppsStatus = luaL_checkstdstring(L, 5);
    std::string performedAe = luaL_checkstdstring(L, 6);

    somi::lua::Interpreter* interp = somi::lua::Module::interpreter(L);

    if (interp)
        interp->setExecutionTimeout(30);

    bRes = nc->createMPPS(*(mo->cobject()), mppsId, ppsId, ppsStatus, performedAe);

    lua_pushboolean(L, bRes);
    if (!bRes)
        lua_pushlstring(L, nc->getLastErrorStr().c_str(), nc->getLastErrorStr().length());
    else
        lua_pushnil(L);

    return 2;
}

// NS.Network.updateMPPS(<dicom object>, <mpps uid>, <pps status>)
// * <dicom object> -instance of NS.Dicom
// * <mpps uid> -string, unique identifier for MPPS record
// * <pps status> -string, PPS status, usually "IN PROGRESS", "COMPLETED" etc see standard
// return: pair <bool, string>. bool is action result, string is empty or contains error / warning message
static int DicomNetwork_updateMPPS(lua_State* L)
{
    int argc = lua_gettop(L);
    SomiDicomNetworkContainer* nc = checkDicomNetwork(L, 1);
    if (nc == nullptr)
        return 0;

    const somi::lua::DicomContainer* mo = somi::lua::ModuleDicom::get_object(L, 2);
    if (mo == nullptr)
        return luaL_error(L, "Invalid DICOM object");

    bool bRes = false;

    if (argc < 4)
    {
        luaL_error(L, "wrong number of arguments %d", argc);
        return 0;
    }

    std::string mppsId = luaL_checkstdstring(L, 3);
    std::string ppsStatus = luaL_checkstdstring(L, 4);

    somi::lua::Interpreter* interp = somi::lua::Module::interpreter(L);

    if (interp)
        interp->setExecutionTimeout(30);

    bRes = nc->updateMPPS(*(mo->cobject()), mppsId, ppsStatus);

    lua_pushboolean(L, bRes);
    if (!bRes)
        lua_pushlstring(L, nc->getLastErrorStr().c_str(), nc->getLastErrorStr().length());
    else
        lua_pushnil(L);

    return 2;
}

// NS.Network.nreportRQ(<dicom object>, <sop class uid>, <sop instance uid>, <event type id>)
// * <dicom object> -instance of NS.Dicom
// * <sop class uid> -string, sop class unique identifier
// * <sop instance uid> -string, sop instance unique identifier
// * <event type id> -unsigned integer, set Event Type ID for outgoing NReport request
// return: <bool, string, unsigned int>. bool is action result, string is empty or contains error / warning message, unsigned
// int is dimse resulting status

static int DicomNetwork_nreportRQ(lua_State* L)
{
    int argc = lua_gettop(L);
    SomiDicomNetworkContainer* nc = checkDicomNetwork(L, 1);
    if (nc == nullptr)
        return 0;

    const somi::lua::DicomContainer* mo = somi::lua::ModuleDicom::get_object(L, 2);
    if (mo == nullptr)
        return luaL_error(L, "Invalid DICOM object");

    bool bRes = false;

    if (argc < 5)
    {
        luaL_error(L, "wrong number of arguments %d", argc);
        return 0;
    }

    std::string SOPClassUID = luaL_checkstdstring(L, 3);
    std::string SOPInstanceUID = luaL_checkstdstring(L, 4);
    DIC_US EventTypeID = static_cast<DIC_US>(luaL_checkinteger(L, 5));
    DIC_US DimseStatus = 0;

    somi::lua::Interpreter* interp = somi::lua::Module::interpreter(L);

    if (interp)
        interp->setExecutionTimeout(30);

    bRes = nc->nreportRQ(*(mo->cobject()), SOPClassUID, SOPInstanceUID, EventTypeID, DimseStatus);

    lua_pushboolean(L, bRes);
    if (!bRes)
        lua_pushlstring(L, nc->getLastErrorStr().c_str(), nc->getLastErrorStr().length());
    else
        lua_pushnil(L);

    lua_pushinteger(L, DimseStatus);

    return 3;
}

// NS.Network.addReqContext
// add  <transfer syntax uid> to Association Request Presentation Context record for <sop class uid>
// <bool, msg> = NS.Network.addReqContext(<sop class uid>, <transfer syntax uid>)
// -- add all transfer syntaxes from array {<transfer syntax uid 1>, ...} to Association Request Presentation Context record for
// <sop class uid> <bool, msg> = NS.Network.addReqContext(<sop class uid>, { <transfer syntax uid 1>, .... }) where: <sop class
// uid> -string, SOP Class UID for new <transfer syntax uid> -string, Transfer Syntax UID return pair :
//    <boolean, message string>
static int DicomNetwork_addReqContext(lua_State* L)
{
    int argc = lua_gettop(L);

    if (argc < 2)
    {
        return luaL_error(L, "invalid argument");
    }

    SomiDicomNetworkContainer* nc = checkDicomNetwork(L, 1);
    if (nc == nullptr)
        return 0;

    std::string sopClassUID = luaL_checkstdstring(L, 2);

    std::list<std::string> transferSyntaxes;

    if (argc > 2)
    {
        if (lua_istable(L, 3))
        {
            lua_pushnil(L); /* first key */
            while (lua_next(L, 3) != 0)
            {
                /* uses 'key' (at index -2) and 'value' (at index -1) */
                transferSyntaxes.push_back(lua_tostring(L, -1));
                /* removes 'value'; keeps 'key' for next iteration */
                lua_pop(L, 1);
            }
        }
        else
        {
            transferSyntaxes.push_back(luaL_checkstdstring(L, 3));
        }
    }

    bool bRes = false;

    somi::lua::Interpreter* interp = somi::lua::Module::interpreter(L);

    if (interp)
        interp->setExecutionTimeout(30);

    bRes = nc->addPresentationContext(sopClassUID, transferSyntaxes);

    lua_pushboolean(L, bRes);
    if (!bRes)
        lua_pushlstring(L, nc->getLastErrorStr().c_str(), nc->getLastErrorStr().length());
    else
        lua_pushnil(L);

    return 2;
}

// NS.Network.findReqContext
//    -- return presentation context id number if exists Association Request Presenation context for <sop class uid>
//    <int> = NS.Network.findReqContext(<sop class uid>)
//    return presentation context id number if exists Request Presenation context for <sop class uid> and contains Transfer
//    Syntax UID <transfer syntax uid> <int> = NS.Network.findReqContext(<sop class uid>, <transfer syntax uid>)
// where:
// <sop class uid> -string, SOP Class UID for new
// <transfer syntax uid> -string, Transfer Syntax UID
// return integer = presentation Id for existing record or -1 if it doesn't
static int DicomNetwork_findReqContext(lua_State* L)
{
    int argc = lua_gettop(L);
    const SomiDicomNetworkContainer* nc = checkDicomNetwork(L, 1);
    if (nc == nullptr)
        return 0;

    std::string sopClassId = luaL_checkstdstring(L, 2);
    const char* transferSyntax = 0;
    if (argc > 2)
    {
        transferSyntax = luaL_checkstring(L, 3);
    }

    int res = 0;

    somi::lua::Interpreter* interp = somi::lua::Module::interpreter(L);

    if (interp)
        interp->setExecutionTimeout(30);

    res = nc->findReqContext(sopClassId, transferSyntax);

    lua_pushinteger(L, res);

    if (!res)
        lua_pushlstring(L, nc->getLastErrorStr().c_str(), nc->getLastErrorStr().length());
    else
        lua_pushnil(L);

    return 2;
}

// NS.Network.findNegContext
// return presentation context id number if exists Association Accepted(negotiated) Presenation context for <sop class uid>
// <int> = NS.Network.findNegContext(<sop class uid>)
//
// return presentation context id number if exists Accepted(negotiated) Presenation context for <sop class uid> and contains
// Transfer Syntax UID <transfer syntax uid> <int> = NS.Network.findNegContext(<sop class uid>, <transfer syntax uid>) where:
// <sop class uid> -string, SOP Class UID for new
// <transfer syntax uid> -string, Transfer Syntax UID
//
// return integer = presentation Id for existing record or -1 if it doesn't
static int DicomNetwork_findNegContext(lua_State* L)
{
    int argc = lua_gettop(L);
    const SomiDicomNetworkContainer* nc = checkDicomNetwork(L, 1);
    if (nc == nullptr)
        return 0;

    std::string sopClassId = luaL_checkstdstring(L, 2);
    const char* transferSyntax = 0;
    if (argc > 2)
    {
        transferSyntax = luaL_checkstring(L, 3);
    }

    int res = 0;

    somi::lua::Interpreter* interp = somi::lua::Module::interpreter(L);

    if (interp)
        interp->setExecutionTimeout(30);

    res = nc->findNegContext(sopClassId, transferSyntax);

    lua_pushinteger(L, res);

    if (!res)
        lua_pushlstring(L, nc->getLastErrorStr().c_str(), nc->getLastErrorStr().length());
    else
        lua_pushnil(L);

    return 2;
}

// NS.Network.*request*
// requests dicom association with remote device(using m_scu->requestAssociation)
// <bool, msg> = NS.Network.request()
// return pair - boolean status and explaining message
static int DicomNetwork_request(lua_State* L)
{
    SomiDicomNetworkContainer* nc = checkDicomNetwork(L, 1);
    if (nc == nullptr)
        return 0;

    bool bRes = false;

    somi::lua::Interpreter* interp = somi::lua::Module::interpreter(L);

    if (interp)
        interp->setExecutionTimeout(30);

    bRes = nc->requestAssociation();

    lua_pushboolean(L, bRes);
    if (!bRes)
        lua_pushlstring(L, nc->getLastErrorStr().c_str(), nc->getLastErrorStr().length());
    else
        lua_pushnil(L);

    return 2;
}

// NS.Network.release
// releases current association, destroys all association parameters
// <bool, msg> = NS.Network.release()
// return pair - boolean status and explaining message
static int DicomNetwork_release(lua_State* L)
{
    SomiDicomNetworkContainer* nc = checkDicomNetwork(L, 1);
    if (nc == nullptr)
        return 0;

    bool bRes = false;

    somi::lua::Interpreter* interp = somi::lua::Module::interpreter(L);

    if (interp)
        interp->setExecutionTimeout(30);

    bRes = nc->releaseAssociation();

    lua_pushboolean(L, bRes);
    if (!bRes)
        lua_pushlstring(L, nc->getLastErrorStr().c_str(), nc->getLastErrorStr().length());
    else
        lua_pushnil(L);

    return 2;
}

static int DicomNetwork_gc(lua_State* L)
{
    SomiDicomNetworkContainer* di = checkDicomNetwork(L, 1);

    if (di)
        delete di;

    return 0;
}

static int DicomNetwork_tostring(lua_State* L)
{
    lua_pushfstring(L, "Dicom SCU: %p", lua_touserdata(L, 1));

    return 1;
}

/**
 * @brief NS.Network.parseAddress(address)
 * @param address - string, dicom address to parse
 * @return table or nil plus an error message as a second result
 *
 * This function parse given dicom address into table with separated components of address, such as acheme, host, etc.
 */
static int DicomNetwork_parseAddress(lua_State* L)
{
    using namespace std::literals::string_view_literals;

    somi::net::Address addr{ luaL_checkstdstring(L, 1) };

    lua_createtable(L, 0, 5);

    lua_pushstdstring(L, "scheme"sv);
    lua_pushstdstring(L, addr.scheme().toString());
    lua_rawset(L, -3);

    lua_pushstdstring(L, "host"sv);
    lua_pushstdstring(L, addr.host().toString());
    lua_rawset(L, -3);

    lua_pushstdstring(L, "port"sv);
    lua_pushstdstring(L, addr.port().toString());
    lua_rawset(L, -3);

    lua_pushstdstring(L, "path"sv);
    lua_pushstdstring(L, addr.path().toString());
    lua_rawset(L, -3);

    lua_pushstdstring(L, "query"sv);
    lua_pushstdstring(L, addr.query().toString());
    lua_rawset(L, -3);

    return 1;
}

/**
 * @brief NS.Network.resolveAddress(address)
 * @param address - string, address to resolve
 * @return string, resolved remote/local dicom/hl7 address
 *
 * This function resolve address from config type to any real address
 */
static int DicomNetwork_resolveAddress(lua_State* L)
{
    auto state = somi::lua::Module::context(L);
    if (!state || !state->localDicomResolver || !state->remoteDicomResolver || !state->localHL7Resolver
        || !state->remoteHL7Resolver)
        return luaL_error(L, "Can't get address resolver");

    std::string straddr = luaL_checkstdstring(L, 1);

    // we DON'T want to know any internal data about address, so just try all resolvers

    auto localDicomAddr = state->localDicomResolver->resolve(somi::net::Address(straddr));
    if (localDicomAddr.size())
    {
        lua_pushstdstring(L, localDicomAddr.toString());
        return 1;
    }

    auto remoteDicomAddr = state->remoteDicomResolver->resolve(somi::net::Address(straddr));
    if (remoteDicomAddr.size())
    {
        lua_pushstdstring(L, remoteDicomAddr.toString());
        return 1;
    }

    auto localHL7Addr = state->localHL7Resolver->resolve(somi::net::Address(straddr));
    if (localHL7Addr.size())
    {
        lua_pushstdstring(L, localHL7Addr.toString());
        return 1;
    }

    // the last resolver, so there just retuern result
    auto remoteHL7Addr = state->remoteHL7Resolver->resolve(somi::net::Address(straddr));
    lua_pushstdstring(L, remoteHL7Addr.toString());
    return 1;
}
