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