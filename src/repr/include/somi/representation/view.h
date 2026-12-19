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

    void set_window(double _window_center, double _window_width)
    {
        has_window = true;
        window_center = _window_center;
        window_width = _window_width;
    }
    void set_viewport(unsigned long _vw, unsigned long _vh)
    {
        has_viewport = true;
        vw = _vw;
        vh = _vh;
    }

    bool has_viewport, has_window;
    unsigned long vw, vh;
    double window_center, window_width;
};

}
}
#endif