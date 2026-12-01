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

// всякое полезное
class SomiUIUtil {
  constructor() {}

  static encodeHTMLEntities(str) {
    return String(str)
      .replace(/&/g, "&amp;")
      .replace(/</g, "&lt;")
      .replace(/>/g, "&gt;")
      .replace(/"/g, "&quot;")
      .replace(/'/g, "&#39;");
  }

  // установка текущего значения элемента
  static set(id, value, localized_value) {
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

    if (localized_value === undefined) localized_value = value;

    if (elem.tagName == "SELECT") {
      return this.#select_single(elem, localized_value);
    } else if (elem.tagName == "INPUT") {
      if (elem.type === "checkbox") {
        elem.checked = value ? true : false;
      } else {
        elem.value = localized_value;
      }
    } else if (elem.tagName == "TEXTAREA") {
      elem.value = localized_value;
    } else if (elem.tagName == "DIV") {
      elem.innerHTML = localized_value;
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

export { SomiUIUtil };
