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

#include <dcmtk/dcmdata/dcxfer.h>
#include <dcmtk/dcmdata/dcfilefo.h>
#include <dcmtk/dcmdata/dcdeftag.h>
#include <dcmtk/dcmnet/dimse.h>
#include <dcmtk/dcmnet/diutil.h>
#include <somi/dicom/scu.h>
#include <somi/dicom/scudcm.h>
#include <dcmtk/dcmdata/dcdatset.h>
#include <dcmtk/dcmdata/dcerror.h>
#include <dcmtk/dcmdata/dcpixel.h>
#include <dcmtk/dcmnet/assoc.h>
#include <dcmtk/dcmnet/cond.h>
#include <dcmtk/dcmnet/dicom.h>
#include <dcmtk/ofstd/ofcond.h>
#include <dcmtk/ofstd/offile.h>
#include <dcmtk/ofstd/ofstd.h>
#include <stdint.h>
#include <string.h>
#include <somi/interface/automation.h>
#include <somi/interface/statistics.h>
#include <somi/interface/syntaxes.h>
#include <somi/logfactory.h>
#include <somi/net/address.h>
#include <somi/net/connection.h>
#include <somi/net/session.h>
#ifndef SOMI_DICOM_NETWORK_CORE
#include <somi/dicom/scuweb.h>
#include <somi/dicom/scufile.h>
#endif
#include <somi/utils/fmt.h>
#include <somi/dataobj.h>
#include <somi/action/trigger.h>
#include <dcmtk/dcmjpls/djrparam.h>
#include <dcmtk/dcmjp2k/djrparam.h>
#include <dcmtk/dcmjpeg/djrplol.h>
#include <dcmtk/dcmjpeg/djrploss.h>
#include <algorithm>
#include <list>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>

class DcmItem;
class SomiDcmNEventReportCallback;

