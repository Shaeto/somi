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

#ifndef NSSOMI_DCMQRDBS_H
#define NSSOMI_DCMQRDBS_H

#include <dcmtk/config/osconfig.h> /* make sure OS specific configuration is included first */
#include <dcmtk/ofstd/oftypes.h>

#include <somi/utils/list.h>

class DcmDataset;
class DcmTagKey;
class DcmElement;

/** this class describes the result of a database operation (for an
 *  incoming C-FIND, C-MOVE, C-GET or C-STORE request) in a format
 *  that can directly be communicated to the remote SCU in a DIMSE RSP message.
 *  An object of this class comprises a status field along with an
 *  optional dataset containing status detail information.
 */
class DcmQueryRetrieveDatabaseStatus
{
public:
    /** default constructor
     *  @param status initial DIMSE status, default is 0 (success).
     */
    DcmQueryRetrieveDatabaseStatus(Uint16 status = 0);

    /// copy constructor
    DcmQueryRetrieveDatabaseStatus(const DcmQueryRetrieveDatabaseStatus& org);

    /// destructor
    ~DcmQueryRetrieveDatabaseStatus();

    /// copy assignment operator
    DcmQueryRetrieveDatabaseStatus& operator=(const DcmQueryRetrieveDatabaseStatus& org);

    /// delete status detail, if any
    void deleteStatusDetail();

    /** return pointer to status detail object, then set status detail to NULL
     *  @return status detail, may be NULL
     */
    DcmDataset* extractStatusDetail();

    /** return pointer to status detail object
     *  @return status detail, may be NULL
     */
    DcmDataset* getStatusDetail();

    /// return status value
    Uint16 status() const
    {
        return status_;
    }

    /** set new status value
     *  @param s new status
     */
    void setStatus(Uint16 s)
    {
        status_ = s;
    }

    void putErrorComments(const std::string& errorMsg);
    void putOffendingElements(const DcmTagKey& tag);
    void putErrorElements(const DcmTagKey& tag);

    void putDataParams(somi::list&& params)
    {
        m_data_params = std::move(params);
    }

    const somi::list& getDataParams() const
    {
        return m_data_params;
    }

private:
    /// the status flag as defined for the various DIMSE services
    Uint16 status_;

    /// an optional DICOM dataset with status detail, may be NULL.
    DcmDataset* statusDetail_;

    /// дополнительные параметры объекта данных
    somi::list m_data_params;

    void addStatusDetail(const DcmElement& elem);
};

#endif