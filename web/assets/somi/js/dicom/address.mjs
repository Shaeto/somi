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
