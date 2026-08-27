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
 * Специализированный класс отображения данных связанных с понятием "хранилище" СОМИ
 */

import { somi } from "#somi/somiweb.mjs";
import { SomiUITable } from "#somi/ui/table/base.mjs";

class SomiUIDataTable extends SomiUITable {
  // уникальный идентификатор текущего выбранного хранилища
  #storage_name;

  // список необходимых классу свойств всех хранилищ
  #storages;

  constructor(table_id, storage_name, options = {}) {
    super(table_id, options);
    this.#storage_name = storage_name;
  }

  init() {
    super.init();

    // добавляем метку элемента выбора хранилища

    this.table.button().add(
      0,
      {
        className: "btn-sm",
        enabled: false,
        text: somi.locale.gettext("storage"),
      },
      false,
    );

    // добавляем кнопку выбора хранилища
    this.table.button().add(1, this.#make_select_storage_button());

    // подписываемся на список хранилищ
    somi.properties.table("storageTable").subscribe({
      onvalue: (data) => {
        const entries = data.value;
        const storages = [];
        for (let i = 0; i < entries.length; i++) {
          storages.push({ id: entries[i].id, name: entries[i].value.name, uid: entries[i].value.uid });
        }
        storages.sort(function (a, b) {
          return a.name.localeCompare(b.name);
        }); 
        this.#storages = storages;
        let current_storage = this.#storage_name;
        if (current_storage != null) {
          let found = false;
          for (const s of storages) {
            if (current_storage == s.name) {
              found = true;
              break;
            }
          }
          if (!found) current_storage = undefined;
        }
        if (current_storage == null && storages.length) current_storage = storages[0].name;

        if (current_storage != null && current_storage.length) this.storage = current_storage;
      },
      onerror: (error) => {
        console.log(error);
      },
    });
  }

  // создаёт структуру кнопки выбора хранилища
  #make_select_storage_button() {
    const split = [];
    if (Array.isArray(this.#storages)) {
      for (const s of this.#storages) {
        if (this.#storage_name != null && this.#storage_name !== s.name)
          split.push({
            className: "btn-sm",
            text: somi.locale.gettext("go to storage") + ": <b>" + s.name + "</b>",
            action: (e, dt, node, config) => {
              this.storage = s.name;
            },
          });
      }
    }
    return {
      className: "btn-sm btn-info",
      name: "storage",
      text: this.#storage_name ?? "---",
      enabled: false,
      titleAttr: somi.locale.gettext("Name of the currently selected storage"),
      split: split,
    };
  }

  // чтение текущего выбранного хранилища
  get storage() {
    return this.#storage_name;
  }

  // переключение активного хранилища
  set storage(name) {
    this.#storage_name = name;
    this.table.button(1).remove();
    this.table.button().add(1, this.#make_select_storage_button());
    this.search();
  }
}

export { SomiUIDataTable };
