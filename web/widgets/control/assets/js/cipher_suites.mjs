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

// работа со списками шифров на основе имени профиля

import { SomiUIControl } from "#somi/control.mjs";
import { SomiUIUtil } from "#somi/ui/util.mjs";

class SomiUICipherSuites extends SomiUIControl {
  // идентификатор элемента хранящего имя активного профиля
  #profile_ctrl_id;

  // этот идентификатор задает элемент хранящий список выбранных дополнительных шифров для отправки в форму
  // предполагается что идентификаторы чекбоксов сформированы от данного : <ciphers_ctrl_id>.<IANA_CIPHER_SUITE_NAME>
  // например <ciphers_ctrl_id>.TLS_RSA_WITH_3DES_EDE_CBC_SHA
  #ciphers_ctrl_id;

  // список всех возможных шифров
  #dict_cipher_suites;

  // объект хранящий список профилей и их шифров
  #dict_cipher_profiles;

  // текущий выбранный профиль
  #profile = "";

  // текущие выбранные шифры
  #selected_cipher_suites;

  // dict_cipher_suites - список IANA имен всех возможных шифров с которыми мы работаем, формат записи смотри в $SOMI::Const::Cipher::Suites
  // dict_cipher_profiles - список профилей, формат записи смотри в $SOMI::Const::Cipher::Profiles
  constructor(dict_cipher_suites, dict_cipher_profiles, profile_ctrl_id, ciphers_ctrl_id, options) {
    super(options);

    this.#profile_ctrl_id = profile_ctrl_id;
    this.#ciphers_ctrl_id = ciphers_ctrl_id;

    this.#dict_cipher_suites = dict_cipher_suites;

    // разворачиваем компактные записи списков шифров для каждого профиля в объекты
    this.#dict_cipher_profiles = dict_cipher_profiles;
    for (const p in this.#dict_cipher_profiles) {
      let h = {};
      if (this.#dict_cipher_profiles[p]["OPENSSL-SSLv3-TLSv12"].length) {
        for (const c of this.#dict_cipher_profiles[p]["OPENSSL-SSLv3-TLSv12"].match(/\w+/g)) {
          h[c] = 1;
        }
      }
      this.#dict_cipher_profiles[p]["OPENSSL-SSLv3-TLSv12"] = h;
      h = {};
      if (this.#dict_cipher_profiles[p]["OPENSSL-TLSv13"].length) {
        for (const c of this.#dict_cipher_profiles[p]["OPENSSL-TLSv13"].match(/\w+/g)) {
          h[c] = 1;
        }
      }
      this.#dict_cipher_profiles[p]["OPENSSL-TLSv13"] = h;
    }
  }

  init() {
    super.init();
  }

