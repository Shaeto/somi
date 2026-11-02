/*!
 * SPDX-License-Identifier: AGPL-3.0-or-later
 *
 * Copyright 2026 Evgeny Sabelskiy <evgeny.sabelskiy@yandex.ru>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU Affero General Public License as
 * published by the Free Software Foundation, either version 3 of the
 * License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU Affero General Public License for more details.
 *
 * You should have received a copy of the GNU Affero General Public License
 * along with this program. If not, see <https://gnu.org>.
 */

import { SomiDataEntry } from "#somi/data/entry.mjs";

// базовый класс для записи
class entry extends SomiDataEntry {
  constructor(rec) {
    super(rec);
  }

  view_x509v3extensions(locale) {
    let s = "";
    for (const tag of Object.keys(this.rec.x509v3extensions).toSorted()) {
        let critical = false;
        for (const value of this.rec.x509v3extensions[tag]) {
            if (value === "critical") {
                critical = true;
                break;
            }
        }
        s += tag + ":";
        if (critical)
            s += " critical";
        s += "\r";
        for (const value of this.rec.x509v3extensions[tag]) {
            if (value !== "critical")
                s += "    " + value + "\r";
        }
    }
    return s;
  }
}

export { entry };