namespace somi
{

namespace dicom
{

/* ---------------- class scu ---------------- */
scu::scu(const SomiLogger& logger, scu_context&& ctx)
: SomiLogger(logger)
, m_ctx(ctx)
, m_networkTransferSyntax(EXS_Unknown)
, m_acse_timeout(60)
, m_showPresentationContexts(false)
, m_correctUIDPadding(false)
, m_bHasAutomationParams(false)
, m_lastStatusCode(0)
{
}

scu::~scu(void)
{
    scu::close();
}

void scu::close(void)
{
    m_conn.reset();
}

OFCondition scu::init(std::unique_ptr<somi::net::Connection> conn,
    const somi::net::Address& callingAddress,
    const somi::net::Address& calledAddress,
    std::optional<unsigned int> idx_local_device,
    std::optional<unsigned int> idx_remote_device)
{
    if (conn.get() == nullptr)
        return EC_IllegalParameter;

    m_conn = std::move(conn);
    m_callingAddress = callingAddress;
    m_calledAddress = calledAddress;

    m_local_device_idx = idx_local_device;
    m_remote_device_idx = idx_remote_device;

    int transferTimeout = m_conn->getTransferTimeout();
    if (transferTimeout > 0)
    {
        m_acse_timeout = static_cast<unsigned int>(transferTimeout);
    }
    else
    {
        m_acse_timeout = 60;
    }

    std::string log_prefix = std::string("{") + callingAddress.toString() + "}->" + "{" + calledAddress.toString() + "}";

    setLogPrefix(log_prefix);

    return EC_Normal;
}

void scu::setNetworkTransferSyntax(E_TransferSyntax networkTransferSyntax)
{
    m_networkTransferSyntax = networkTransferSyntax;
}

OFCondition scu::echo()
{
    return EC_NotYetImplemented;
}

OFCondition scu::performQuery()
{
    return EC_Normal;
}

OFCondition scu::moveStudy(
    const std::string& /*StudyInstanceUID*/, const std::string& /*moveDestAE*/, SomiDcmMoveSCUCallback* /*callback*/)
{
    return EC_NotYetImplemented;
}

OFCondition scu::movePatient(
    const std::string& /*PatientID*/, const std::string& /*moveDestAE*/, SomiDcmMoveSCUCallback* /*callback*/)
{
    return EC_NotYetImplemented;
}

OFCondition scu::getStudy(const std::string& /*StudyInstanceUID*/, SomiDcmGetSCUCallback* /*callback*/)
{
    return EC_NotYetImplemented;
}

DcmRepresentationParameter* scu::getCodecRepParams(E_TransferSyntax xfer)
{
    switch (xfer)
    {
        case EXS_JPEGLSLossless:
            return new DJLSRepresentationParameter(2, true);
        case EXS_JPEGLSLossy:
            return new DJLSRepresentationParameter(2, false);
        case EXS_JPEG2000LosslessOnly:
            return new DJ2KRepresentationParameter(1, true);
        case EXS_JPEG2000:
            return new DJ2KRepresentationParameter(5, false);
        case EXS_JPEGProcess14SV1:
        case EXS_JPEGProcess14:
            // lossless syntax
            return new DJ_RPLossless(6 /*selection value*/, 0 /*point transform*/);
        case EXS_JPEGProcess1:
        case EXS_JPEGProcess2_4:
        case EXS_JPEGProcess6_8:
        case EXS_JPEGProcess10_12:
            // lossy syntax
            return new DJ_RPLossy(90);
        default:
            break;
    }

    return NULL;
}

bool scu::getSOPClassUID(DcmDataset* dataSet, std::string& sopClassUID)
{
    sopClassUID.resize(sizeof(DIC_UI));  // DIC_UI is normally used for SOP Class UID but we need string.
    if (!DU_getStringDOElement(dataSet, DCM_SOPClassUID, &sopClassUID[0], sopClassUID.size()))
    {
        _somiLOG_ERR("No SOPClassUID found in a source dataset");
        return false;
    }

    bool needRemoveTrailingZeroes = true;
    if (m_correctUIDPadding)  // correct space-padded UID if required
    {
        // gracefully correct space-padded UID strings
        size_t length = strlen(sopClassUID.c_str());
        if (sopClassUID[length - 1] == ' ')  // trailing space?
        {
            sopClassUID.resize(length - 1);  // remove trailing space
            needRemoveTrailingZeroes = false;
        }
    }
    if (needRemoveTrailingZeroes)
    {
        sopClassUID.resize(strlen(sopClassUID.c_str()));  // remove trailing '\0'
    }
    return true;
}

bool scu::chooseSuitableRepresentation(DcmDataset* dataSet, const std::list<E_TransferSyntax>& transferSyntaxes)
{
    E_TransferSyntax currentTransferSyntax = dataSet->getCurrentXfer();
    if (currentTransferSyntax == EXS_Unknown)  // if the dataset has no transfer syntax, we can't do anything
    {
        _somiLOG_ERR("scu::changeTransferSyntax: EXS_Unknown");  // should never happen
        return false;
    }

    if (std::find(transferSyntaxes.begin(), transferSyntaxes.end(), currentTransferSyntax) != transferSyntaxes.end())
    {
        // if the current transfer syntax is in the list of transfer syntaxes, we don't need to do anything
        _somiLOG_DEBUG("scu::changeTransferSyntax: No need to change transfer syntax");
        return true;
    }

    DcmXfer currentXfer(currentTransferSyntax);
    bool convertedToLittleEndianExplicit = false;  // flag to indicate if the dataset was converted to LittleEndianExplicit
    std::unique_ptr<DcmRepresentationParameter, void (*)(DcmRepresentationParameter*)> params(nullptr,
        [](DcmRepresentationParameter* p)
        {
            if (p)
            {
                delete p;
            }
        });  // codec parameters
    // if the current transfer syntax is encapsulated (compressed data)...
    if (currentXfer.isPixelDataCompressed())
    {
        // ...we need to convert it to LittleEndianExplicit (decompress) because it is supported by all receivers
        auto error = dataSet->chooseRepresentation(EXS_LittleEndianExplicit, nullptr);
        if (error.bad())
        {
            // if the conversion fails, we can't do anything
            _somiVLOG_ERR(
                "scu::changeTransferSyntax: Failed to change transfer syntax to LittleEndianExplicit: %s", error.text());
            return false;
        }
        convertedToLittleEndianExplicit = true;
        params.reset(getCodecRepParams(currentTransferSyntax));  // create codec parameters
    }

    if (std::any_of(transferSyntaxes.cbegin(),
            transferSyntaxes.cend(),
            [this, &dataSet, &params](const auto& transferSyntax)
            {
                // if the conversion was successful, we are done
                DcmXfer xfer(transferSyntax);
                _somiVLOG_DEBUG("scu::changeTransferSyntax: selected transfer syntax: %.*s (%.*s)",
                    SOMI_FMT_SV(xfer.getXferID()),
                    SOMI_FMT_SV(xfer.getXferName()));
                return dataSet->chooseRepresentation(transferSyntax, params.get()).good();
            }))
    {
        return true;
    }

    // if we reach this point, we couldn't convert the dataset to any of the transfer syntaxes
    if (!convertedToLittleEndianExplicit)  // if the dataset was not converted to LittleEndianExplicit before...
    {
        // ...we try to convert it now
        auto error = dataSet->chooseRepresentation(EXS_LittleEndianExplicit, NULL);
        if (error.bad())
        {
            // if the conversion fails, we can't do anything
            _somiVLOG_ERR(
                "scu::changeTransferSyntax: Failed to change transfer syntax to LittleEndianExplicit: %s", error.text());
            return false;
        }
    }
    // if the dataset was converted to LittleEndianExplicit, we are done
    _somiLOG_DEBUG("scu::changeTransferSyntax: selected transfer syntax is LittleEndianExplicit");
    return true;
}

OFCondition scu::selectPrefferedTransferSyntax(DcmDataset* dataSet, E_TransferSyntax ixfer)
{
    if (ixfer != EXS_Unknown)
    {
        if (!chooseSuitableRepresentation(dataSet, { ixfer }))
        {
            _somiLOG_WARN("scu::chooseRepresentation returns error");
            return EC_CannotChangeRepresentation;
        }
    }
    else
    {
        std::string sopClassUID;
        if (!getSOPClassUID(dataSet, sopClassUID))
        {
            _somiLOG_ERR("scu::getSOPClassUID returns error");
            return EC_IllegalCall;
        }
        std::list<E_TransferSyntax> transferSyntaxes;
        if (m_ctx.syntaxConfig != nullptr
            && m_ctx.syntaxConfig->getPreferredSyntaxes(m_remote_device_idx, sopClassUID, transferSyntaxes))
        {
            if (!chooseSuitableRepresentation(dataSet, transferSyntaxes))
            {
                _somiLOG_WARN("scu::chooseSuitableRepresentation returns error");
                return EC_CannotChangeRepresentation;
            }
        }
        else
        {
            _somiLOG_DEBUG("Skip syntax conversion");
        }
    }
    return EC_Normal;
}

void scu::dumpNMessage(T_DIMSE_Message& msg, DcmItem* dataset, bool outgoing)
{
    if (!infoLevelVerbosity())
        return;

    std::string str;

    DIMSE_dumpMessage(str, msg, outgoing ? DIMSE_OUTGOING : DIMSE_INCOMING, dataset);

    _somiLOG_INFO(str);

    return;
}

void scu::setAutomationParams(const somi::net::Address& src, const somi::net::Address& local)
{
    m_filter_src = src;
    m_filter_local = local;
    m_bHasAutomationParams = true;
}

std::unique_ptr<scu> scu::createSCU(somi::net::Scheme::Type eType, const SomiLogger& logger, scu_context&& ctx)
{
    std::unique_ptr<scu> pRet;

#ifdef SOMI_DICOM_NETWORK_CORE
    pRet = std::make_unique<scudcm>(logger, std::move(ctx));
#else
    if (eType == somi::net::Scheme::Type::file || eType == somi::net::Scheme::Type::aws_s3
        || eType == somi::net::Scheme::Type::s3)
    {
        pRet = std::make_unique<scufile>(logger, std::move(ctx));
    }
    else
    {
        pRet = std::make_unique<scudcm>(logger, std::move(ctx));
    }
#endif
    return pRet;
}

OFCondition scu::createUPS([[maybe_unused]] std::string& uid, [[maybe_unused]] DcmDataset& workitem)
{
    OFCondition cond = EC_NotYetImplemented;
    return cond;
}

OFCondition scu::updateUPS([[maybe_unused]] const std::string& uid, [[maybe_unused]] DcmDataset& items)
{
    OFCondition cond = EC_NotYetImplemented;
    return cond;
}

OFCondition scu::getUPS([[maybe_unused]] const std::string& uid, [[maybe_unused]] DcmDataset& result)
{
    OFCondition cond = EC_NotYetImplemented;
    return cond;
}

OFCondition scu::deleteUPS([[maybe_unused]] const std::string& uid)
{
    OFCondition cond = EC_NotYetImplemented;
    return cond;
}

OFCondition scu::requestAssociation()
{
    OFCondition cond = EC_Normal;
    return cond;
}

OFCondition scu::createAssociation()
{
    OFCondition cond = EC_Normal;
    return EC_Normal;
}

OFCondition scu::releaseAssociation([[maybe_unused]] bool abortAssoc)
{
    return EC_Normal;
}

OFCondition scu::addCommitContext()
{
    return EC_Normal;
}

OFCondition scu::addMPPSContext()
{
    return EC_Normal;
}

OFCondition scu::addPresentationContext([[maybe_unused]] const std::string& sopClass,
    [[maybe_unused]] const std::list<std::string>& sopTransferSyntaxes,
    [[maybe_unused]] bool combineSyntaxes)
{
    return EC_NotYetImplemented;
}

OFCondition scu::createPresentationContexts([[maybe_unused]] const somi::net::DicomSession& session,
    [[maybe_unused]] const std::unordered_map<std::string, std::unordered_map<std::string, int>>&
        pSOPClassesAndTransferSyntaxes,
    [[maybe_unused]] T_ASC_SC_ROLE proposedRole,
    [[maybe_unused]] bool skipUnknownSOPClasses)
{
    return EC_Normal;
}

bool scu::areSOPClassesAccepted([[maybe_unused]] const std::unordered_map<std::string, int>& pSOPClasses) const
{
    return true;
}

bool scu::hasRequestedPresentationContext([[maybe_unused]] const std::string& SOPClassUID)
{
    bool found = true;

    return found;
}

OFCondition scu::createMPPS([[maybe_unused]] std::string& uid,
    [[maybe_unused]] std::string& ppsId,
    [[maybe_unused]] const std::string& perfomedAE,
    [[maybe_unused]] const std::string& ppsStatus,
    [[maybe_unused]] DcmDataset& srcDSet)
{
    OFCondition cond = EC_NotYetImplemented;

    return cond;
}

OFCondition scu::updateMPPS([[maybe_unused]] const std::string& uid,
    [[maybe_unused]] const std::string& ppsStatus,
    [[maybe_unused]] DcmDataset& srcDSet)
{
    OFCondition cond = EC_NotYetImplemented;

    return cond;
}

OFCondition scu::sendNRequest([[maybe_unused]] T_ASC_PresentationContextID presId,
    [[maybe_unused]] T_DIMSE_Message& request,
    [[maybe_unused]] DcmDataset* rqDataSet,
    [[maybe_unused]] T_DIMSE_Message& response,
    [[maybe_unused]] DcmDataset*& statusDetail,
    [[maybe_unused]] DcmDataset*& rspDataset,
    [[maybe_unused]] SomiDcmNEventReportCallback* eventHandler)
{
    OFCondition cond = EC_NotYetImplemented;

    return cond;
}

bool scu::getPeerStatistics([[maybe_unused]] uint64_t* bytesReceived, [[maybe_unused]] uint64_t* bytesSent)
{
    return false;
}

OFCondition scu::transferInit(void)
{
    return EC_Normal;
}

OFCondition scu::transferEnd(void)
{
    return EC_Normal;
}

OFCondition scu::prepareDataForTransfer(std::unique_ptr<somi::data::object>& dataSet)
{
    if (dataSet == nullptr)
        return EC_IllegalParameter;

    if (m_bHasAutomationParams)
    {
        dataSet->setNetworkParams().cid(getLogChainId());
        dataSet->setNetworkParams().callingAddress(m_filter_src);
        dataSet->setNetworkParams().calledAddress(m_filter_local);
        dataSet->setNetworkParams().destAddress(getCalledAddress());

        if (m_ctx.automator)
        {
            OFCondition cond = m_ctx.automator->eventOutDicomObject(m_filter_src, m_filter_local, dataSet, this);
            if (cond.bad())
                return cond;
        }
    }

    if (m_ctx.statistician)
    {
        if (dataSet != nullptr)
            m_ctx.statistician->analyze(somi::action::eventOutDicomObject, *dataSet);
    }

    return EC_Normal;
}

OFCondition scu::findSCU(DcmDataset& /*dset*/,
    const std::string& /*abstractSyntax*/,
    T_DIMSE_Priority /*priority*/,
    int /*cancelAfterNResponses*/,
    std::list<std::string>* /*overrideKeys*/,
    SomiDcmFindSCUCallback* /*callback*/)
{
    return EC_NotYetImplemented;
}

OFCondition scu::moveSCU(DIC_US /*moveMsgID*/,
    DcmDataset& /*query*/,
    const std::string& /*abstractSyntax*/,
    T_DIMSE_Priority /*priority*/,
    const std::string& /*moveDestination*/,
    SomiDcmMoveSCUCallback* /*callback*/)
{
    return EC_NotYetImplemented;
}

OFCondition scu::getSCU(DcmDataset& /*query*/,
    const std::string& /*abstractSyntax*/,
    T_DIMSE_Priority /*priority*/,
    SomiDcmGetSCUCallback* /*callback*/)
{
    return EC_NotYetImplemented;
}

OFCondition scu::store(DcmDataset& dataSet,
    uint64_t /*fileSize*/,
    E_TransferSyntax /*ixfer*/,
    T_DIMSE_DetectedCancelParameters* /*cancelParameters*/)
{
    std::unique_ptr<somi::data::object> mo = std::make_unique<somi::data::object>(&dataSet);

    OFCondition cond = prepareDataForTransfer(mo);
    if (cond.bad())
        return cond;

    if (mo == nullptr)
    {
        // сценарий удалил из контекста данные для отправки
        return DIMSE_BADDATA;
    }

    return EC_NotYetImplemented;
}

OFCondition scu::store(
    DcmFileFormat& dfile, uint64_t fileSize, E_TransferSyntax ixfer, T_DIMSE_DetectedCancelParameters* cancelParameters)
{
    DcmDataset* dset = dfile.getDataset();
    if (dset == nullptr)
        return EC_IllegalParameter;

    return store(*dset, fileSize, ixfer, cancelParameters);
}

OFCondition scu::storeFile(const std::string& fname, uint64_t* pFileSize, T_DIMSE_DetectedCancelParameters* cancelParameters)
/*
 * This function will read all the information from the given file,
 * figure out a corresponding presentation context which will be used
 * to transmit the information over the network to the SCP, and it
 * will finally initiate the transmission of all data to the SCP.
 *
 * Parameters:
 *   fname - [in] Name of the file which shall be processed.
 */
{
    /* read information from file. After the call to DcmFileFormat::loadFile(...) the information */
    /* which is encapsulated in the file will be available through the DcmFileFormat object. */
    /* In detail, it will be available through calls to DcmFileFormat::getMetaInfo() (for */
    /* meta header information) and DcmFileFormat::getDataset() (for data set information). */
    DcmFileFormat dcmff;
    OFCondition cond = dcmff.loadFile(fname);

    if (pFileSize)
        *pFileSize = 0;

    /* figure out if an error occured while the file was read*/
    if (cond.bad())
    {
        _somiVLOG_ERR("Bad DICOM file: %s: %s", fname.c_str(), cond.text());
        // нормализуем ошибку чтобы сократить количество вариантов
        return DIMSE_BADDATA;
    }

    uint64_t fileSize = OFStandard::getFileSize(fname);
    if (pFileSize)
        *pFileSize = fileSize;

    return store(dcmff, fileSize, EXS_Unknown, cancelParameters);
}

}
}