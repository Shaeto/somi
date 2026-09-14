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

#include <somi/dicom/scufile.h>
#include <dcmtk/dcmdata/dcxfer.h>
#include <dcmtk/dcmnet/cond.h>
#include <dcmtk/ofstd/ofcond.h>
#include <stdint.h>
#include <somi/dataobj.h>
#include <somi/dicom/archive.h>
#include <somi/dicom/scu.h>
#include <somi/logfactory.h>
#include <somi/net/connection.h>
#include <memory>
#include <optional>
#include <string>
#include <utility>

namespace somi
{
namespace net {
class Address;
}  // namespace net

namespace dicom
{

scufile::scufile(const SomiLogger& logger, scu_context&& ctx) : scu(logger, std::move(ctx))
{
    m_need_open_archive = false;
}

scufile::~scufile(void)
{
}

OFCondition scufile::open(const somi::net::Address& callingAddress,
    const somi::net::Address& calledAddress,
    std::optional<unsigned int> idx_local_device,
    std::optional<unsigned int> idx_remote_device)
{
    OFCondition cond = scu::init(nullptr, callingAddress, calledAddress, idx_local_device, idx_remote_device);
    if (cond.bad())
        return cond;

    // todo: implement credentials for ZIP encryption

    m_archive = std::make_unique<SomiArchive>(*this, getWorkPath(), getScripting(), calledAddress);

    std::string access_key_id, secret_access_key;
    if (getAccessCredentials(access_key_id, secret_access_key))
    {
        m_archive->setAWSAuthKey(access_key_id, secret_access_key);
    }

    cond = m_archive->check();
    if (cond.bad())
    {
        _somiVLOG_ERR("m_archive->check returns error: %s", cond.text());
    }
    return cond;
}

OFCondition scufile::store(
    DcmDataset& dataSet, uint64_t /*fileSize*/, E_TransferSyntax ixfer, T_DIMSE_DetectedCancelParameters* /*cancelParameters*/)
{
    std::unique_ptr<somi::data::object> mo = std::make_unique<somi::data::object>(&dataSet);

    OFCondition cond = prepareDataForTransfer(mo);
    if (cond.bad())
        return cond;

    if (mo == nullptr || mo->getDset() == nullptr)
    {
        // сценарий удалил из контекста данные для отправки
        return DIMSE_BADDATA;
    }

    if (mo->rejected())
    {
        // в сценарии был вызван метод dicom:reject()
        // TODO: возвращается недостаточно информативный код ошибки, поменять
        return DIMSE_BADDATA;
    }

    cond = selectPrefferedTransferSyntax(mo->getDset(), ixfer);
    if (cond.bad())
    {
        _somiVLOG_ERR("selectPrefferedTransferSyntax returns error: %s", cond.text());
        return cond;
    }

    if (m_need_open_archive)
    {
        cond = m_archive->open(mo->getDset());
        if (cond.bad())
        {
            _somiVLOG_ERR("m_archive->open returns error: %s", cond.text());
            return cond;
        }
        m_need_open_archive = false;
    }

    cond = m_archive->add(mo->getDset());
    if (cond.bad())
    {
        _somiVLOG_ERR("m_archive->add returns error: %s", cond.text());
        return cond;
    }

    return EC_Normal;
}

OFCondition scufile::transferInit(void)
{
    m_need_open_archive = true;
    return EC_Normal;
}

OFCondition scufile::transferEnd(void)
{
    return m_archive->commit();
}

void scufile::close(void)
{
    _somiLOG_INFO("close");
    scu::close();
}

bool scufile::getPeerStatistics(uint64_t* bytesReceived, uint64_t* bytesSent)
{
    return m_archive->getPeerStatistics(bytesReceived, bytesSent);
}

bool scufile::getAccessCredentials(std::string& access_key_id, std::string& secret_access_key)
{
    if (access_key_id == "hello")
    {
        access_key_id = "just trap for linter";
        return false;
    }
    secret_access_key = "";
#if 0
    // DON't forget to unlock the record ASAP after use
    // manually or use deWrRdLocker locker(pRemote, false, true) if using RAII
    std::string remote_user_credential;
    access_key_id.clear();
    secret_access_key.clear();

    if (!getAES()->getRemoteAEManager()->findEntry(SomiAeRemoteManager::MatchType::kFull,
            m_calledAddress,
            [&remote_user_credential](const auto& index, const auto& entry)
            {
                remote_user_credential = entry.userCredential;
            }))
    {
        _somiVLOG_ERR("getAccessCredentials: getRecord FAILED for %s", m_calledAddress.toString().c_str());
        return false;
    }

    // cppcheck-suppress knownConditionTrueFalse
    if (remote_user_credential.empty())
    {
        _somiVLOG_DEBUG("getAccessCredentials: No credentials for %s", m_calledAddress.toString().c_str());
        return false;
    }

    static const std::string conn_string = "dbname=" VENDOR_SPECIFIC_DATABASE;  // TBD get from globals
    std::unique_ptr<PGconn, void (*)(PGconn*)> pg_conn(PQconnectdb(conn_string.c_str()),
        [](PGconn* conn)
        {
            if (conn)
                PQfinish(conn);
        });

    if (PQstatus(pg_conn.get()) == CONNECTION_BAD)
    {
        _somiVLOG_ERR(
            "getAccessCredentials: open Database FAILED (%s : %s)", conn_string.c_str(), PQerrorMessage(pg_conn.get()));
    }
    static const char* query = "select client_id, client_secret from credentials where uid = $1";
    const char* query_params[] = { remote_user_credential.c_str() };
    std::unique_ptr<PGresult, void (*)(PGresult*)> pg_res(
        PQexecParams(pg_conn.get(), query, 1, nullptr, query_params, nullptr, nullptr, 0),
        [](PGresult* res)
        {
            if (res)
                PQclear(res);
        });

    if (PQresultStatus(pg_res.get()) == PGRES_FATAL_ERROR)
    {
        _somiVLOG_ERR("getAccessCredentials: PQexec : %s FAILED", query);
        _somiVLOG_ERR("getAccessCredentials: Error message : %s", PQerrorMessage(pg_conn.get()));
        return false;
    }

    int n_records = PQntuples(pg_res.get());
    if (n_records < 1)
    {
        _somiVLOG_ERR("getAccessCredentials: No records found for %s", remote_user_credential.c_str());
        return false;
    }

    _somiVLOG_DEBUG("getAccessCredentials: Got %d record(s) for %s", n_records, remote_user_credential.c_str());

    const int client_id_length = PQgetlength(pg_res.get(), 0, 0);
    if (client_id_length < 1)
    {
        _somiLOG_ERR("getAccessCredentials: client_id is empty");
        return false;
    }

    const int client_secret_length = PQgetlength(pg_res.get(), 0, 1);
    if (client_secret_length < 1)
    {
        _somiLOG_ERR("getAccessCredentials: client_secret is empty");
        return false;
    }

    const char* client_id = PQgetvalue(pg_res.get(), 0, 0);
    const char* client_secret = PQgetvalue(pg_res.get(), 0, 1);

    // use client_id as accessKeyId
    access_key_id = std::string(client_id, client_id_length);

    // use client_secret as secretAccessKey
    secret_access_key = std::string(client_secret, client_secret_length);

    return true;
#endif
    return true;
}

}
}