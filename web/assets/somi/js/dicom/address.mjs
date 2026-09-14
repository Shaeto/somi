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

// класс работы с адресами DICOM устройств

import { SomiAddress } from "../address.mjs";

class SomiDicomAddress extends SomiAddress {
  constructor(url) {
    super(url);
  }

  // AE хранится как первый элемент пути
  get ae() {
    if (this.path !== undefined && this.path.length) {
      switch (this.protocol) {
        case "*":
        case "anydicomnet":
        case "dicom":
        case "dicoms":
          const a = this.path.split("/");
          if (a.length > 1) return a[1];
      }
    }
    return "";
  }

  set ae(value) {
    this.path = "/" + value;
    return this;
  }

  toString(options = {}) {
    return super.toString(options);
  }
}

export { SomiDicomAddress };
