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

/**
 * Класс отображения номера записи в отдельной колонке
 */

import { SomiUITableColumn } from "./column.mjs";

class SomiUIRecordNumberTableColumn extends SomiUITableColumn {

  constructor(title, options = {}) {
    super(undefined, title, options);
  }

  get searchable() {
    return false;
  }

  get orderable() {
    return false;
  }

  definition() {
    let def = super.definition();
    def["width"] = "1%";
    return def;
  }

  render(data, type, row, meta, locale) {
    return meta.row + meta.settings._iDisplayStart + 1;
  }
}

export { SomiUIRecordNumberTableColumn };
