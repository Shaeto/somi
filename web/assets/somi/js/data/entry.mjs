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

// базовый класс для записи данных, используется в UI
class SomiDataEntry {
  rec = {};

  constructor(rec) {
    if (rec !== undefined && rec !== null) {
      this.rec = rec;
    }
  }

  update(new_rec) {
    for (const key of Object.keys(new_rec)) {
      this.rec[key] = new_rec[key];
    }
  }
}

export { SomiDataEntry };
