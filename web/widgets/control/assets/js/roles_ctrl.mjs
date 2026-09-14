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
import { SomiRole, SomiRoles } from "./scopes.mjs";

class SomiUIRoles extends SomiUIControl {
  // этот идентификатор задает базу для прочих подэлементов
  #base_ctrl_id;

  // указывает на поле ввода прочих ролей
  #other_roles_ctrl_id;

  // список всех возможных областей доступа
  #dict_scopes;

  // список состояний выбранных ролей
  #roles;

  // dict_scopes - словарь стандартных областей
  // data_id     - идентификатор ячейки в хранилище для получения и сохранения списка ролей
  // ctrl_id     - базовый идентификатор визуального элемента
  // options     - дополнительные параметры
  constructor(dict_scopes, ctrl_id, options) {
    super(options);

    this.#base_ctrl_id = ctrl_id;
    this.#other_roles_ctrl_id = ctrl_id + "_other";

    this.#dict_scopes = dict_scopes;
    this.#roles = {};
  }

  init() {
    super.init();
  }

  // читаем текущее состояние данных, подписываемся на события
  load(roles) {
    this.#_set_roles(roles);

    this.#validate_state();
    this.#update_selected();

    this.#add_listeners();
    this.next(roles);
  }

  // доступ до текущего словаря известных ролей
  dict_scopes() {
    return this.#dict_scopes;
  }

  set_roles(roles) {
    if (this.is_readonly()) return;

    this.#_set_roles(roles);

    this.#validate_state();
    this.#update_roles();
    this.#update_selected();
  }

  // устанавливает текущее состояние выбора для одной роли
  toggle_role(scope, target) {
    if (this.is_readonly()) return;

    // на всякий случай проверяем
    if (!(scope in this.#dict_scopes)) return;

    const permission = target.value;

    if (!this.#is_role_selectable(scope, permission)) return;

    if (!(scope in this.#roles)) {
      this.#roles[scope] = { permission: permission };
    } else this.#roles[scope].permission = permission;

    this.#validate_state();
    this.#update_roles();
    this.#update_selected();
  }

  // проверяем список выбранных ролей
  #validate_state() {}

  #_set_roles(roles) {
    this.#roles = {};

    if (roles === undefined) return;

    // разворачиваем массив ролей и распределяем их по стандартным и прочим
    if (roles instanceof Array) {
      let other_roles = {};

      for (const r of roles) {
        const role = new SomiRole(r);
        const s = role.scope().stringify();

        if (s in this.#dict_scopes) {
          this.#roles[s] = {};
          this.#roles[s].permission = role.permission();
        } else {
          other_roles[r] = {};
        }
      }

      // роли нестандартные необходимо загрузить в элемент ввода предназначенный для этого
      let other_roles_str = "";
      for (const r of Object.keys(other_roles).sort()) {
        if (other_roles_str.length) other_roles_str += " ";
        other_roles_str += r;
      }

      let elem = document.getElementById(this.#other_roles_ctrl_id);
      if (elem != null) {
        elem.value = other_roles_str;
      }
    }
  }

  // регистрируем событие реакции на изменение статуса ролей
  #add_listeners() {
    if (this.is_readonly()) return;

    // проходим по словарю всех ролей
    for (const sid in this.#dict_scopes) {
      // ищем управляющий элемент соответствующий ролей
      let elem = document.getElementById(this.#base_ctrl_id + "." + sid);

      if (elem == null)
        // ну нет так нет
        continue;

      elem.addEventListener("click", this);
    }

    let elem = document.getElementById(this.#other_roles_ctrl_id);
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
      if (event.target.id == this.#other_roles_ctrl_id) {
        this.#update_roles();
      }
    }
  }

  // посылаем новые данные подписчикам
  #update_roles() {
    if (this.is_readonly()) return;

    let roles_data = [];

    // сначала собираем данные о стандартных ролях
    for (const r in this.#roles) {
      const permission = this.#roles[r].permission;

      if (permission === undefined || (permission !== "read" && permission !== "write")) continue;

      roles_data.push(r + "." + permission);
    }

    // теперь собираем роли из элемента ввода нестандартных
    let elem = document.getElementById(this.#other_roles_ctrl_id);
    if (elem != null) {
      const other_roles = elem.value.split(" ");
      for (const r of other_roles) {
        let role = r.trim();
        if (role.length) roles_data.push(role);
      }
    }

    this.next(roles_data);
  }

  // основная логика класса управления визуальным состоянием набора
  // проход по данным и установка состояния элементов выбора ролей
  #update_selected() {
    // конструируем выбранный набор ролей
    let roles = new SomiRoles();
    for (const r in this.#roles) {
      const permission = this.#roles[r].permission;

      if (permission === undefined || (permission !== "read" && permission !== "write")) continue;

      roles.assign(new SomiRole(r, permission));
    }

    // проходим по словарю всех областей
    for (const s in this.#dict_scopes) {
      // ищем управляющий элемент соответствующий роли
      let elem = document.getElementById(this.#base_ctrl_id + "." + s);
      // хмм, странно но его нет, ну что делать, пропускаем
      if (elem == null) continue;

      let rc = roles.check(s);
      if (rc.permission === "write") {
        if (elem.value !== rc.permission) {
          elem.value = rc.permission;
        }
        elem.style.fontWeight =
          rc.direct && s in this.#roles && this.#roles[s].permission === rc.permission ? "bold" : "initial";
      } else if (rc.permission === "read") {
        if (elem.value !== rc.permission) {
          elem.value = rc.permission;
        }
        elem.style.fontWeight =
          rc.direct && s in this.#roles && this.#roles[s].permission === rc.permission ? "bold" : "initial";
      } else if (rc.permission === "none") {
        if (elem.value !== rc.permission) {
          elem.value = rc.permission;
        }
        elem.style.fontWeight = "initial";
      }
    }
  }

  #is_role_selectable(scope, permission) {
    return true;
  }
}

export { SomiUIRoles };
