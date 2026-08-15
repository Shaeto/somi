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

#ifndef NSSOMI_PROPERTIES_CLASSES_CERTIFICATETABLE_H
#define NSSOMI_PROPERTIES_CLASSES_CERTIFICATETABLE_H

#include <somi/properties/table.h>
#include <somi/properties/certificateentry.h>

namespace somi
{

namespace props
{

namespace Classes
{

class CertificateTable : public Table<CertificateEntry, NumericIndex>
{
public:
    OFCondition create(entry_type& entry) const override;

private:
    OFCondition read_certificate_properties(entry_type& entry) const;
    OFCondition process_key_properties(entry_type& entry) const;
};

}

}
}
#endif  // NSSOMI_PROPERTIES_CLASSES_CERTIFICATETABLE_H