  load(ciphers) {
    // читаем текущее состояние данных, подписываемся на события
    let profile = SomiUIUtil.get(this.#profile_ctrl_id);

    this.#_set_cipher_suites(ciphers);
    this.#_set_profile(profile);

    this.#validate_state();

    this.#add_listeners();

    this.#update_selected();
    this.#update_view();

    this.next(ciphers);
  }

  set_profile(profile) {
    if (this.is_readonly()) return;

    this.#_set_profile(profile);

    this.#validate_state();
    this.#update_selected();
    this.#update_cipher_suites();
  }

  set_cipher_suites(ciphers) {
    if (this.is_readonly()) return;

    this.#_set_cipher_suites(ciphers);

    this.#validate_state();
    this.#update_selected();
  }

  // устанавливает текущее состояние выбора для одного шифра
  set_cipher(cipher, enabled, target) {
    if (this.is_readonly()) return;

    // на всякий случай проверяем
    if (!(cipher in this.#dict_cipher_suites)) return;

    this.#selected_cipher_suites[cipher] = enabled ? 1 : 0;

    if (!enabled && !this.#is_cipher_compatible(cipher)) {
      // запрещаем пользоваться несовместимым шифром ?
      // как он был включен до этого уже вопрос отдельный
      target.disabled = true;
    }

    this.#validate_state();
    this.#update_cipher_suites();
    this.#update_selected();
  }

  // проверяем список выбранных шифров на соответствие профилю
  #validate_state() {
    // проходим по словарю всех шифров
    for (const c in this.#dict_cipher_suites) {
      if (!this.#is_selected(c))
        // шифра в списка выбранных нет ну и ладно
        continue;

      // теперь проверяем и снимаем выбор для:
      // - несовместимых
      // - запрещенных (например в группе 1.3 если она выключена)

      if (!this.#is_cipher_compatible(c) || (!this.#is_tls13_enabled() && this.#is_tls13_cipher(c))) {
        if (c in this.#selected_cipher_suites) delete this.#selected_cipher_suites[c];
      }
    }

    if (this.#is_tls13_enabled()) {
      // TLS 1.3 группа не может быть пустой
      let flag = false;
      for (const c in this.#selected_cipher_suites) {
        if (this.#is_tls13_cipher(c) && this.#is_selected(c)) {
          flag = true;
          break;
        }
      }

      if (!flag) {
        for (const c in this.#dict_cipher_suites) {
          if (this.#is_tls13_cipher(c) && this.#is_cipher_in_profile(c)) {
            this.#selected_cipher_suites[c] = 1;
          }
        }
      }
    }
  }

  #_set_profile(profile) {
    this.#profile = profile;

    // проходим по словарю всех шифров и ставим цвета для дефолтных
    for (const c in this.#dict_cipher_suites) {
      // ищем элемент метки соответствующий шифру
      let elem = document.getElementById(this.#ciphers_ctrl_id + "." + c + ".label");
      if (elem == null) continue;

      if (this.#is_cipher_in_profile(c)) {
        elem.style.fontWeight = "bold";
      } else {
        elem.style.fontWeight = "initial";
      }
    }
  }

  #_set_cipher_suites(ciphers) {
    // разворачиваем исходный массив в хэш
    this.#selected_cipher_suites = {};

    if (ciphers === undefined) return;

    for (const c of ciphers) {
      this.#selected_cipher_suites[c] = 1;
    }
  }

  // регистрируем событие реакции на изменение статуса шифров и профиля
  #add_listeners() {
    let elem = document.getElementById(this.#profile_ctrl_id);
    if (elem != null) elem.addEventListener("change", this);

    // проходим по словарю всех шифров
    for (const c in this.#dict_cipher_suites) {
      // ищем управляющий элемент соответствующий шифру
      elem = document.getElementById(this.#ciphers_ctrl_id + "." + c);

      if (elem == null)
        // ну нет так нет
        continue;

      elem.addEventListener("change", this);
    }
  }

  // централизованный метод обработки событий
  handleEvent(event) {
    if (event.type == "change") {
      if (event.target.id == this.#profile_ctrl_id) {
        this.set_profile(event.target.value);
      } else {
        this.set_cipher(event.target.value, event.target.checked, event.target);
      }
    }
  }

  // обновляет содержимое элемента статуса
  #update_view() {
    let view_elem = document.getElementById(this.#ciphers_ctrl_id);
    if (view_elem == null) {
      // тревога
      return;
    }

    let v = "";

    // проходим по списку выбранного не включая TLS 1.3
    for (const c in this.#selected_cipher_suites) {
      if (!this.#is_tls13_cipher(c) && this.#is_selected(c)) {
        if (v.length) v += " ";
        v += "[" + c + "]";
      }
    }

    if (this.#is_tls13_enabled()) {
      // для TLS 1.3 проверяем соответствует ли то что выбрано дефолтному списку
      if (!this.#is_tls13_default_state()) {
        // состояние не соответствует дефолтному, ок, заполняем как есть
        for (const c in this.#selected_cipher_suites) {
          if (this.#is_tls13_cipher(c) && this.#is_selected(c)) {
            if (v.length) v += " ";
            v += "[" + c + "]";
          }
        }
      }
    }

    view_elem.innerText = v;
  }

  // посылает новые данные подписчикам
  #update_cipher_suites() {
    this.#update_view();

    if (this.is_readonly()) return;

    let s = [];

    // проходим по списку выбранного не включая TLS 1.3
    for (const c in this.#selected_cipher_suites) {
      if (!this.#is_tls13_cipher(c) && this.#is_selected(c)) {
        s.push(c);
      }
    }

    if (this.#is_tls13_enabled()) {
      // для TLS 1.3 проверяем соответствует ли то что выбрано дефолтному списку
      if (!this.#is_tls13_default_state()) {
        // состояние не соответствует дефолтному, ок, заполняем как есть
        for (const c in this.#selected_cipher_suites) {
          if (this.#is_tls13_cipher(c) && this.#is_selected(c)) {
            s.push(c);
          }
        }
      }
    }

    this.next(s);
  }

  // основная логика класса управления визуальным состоянием набора
  // проход по данным и установка состояния элементов выбора шифров
  #update_selected() {
    // проходим по словарю всех шифров
    for (const c in this.#dict_cipher_suites) {
      // ищем управляющий элемент соответствующий шифру
      let elem = document.getElementById(this.#ciphers_ctrl_id + "." + c);
      // хмм, странно но его нет, ну что делать, пропускаем
      if (elem == null) continue;

      // сначала разберемся с состоянием checked

      // проверяем выбран ли шифр пользователем ?
      if (this.#is_selected(c)) {
        // да, ставим отметку
        elem.checked = true;
      } else {
        // нет, в списке выбранных пользователем шифров его нет, остается только проверить по профилю
        if (!this.#is_tls13_cipher(c) && this.#is_cipher_in_profile(c)) {
          // есть в профиле как дефолтный
          elem.checked = true;
        } else {
          elem.checked = false;
        }
      }

      // теперь решаем что делать со статусом disabled

      if (this.is_readonly()) {
        elem.disabled = true;
        continue;
      }

      if (
        !this.#is_cipher_compatible(c) &&
        (!(c in this.#selected_cipher_suites) || !this.#selected_cipher_suites[c])
      ) {
        // шифр помечен как несовместимый и в данный момент не выбран, не даём его выбирать
        elem.disabled = true;
        continue;
      }

      if (this.#is_tls13_cipher(c)) {
        // если TLS 1.3 запрещён то выключаем все элементы этой группы
        if (!this.#is_tls13_enabled()) {
          elem.disabled = true;
        } else {
          // для включенного протокола TLS 1.3 всегда разрешаем свободу выбора потому что в dcmtk этот список "полуактивный"
          // и предполагает что список по умолчанию можно поменять
          elem.disabled = false;
        }
        continue;
      }

      // для прочих протоколов дефолтные шифры менять не разрешаем
      if (this.#is_cipher_in_profile(c)) {
        elem.disabled = true;
      } else {
        elem.disabled = false;
      }
    }
  }

  // проверяет относится ли шифр к группе протокола TLS 1.3
  #is_tls13_cipher(c) {
    return c in this.#dict_cipher_suites && this.#dict_cipher_suites[c]["version"] === "TLS 1.3";
  }

  // разрешает ли текущий профиль использование TLS 1.3
  #is_tls13_enabled() {
    return this.#profile in this.#dict_cipher_profiles && this.#dict_cipher_profiles[this.#profile]["TLSv13-ENABLED"];
  }

  #is_tls13_default_state() {
    for (const c in this.#dict_cipher_suites) {
      if (this.#is_tls13_cipher(c)) {
        if (
          (this.#is_cipher_in_profile(c) && !this.#is_selected(c)) ||
          (!this.#is_cipher_in_profile(c) && this.#is_selected(c))
        ) {
          // состояние не соответствует дефолтному
          return false;
        }
      }
    }
    return true;
  }

  // проверка содержит ли текущий профиль данный шифр по умолчанию
  #is_cipher_in_profile(c) {
    return (
      (this.#profile in this.#dict_cipher_profiles &&
        c in this.#dict_cipher_profiles[this.#profile]["OPENSSL-SSLv3-TLSv12"]) ||
      c in this.#dict_cipher_profiles[this.#profile]["OPENSSL-TLSv13"]
    );
  }

  // разрешено ли использовать шифр совместно с текущим профилем ?
  #is_cipher_compatible(c) {
    return (
      c in this.#dict_cipher_suites &&
      (!("compatibility" in this.#dict_cipher_suites[c]) ||
        !(this.#profile in this.#dict_cipher_suites[c]["compatibility"]) ||
        this.#dict_cipher_suites[c]["compatibility"][this.#profile])
    );
  }

  // название версии протокола шифра
  #cipher_version(c) {
    return this.#dict_cipher_suites[c]["version"];
  }

  // проверяет есть ли шифр в списке доп. выбранных
  #is_selected(c) {
    return c in this.#selected_cipher_suites && this.#selected_cipher_suites[c] ? true : false;
  }
}

export { SomiUICipherSuites };
