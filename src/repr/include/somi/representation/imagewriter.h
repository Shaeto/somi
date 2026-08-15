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

#ifndef NSSOMI_REPR_IMAGE_H
#define NSSOMI_REPR_IMAGE_H

#include <somi/representation/base.h>

#include <dcmtk/dcmdata/dcfilefo.h>

class DicomImage;

namespace somi
{
namespace repr
{

class DicomImageWriter : public Writer
{
public:
    DicomImageWriter(DcmFileFormat& source);

    DicomImageWriter(const DicomImageWriter& that) = default;

    OFCondition write(std::ostream& output) override;

    void set_frame(int frame);
    void set_frames(std::vector<int> frames);
    void set_window(float window_center, float window_width);
    void set_viewport(int vw, int vh);
    void set_viewport(int vw, int vh, int sx, int sy, int sw, int sh);

protected:
    virtual OFCondition image(DicomImage& di, std::ostream& output) = 0;

private:
    DcmFileFormat* m_source;
    std::vector<int> m_frames;
    int m_vw, m_vh, m_sx, m_sy, m_sw, m_sh;
    bool m_has_window;
    float m_window_center, m_window_width;
};

}
}
#endif