/*!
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

// базовый класс для записи

class entry {
  rec = {};

  constructor(rec) {
    if (rec !== undefined && rec !== null) {
      this.rec = rec;
    }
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
