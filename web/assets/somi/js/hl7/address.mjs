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

// класс работы с адресами HL7 устройств

import { SomiAddress } from "../address.mjs";

class SomiHL7Address extends SomiAddress {
  constructor(url) {
    super(url);
  }

  toString(options = {}) {
    let opts = { ...options };
    opts["path"] = false;
    opts["query"] = false;
    opts["fragment"] = false;

    return super.toString(opts);
  }
}

export { SomiHL7Address };
