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

import { somi } from "#somi/somiweb.mjs";
import { SomiObservableValue } from "./subscription.mjs";

// общие классы и методы управляющих элементов

// базовый класс для UI элементов
class SomiUIControl extends SomiObservableValue {
  // опциональный идентификатор
  #id;
  // атрибут указывающий на то что мы хотим запретить изменение данных
  #readonly = false;
  // атрибут указывающий на абсолютную необходимость данных
  #required = false;
  // флаг состояния инициализации
  #initialized = false;

  // опциональные свойства объекта
  #options = {};

  constructor(options) {
    super();

    if (options !== undefined && options !== null) {
      this.#readonly = "readonly" in options ? options["readonly"] : false;
      this.#required = "required" in options ? options["required"] : false;
      if ("id" in options) this.#id = options.id;
      this.#options = options;
    }
  }

  init() {
    if (this.#initialized) return false;

    this.#initialized = true;
    return true;
  }

  is_readonly() {
    return this.#readonly;
  }

  is_required() {
    return this.#required;
  }

  get id() {
    return this.#id;
  }

  set id(value) {
    this.#id = value;
  }

  option(name, value) {
    if (value != null) {
      this.#options[name] = value;
      return this;
    }

    if (this.#options == null)
      return undefined;
    return this.#options[name];
  }

  // установка фокуса пользовательского ввода на элемент
  focus() {
    return this;
  }

  // проверка верности содержимого элемента
  checkValidity() {
    return true;
  }
}

// всякое полезное
class SomiUIUtil {
  constructor() {}

  // установка текущего значения элемента
  static set(id, value) {
    // данные элемента могут базироваться в одном из двух мест
    // 1. реестр источников данных
    // 2. поле значения элемента ввода

    // сначала пытаемся проверить не в реестр ли нужно положить значение
    if (typeof value === "object" || somi.stash.exists(id)) {
      somi.stash.add(id, value);
      return;
    }

    // теперь ищем элемент
    let elem = document.getElementById(id);

    if (elem == null) return;

    if (elem.tagName == "SELECT") {
      return this.#select_single(elem, value);
    } else if (elem.tagName == "INPUT") {
      if (elem.type === "checkbox") {
        elem.checked = value ? true : false;
      } else {
        elem.value = value;
      }
    } else if (elem.tagName == "TEXTAREA") {
      elem.value = value;
    } else if (elem.tagName == "DIV") {
      elem.innerHTML = value;
    }
  }

  // получение значения элемента
  static get(id) {
    if (somi.stash.exists(id)) {
      return somi.stash.get(id);
    }

    let elem = document.getElementById(id);

    if (elem == null) return;

    if (elem.tagName == "SELECT") {
      return elem[elem.selectedIndex].value;
    } else if (elem.tagName == "INPUT") {
      if (elem.type === "checkbox") {
        return elem.checked;
      }
      return elem.value;
    } else if (elem.tagName == "TEXTAREA") {
      return elem.value;
    } else if (elem.tagName == "DIV") {
      return elem.innerText;
    }
  }

  // поиск и выбор по значению единственного активного элемента выпадающего списка
  static #select_single(control, value) {
    if (typeof value == "boolean") value = value ? "true" : "false";

    for (let i = 0; i < control.options.length; i++) {
      if (control.options[i].value == value) {
        control.selectedIndex = i;
        return;
      }
    }

    let before;
    for (let i = 0; i < control.options.length; i++) {
      if (control.options[i].value <= value) {
        before = i;
        break;
      }
    }
    // если мы ничего не нашли то что делать - добавляем новый элемент
    control.add(new Option(value, value), before);
    control.selectedIndex = control.options.length - 1;
  }

  // прикрепление onclick обработчика позволяющего копировать текст в буфер обмена
  // ко всем элементам имеющих атрибут data-somi-copy="<source id>"
  // если container_id не указан то элементы ищутся по всему документу
  static init_copy_buttons(container_id) {
    const container = container_id ? document.getElementById(container_id) : document;
    if (container) {
      for (const b of container.querySelectorAll("[data-somi-copy]")) {
        b.addEventListener("click", async (event) => {
          const src_id = event.target.getAttribute("data-somi-copy");
          if (src_id) {
            const input = document.getElementById(src_id);
            if (input && input.value.length) {
              try {
                await navigator.clipboard.writeText(input.value);
                alert(somi.locale.gettext("Text copied to clipboard!"));
              } catch (err) {
                console.error("Failed to copy text: ", err);
              }
            }
          }
        });
      }
    }
  }
}

export { SomiUIControl, SomiUIUtil };
