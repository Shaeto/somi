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

#ifndef NSSOMI_REPR_DICOMVIEW_H
#define NSSOMI_REPR_DICOMVIEW_H

namespace somi
{
namespace repr
{

class DicomDocumentView
{
public:
    DicomDocumentView() : has_viewport(false), has_window(false), vw(0), vh(0), window_center(0), window_width(0)
    {
    }

    void set_window(float _window_center, float _window_width)
    {
        has_window = true;
        window_center = _window_center;
        window_width = _window_width;
    }
    void set_viewport(int _vw, int _vh)
    {
        has_viewport = true;
        vw = _vw;
        vh = _vh;
    }

    bool has_viewport, has_window;
    unsigned int vw, vh;
    float window_center, window_width;
};

}
}
#endif