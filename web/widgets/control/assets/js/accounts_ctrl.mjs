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

// работа со списками ролей

import { SomiUIControl, SomiUIUtil } from "#somi/control.mjs";

class SomiUIAccounts extends SomiUIControl {
  // этот идентификатор задает базу для прочих подэлементов
  #base_ctrl_id;

  // список известных для добавления аккаунтов
  #dict_accs;

  // список состояний выбранных аккаунтов
  #accounts;

  // указывает на поле ввода прочих неизвестных нам аккаунтов
  #other_accs_ctrl_id;

  // dict_accs   - словарь всех аккаунтов
  // data_id     - идентификатор ячейки в хранилище для получения и сохранения списка выбранных аккаунтов
  // ctrl_id     - базовый идентификатор визуального элемента
  // options     - дополнительные параметры
  constructor(dict_accs, ctrl_id, options) {
    super(options);

    this.#base_ctrl_id = ctrl_id;
    this.#other_accs_ctrl_id = ctrl_id + "_other";

    this.#dict_accs = dict_accs;
    this.#accounts = {};
  }

  init() {
    super.init();
  }

  // читаем текущее состояние данных, подписываемся на события
  load(accounts) {
    this.#_set_accounts(accounts);
    this.#validate_state();
    this.#update_selected();
    this.#add_listeners();
    this.next(accounts);
  }

  // доступ до текущего словаря известных ролей
  dict_accs() {
    return this.#dict_accs;
  }

  // устанавливает текущее состояние выбора для одной роли
  toggle_role(acc, target) {
    if (this.is_readonly()) return;

    // на всякий случай проверяем
    if (!(acc in this.#dict_accs)) return;

    if (!(acc in this.#accounts)) {
      this.#accounts[acc] = { checked: target.checked };
    } else this.#accounts[acc].checked = target.checked;

    this.#validate_state();
    this.#update_accounts();
    this.#update_selected();
  }

  // проверяем список выбранных ролей
  #validate_state() {}

  #_set_accounts(accounts) {
    this.#accounts = {};

    if (accounts === undefined) return;

    // разворачиваем массив ролей и распределяем их по стандартным и прочим
    if (accounts instanceof Array) {
      let other_accounts = {};

      for (const a of accounts) {
        if (a in this.#dict_accs) {
          this.#accounts[a] = {};
          this.#accounts[a].checked = true;
        } else {
          other_accounts[a] = {};
        }
      }

      // роли нестандартные необходимо загрузить в элемент ввода предназначенный для этого
      let other_accounts_str = "";
      for (const r of Object.keys(other_accounts).sort()) {
        if (other_accounts_str.length) other_accounts_str += " ";
        other_accounts_str += r;
      }

      let elem = document.getElementById(this.#other_accs_ctrl_id);
      if (elem != null) {
        elem.value = other_accounts_str;
      }
    }
  }

  // регистрируем событие реакции на изменение статуса ролей
  #add_listeners() {
    if (this.is_readonly()) return;

    // проходим по словарю всех ролей
    for (const sid in this.#dict_accs) {
      // ищем управляющий элемент соответствующий ролей
      let elem = document.getElementById(this.#base_ctrl_id + "." + sid);

      if (elem == null)
        // ну нет так нет
        continue;

      elem.addEventListener("click", this);
    }

    let elem = document.getElementById(this.#other_accs_ctrl_id);
    if (elem != null) {
      elem.addEventListener("input", this);
    }
  }

  // централизованный метод обработки событий
  handleEvent(event) {
    if (event.type == "click") {
      let pref_id = this.#base_ctrl_id + ".";
      let target = event.target;
      while (target != null && target.id.indexOf(pref_id) !== 0) {
        target = target.parentElement;
      }
      let event_id = "";

      if (target != null) {
        event_id = target.id;
      }

      if (event_id.indexOf(pref_id) === 0) {
        let sid = target.id.substring(pref_id.length);
        this.toggle_role(sid, target);
      }
    } else if (event.type == "input") {
      if (event.target.id == this.#other_accs_ctrl_id) {
        this.#update_accounts();
      }
    }
  }

  // обновляет содержимое ячейки хранилища данных новым списком ролей
  #update_accounts() {

    if (this.is_readonly()) return;

    let accounts_data = [];

    // сначала собираем данные о стандартных ролях
    for (const a in this.#accounts) {
      const checked = this.#accounts[a].checked;

      if (!checked) continue;

      accounts_data.push(a);
    }

    // теперь собираем роли из элемента ввода нестандартных
    let elem = document.getElementById(this.#other_accs_ctrl_id);
    if (elem != null) {
      const other_accounts = elem.value.split(" ");
      for (const a of other_accounts) {
        let acc = a.trim();
        if (acc.length) accounts_data.push(acc);
      }
    }

    this.next(accounts_data);
  }

  // основная логика класса управления визуальным состоянием набора
  // проход по данным и установка состояния элементов выбора ролей
  #update_selected() {
    // проходим по словарю всех областей
    for (const a in this.#dict_accs) {
      // ищем управляющий элемент соответствующий роли
      let elem = document.getElementById(this.#base_ctrl_id + "." + a);
      // хмм, странно но его нет, ну что делать, пропускаем
      if (elem == null) continue;

      let checked = false;
      if (a in this.#accounts) checked = this.#accounts[a].checked;

      elem.checked = checked;
    }
  }
}

export { SomiUIAccounts };
