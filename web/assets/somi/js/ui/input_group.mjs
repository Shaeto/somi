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

// создание bootstrap группы элементов ввода данных
class SomiUIInputGroup {
  // ссылка на Document
  #document;
  // свойство
  #container;

  constructor(doc, cont) {
    this.#document = doc;
    this.#container = cont;
  }

  // удалить все элементы группы расположенные после after_id
  // если after_id не указан то удаляет всё
  truncate(after_id, including = false) {
    let element = null;

    let parent;

    if (after_id !== undefined && after_id !== null) {
      const after_element = this.document.getElementById(after_id);

      if (after_element !== null) {
        if (!including) {
          element = after_element.nextSibling;
          if (element !== null) {
            // нельзя удалять <ul> после выпадающей кнопки
            if ("dropdown" == after_element.getAttribute("data-bs-toggle")) element = element.nextSibling;
          }
        } else element = after_element;

        if (element !== null) parent = element.parentNode;
      }
    } else {
      parent = this.container;
      element = parent.firstChild;
    }

    while (element !== null) {
      const elem_ = element.nextSibling;
      parent.removeChild(element);
      element = elem_;
    }
    return this;
  }

  // добавляет текстовый элемент <span>
  appendText(text, properties = {}) {
    let span = this.document.createElement("span");

    if ("id" in properties) span.id = properties.id;

    span.className = "input-group-text";
    this.#classes(span, properties);

    span.innerHTML = text;

    this.#events(span, properties);

    this.container.appendChild(span);

    return this;
  }

  // добавляет строку ввода
  appendInput(value, properties = {}) {
    const disabled = "disabled" in properties && properties.disabled;
    const required = "required" in properties && properties.required;

    let element = this.document.createElement("input");

    if ("id" in properties) element.id = properties.id;

    element.className = "form-control";
    this.#classes(element, properties);

    if (disabled) element.setAttribute("disabled", "");

    if (required) element.setAttribute("required", "");

    if ("placeholder" in properties) element.setAttribute("placeholder", properties.placeholder);

    if ("pattern" in properties) element.setAttribute("pattern", properties.pattern);

    if (value !== undefined && value !== null) element.value = value;

    this.#events(element, properties);

    this.container.appendChild(element);

    return this;
  }

  // добавляет зону ввода (textarea)
  appendInputArea(value, properties = {}) {
    const disabled = "disabled" in properties && properties.disabled;
    const required = "required" in properties && properties.required;

    let element = this.document.createElement("textarea");

    if ("id" in properties) element.id = properties.id;

    element.className = "form-control";
    this.#classes(element, properties);

    if (disabled) element.setAttribute("disabled", "");

    if (required) element.setAttribute("required", "");

    if ("placeholder" in properties) element.setAttribute("placeholder", properties.placeholder);

    if ("pattern" in properties) element.setAttribute("pattern", properties.pattern);

    if (value !== undefined && value !== null) element.value = value;

    this.#events(element, properties);

    this.container.appendChild(element);

    return this;
  }

  // добавляет выпадающее меню
  appendDropdown(title, list, properties) {
    const disabled = "disabled" in properties && properties.disabled;

    let btn = this.document.createElement("button");
    if ("id" in properties) btn.id = properties.id;
    btn.innerText = title;
    btn.className = "btn dropdown-toggle";
    this.#classes(btn, properties);

    btn.setAttribute("type", "button");
    btn.setAttribute("data-bs-toggle", "dropdown");
    btn.setAttribute("aria-expanded", false);
    if (disabled) btn.setAttribute("disabled", "");

    let ul = this.document.createElement("ul");
    ul.className = "dropdown-menu";

    for (const lip of list) {
      const li = this.document.createElement("li");
      if ("divider" in lip) {
        const hr = this.document.createElement("hr");
        hr.className = "dropdown-divider";
        li.appendChild(hr);
      } else {
        const a = this.document.createElement("a");
        a.className = "dropdown-item";

        if ("value" in lip) a.setAttribute("data-somi-value", lip.value);

        if (!disabled) this.#events(a, properties);

        if ("explanation" in lip) {
          a.className += " d-flex justify-content-between align-items-start";
          let d1_ = this.document.createElement("div");
          d1_.className = "ms-2 me-auto";
          let d2_ = this.document.createElement("div");
          d2_.className = "fw-bold";
          d2_.innerHTML = lip.description;
          d1_.appendChild(d2_);
          d1_.innerHTML += lip.explanation;
          a.appendChild(d1_);
        } else {
          a.innerHTML = lip.description;
        }
        li.appendChild(a);
      }
      ul.appendChild(li);
    }

    this.container.appendChild(btn);
    this.container.appendChild(ul);

    return this;
  }

  // получить ссылку на Document
  get document() {
    return this.#document;
  }

  // получить ссылку на контейнер (div) всех элементов группы
  // если есть необходимость (ссылка пока отсутствует) и возможность (указан parent_id) - контейнер создается
  get container() {
    if (typeof this.#container === "object" && Object.hasOwn(this.#container, "appendChild")) return this.#container;

    if (typeof this.#container === "object" && this.#container !== null) {
      const cont_id = this.#container["id"];
      if (cont_id !== undefined && cont_id !== null && cont_id.length !== 0) {
        const cont = this.document.getElementById(cont_id);
        if (cont !== null) return cont;
      }

      const parent_id = this.#container["parent_id"];
      if (parent_id === undefined || parent_id === null || parent_id.length === 0) return null;

      const parent = this.document.getElementById(parent_id);
      if (parent === null) return null;

      const cont = this.document.createElement("div");
      if (cont_id !== undefined && cont_id !== null && cont_id.length !== 0) cont.id = cont_id;
      cont.className = "input-group";
      cont.classList.add("mb-3");

      parent.appendChild(cont);

      this.#container = cont;
      return this.#container;
    }

    const cont_id = this.#container;
    if (cont_id === undefined || cont_id === null || cont_id.length === 0) return null;

    const cont = this.document.getElementById(cont_id);

    return cont;
  }

  // дополнение списка классов нового элемента
  #classes(element, properties = {}) {
    if ("classList" in properties) for (const c of properties.classList) element.classList.add(c);

    return this;
  }

  // регистрация получателей событий если таковые указаны
  #events(element, properties = {}) {
    if ("onclick" in properties) element.addEventListener("click", properties["onclick"]);
    if ("oninput" in properties) element.addEventListener("input", properties["oninput"]);
    if ("onchange" in properties) element.addEventListener("change", properties["onchange"]);

    return this;
  }
}

export { SomiUIInputGroup };
