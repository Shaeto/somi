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

#ifndef NSSOMI_DICOM_FILEFO_H
#define NSSOMI_DICOM_FILEFO_H

#include <dcmtk/dcmdata/dcfilefo.h>

namespace somi
{

namespace dicom
{

// копия класса DCMTK DcmFileFormat с возможностью оперировать внешними данные без их копирования
// внимание, предназначен для использования в локальных областях видимости
class DcmFileFormatHolder : public DcmFileFormat
{
public:
    // инициализируем оригинальный DcmFileFormat передавая ему указатель на набор данных
    // который будет вставлен как 2й по счету DcmItem секвенции
    DcmFileFormatHolder(DcmDataset* dataset) : DcmFileFormat(dataset, OFFalse), m_pDataSet(dataset)
    {
    }

    ~DcmFileFormatHolder() override
    {
        if (m_pDataSet != nullptr)
        {
            // забираем данные обратно, они удаляются из секвенции без разрушения
            remove(m_pDataSet);
        }
    }

private:
    // копия указателя для корректного удаления его из секвенции в деструкторе
    DcmDataset* m_pDataSet;
};

}
}
#endif  /// NSSOMI_DICOM_FILEFO_H