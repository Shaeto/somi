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

class SomiScope {
  // список элементов пути области интереса
  #path;

  constructor(scope) {
    if (scope instanceof Array) {
      this.#path = Object.values(scope);
    } else {
      this.#path = [];
      for (const p of scope.match(/\w+/g)) {
        this.#path.push(p);
      }
    }
  }

  // возвращает полный путь области
  path() {
    return this.#path;
  }

  // вычисляет содержит ли данная область в себе проверяемую полностью
  // то есть somi:test:data has somi:test а вот somi !has somi:test
  has(scope) {
    const s = scope instanceof SomiScope ? scope : new SomiScope(scope);

    const path1 = this.path();
    const path2 = s.path();

    if (path1.length < path2.length) return false;

    let i = 0;
    for (; i < path1.length && i < path2.length; i++) {
      if (path1[i] !== path2[i]) return 0;
    }

    return i == path2.length;
  }

  // вычисляет содержит ли данная область в себе проверяемую
  // пример: somi:data содержит в себе somi:data и somi:data:dicom и somi:data:hl7
  // но не содержит somi
  contains(scope) {
    const s = scope instanceof SomiScope ? scope : new SomiScope(scope);

    const path1 = this.path();
    const path2 = s.path();

    if (path1.length > path2.length) return false;

    let i = 0;
    for (; i < path1.length && i < path2.length; i++) {
      if (path1[i] !== path2[i]) return 0;
    }

    return i == path1.length;
  }

  // проверяет на полное совпадение
  equals(scope) {
    const s = scope instanceof SomiScope ? scope : new SomiScope(scope);

    const path1 = this.path();
    const path2 = s.path();

    if (path1.length !== path2.length) return false;

    let i = 0;
    for (; i < path1.length && i < path2.length; i++) {
      if (path1[i] !== path2[i]) return 0;
    }

    return i == path1.length;
  }

  stringify() {
    return this.#path.join(":");
  }
}

class SomiRole {
  // область
  #scope;

  // разрешение
  #permission;

  constructor(scope, permission) {
    if (scope instanceof SomiScope) {
      this.#scope = scope;
    } else {
      const parts = scope.split(".");
      this.#scope = new SomiScope(parts[0]);
      if (parts.length === 2) {
        this.#permission = parts[1];
      }
    }

    if (permission !== undefined) this.#permission = permission;
  }

  // возвращает область интереса
  scope() {
    return this.#scope;
  }

  // возвращает уровень доступа
  permission() {
    return this.#permission;
  }

  // проверяет разрешает ли данная роль проверяемую
  allows(role) {
    const r = role instanceof SomiRole ? role : new SomiRole(role);

    if (!this.#scope.contains(r.scope())) return false;

    const permission = r.permission();

    const p = this.#permission;

    if (permission === "read") {
      return p === "read" || p === "write";
    }

    if (permission === "write") {
      return p === "write";
    }

    return false;
  }

  stringify() {
    return this.#scope.stringify() + "." + this.#permission;
  }
}

class SomiRoles {
  // массив ролей
  #roles;

  constructor(roles) {
    this.#roles = [];
    this.assign(roles);
  }

  assign(roles) {
    if (roles === undefined) return;

    if (roles instanceof Array) {
      // несколько ролей
      for (const r of roles) {
        if (r instanceof SomiRole) {
          this.#roles.push(r);
        } else {
          this.#roles.push(new SomiRole(r));
        }
      }
    } else {
      // одна роль
      if (roles instanceof SomiRole) {
        this.#roles.push(roles);
      } else {
        this.#roles.push(new SomiRole(roles));
      }
    }
  }

  // проверяет разрешает ли группа ролей проверяемую
  allows(role) {
    const r = role instanceof SomiRole ? role : new SomiRole(role);

    for (const m of this.#roles) {
      if (m.allows(r)) return true;
    }

    return false;
  }

  // для заданной области вычисляет максимальные права определенные состоянием данного класса (группой ролей)
  // возвращает объект:
  // { permission: "read/write/none", direct: true/false }
  // permission - существующий уровень доступа
  // direct - уровень доступа задан непосредственно существующей ролью а не наследован от вышестоящей
  check(scope) {
    let res = { permission: "none", direct: false };

    const s = scope instanceof SomiScope ? scope : new SomiScope(scope);

    const can_write = this.allows(new SomiRole(s, "write"));
    const can_read = this.allows(new SomiRole(s, "read"));

    if (can_write) {
      res.permission = "write";
    } else if (can_read) {
      res.permission = "read";
    }

    for (const m of this.#roles) {
      if (m.scope().equals(s)) {
        res.direct = true;
        break;
      }
    }

    return res;
  }
}

export { SomiScope, SomiRole, SomiRoles };
