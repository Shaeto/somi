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

    void setImageParams(somi::list* params)
    {
        m_image_params = params;
    }
    somi::list* getImageParams()
    {
        return m_image_params;
    }

private:
    /// the status flag as defined for the various DIMSE services
    Uint16 status_;

    /// an optional DICOM dataset with status detail, may be NULL.
    DcmDataset* statusDetail_;

    somi::list* m_image_params;

    void addStatusDetail(const DcmElement& elem);
};

#endif