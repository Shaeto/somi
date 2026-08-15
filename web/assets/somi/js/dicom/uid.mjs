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

import * as uidcodes from "./uid/code.mjs";

// класс работы с UID

class SomiDicomUID {
  #uid;
  #enabled;

  constructor(str_uid, enabled) {
    this.#uid = SomiDicomUID.from_string(str_uid);
    if (this.#uid === undefined)
      return undefined;
    this.#enabled = enabled === undefined ? SomiDicomUID.enabled(str_uid) : enabled;
  }

  stringify(use_code = true) {
    return SomiDicomUID.to_string(this.#uid, this.#enabled, use_code);
  }

  get uid() {
    return this.#uid;
  }

  get enabled() {
    return this.#enabled;
  }

  enable() {
    this.#enabled = true;
    return this;
  }

  disable() {
    this.#enabled = false;
    return this;
  }

  /// статические методы для работы со строковой формой хранения UID

  // UID разрешен для использования ?
  static enabled(str) {
    if (str === undefined || str === null) return false;

    if (typeof str === "object") {
      if (!("uid" in str)) return false;
      return str["enabled"] ? true : false;
    }

    if (str.length === 0) return false;

    return str.charAt(0) === "_" ? false : true;
  }

  // получить идентификатор DICOM UID из строковой формы
  static from_string(str) {
    if (str === undefined || str === null) return undefined;

    let uid;

    if (typeof str === "object") {
      if (!("uid" in str)) return undefined;
      uid = str["uid"];
    } else {
      uid = str;
    }

    if (uid.length === 0) return undefined;

    if (uid.charAt(0) === "_") uid = uid.substring(1);

    if (uid.length < 4) {
      uid = uidcodes.CodeToUid[uid];
    }

    return uid;
  }

  // получить строковую форму DICOM UID
  static to_string(uid, enabled, use_code) {
    if (use_code) {
      const code = uidcodes.UidToCode[uid];
      if (code !== undefined)
        return enabled ? code : ('_' + code);
    }

    return enabled ? uid : ('_' + uid);
  }
}

export { SomiDicomUID };
