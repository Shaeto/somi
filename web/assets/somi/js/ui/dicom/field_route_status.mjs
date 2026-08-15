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

// Класс отображения DICOM поля (7D73,"NS SOMI",1033) в DOM

import { SomiUIDicomField } from "./field.mjs";
import { SomiUIViewStatus } from "../view.mjs";

class SomiUIStudyRouteStatusField extends SomiUIDicomField {
  constructor(field) {
    super(field);
  }

  render(pos = -1, locale) {
    // берём первое значение, если нет то считаем что исследование не послано
    const status = this.field.value(0, 0);
    return SomiUIViewStatus.routed(status, locale, "p-1 mb-1 rounded-2");
  }
}

export { SomiUIStudyRouteStatusField };
