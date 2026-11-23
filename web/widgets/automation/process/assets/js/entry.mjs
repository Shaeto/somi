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

import { SomiViewType, SomiViewUnit } from "#somi/view.mjs";
import { SomiDataEntry } from "#somi/data/entry.mjs";

// базовый класс для записи
class entry extends SomiDataEntry {
  constructor(rec) {
    super(rec);
  }

  // отключено (_), отображает время события
  // как расстояние до него от текущего времени
  ['_view_last-start'](locale) {
    if (!("last-start" in this.rec) || this.rec["last-start"] === null)
      return "---";
    const now_time = Math.floor(new Date().getTime() / 1000);
    const event_time = Math.floor(new Date(this.rec["last-start"]).getTime() / 1000);
    if (now_time == event_time) {
        return "just now";
    }
    if (now_time > event_time) {
        return SomiViewUnit.period(now_time - event_time, locale);
    }
    return SomiViewUnit.datetime(this.rec["last-start"], locale);
  }
}

export { entry };
