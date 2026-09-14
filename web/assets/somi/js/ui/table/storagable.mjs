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
      onvalue: (entries) => {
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
