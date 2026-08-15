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
