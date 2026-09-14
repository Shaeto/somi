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

// работа со списками сертификатов

import { somi } from "#somi/somiweb.mjs";
import { SomiUIControl, SomiUIUtil } from "#somi/control.mjs";
import { certificateEntry } from "../../../auth/certs/assets/js/certificateTable.mjs";

class SomiUICertificates extends SomiUIControl {
  // указывает тип исходных данных
  #data_is_array;

  // этот идентификатор задает элемент отображающий список выбранных сертификатов
  #selected_certs_ctrl_id;

  // этот идентификатор задает элемент отображающий дерево всех сертификатов
  #tree_certs_ctrl_id;

  // список всех возможных сертификатов
  #dict_certs = {};

  // текущие выбранные сертификаты
  #selected_certs = {};

  // режим выбора сертификатов
  #selection_mode = "client";

  constructor(dict_certs, selected_certs_ctrl_id, tree_certs_ctrl_id, options) {
    super(options);

    if ("selection_mode" in options) this.#selection_mode = options["selection_mode"];

    this.#selected_certs_ctrl_id = selected_certs_ctrl_id;
    this.#tree_certs_ctrl_id = tree_certs_ctrl_id;

    this.#dict_certs = dict_certs;
  }

  init() {
    super.init();
    somi.properties.table("certificateTable").subscribe({
      onvalue: (data) => {
        this.#dict_certs = {};
        for (let i = 0; i < data.length; i++) {
          this.#dict_certs[data[i].value.fingerprint] = new certificateEntry(data[i].id, data[i].value);
        }
        this.draw();
      },
      onerror: (error) => {
        this.#dict_certs = {};
        this.draw();
      },
    });
  }

  // внутренний метод построения графа цепочки сертификатов
  #link_node(node, skip_index, chains) {
    for (let i = 0; i < chains.length; i++) {
      if (skip_index >= 0) {
        if (i == skip_index) continue;
        if (node.skid == chains[i].akid) {
          node.nodes.push(chains[i]);
          chains[i] = node;
          return true;
        }
      }
      if (node.akid == chains[i].skid) {
        chains[i].nodes.push(node);
        return true;
      }
      if (this.#link_node(node, -1, chains[i].nodes)) return true;
    }
    return false;
  }

  // внутренний метод отображения графа сертификатов в виде HTML элементов
  #draw_nodes(parent, nodes, level) {
    for (let i = 0; i < nodes.length; i++) {
      const a = document.createElement("a");
      a.id = this.#tree_certs_ctrl_id + "." + nodes[i].cid;
      a.className = "list-group-item list-group-item-action d-flex flex-row align-items-stretch";
      for (let l = 0; l < level; l++) {
        const e = document.createElement("span");
        e.className = "d-flex align-items-center me-1";
        e.innerHTML = "*";
        a.appendChild(e);
      }

      {
        const span = document.createElement("span");
        const small = document.createElement("small");
        const p = document.createElement("p");
        p.className = "mb-1";
        p.appendChild(document.createTextNode(somi.locale.gettext("AKID") + ": " + nodes[i].akid));
        p.appendChild(document.createElement("br"));
        p.appendChild(document.createTextNode(somi.locale.gettext("SKID") + ": " + nodes[i].skid));
        p.appendChild(document.createElement("br"));
        const cert = this.#dict_certs[nodes[i].cid];
        p.appendChild(document.createTextNode(somi.locale.gettext("Issuer") + ": " + cert.view_subject()));
        p.appendChild(document.createElement("br"));
        p.appendChild(document.createTextNode(somi.locale.gettext("Subject") + ": " + cert.view_subject()));
        p.appendChild(document.createElement("br"));
        p.appendChild(
          document.createTextNode(
            somi.locale
              .gettext("Valid from %a to %b")
              .replace("%a", cert.view_issued())
              .replace("%b", cert.view_expires()),
          ),
        );
        if (cert.rec.hasprivkey) {
          p.appendChild(document.createElement("br"));
          const e = document.createElement("strong");
          e.textContent = somi.locale
            .gettext("Has private key '%a', %b bits size")
            .replace("%a", cert.view_privkeyalg())
            .replace("%b", cert.view_privkeysize());
          p.appendChild(e);
        }
        small.appendChild(p);
        span.appendChild(small);
        a.appendChild(span);
      }
      parent.appendChild(a);
      if (nodes[i].nodes.length) this.#draw_nodes(parent, nodes[i].nodes, level + 1);
    }
  }

  // метод отрисовки DOM дерева сертификатов
  draw() {
    // строим список графов цепочек сертификатов
    let chains = [];

    // сначала накидаем узлов
    for (const cid in this.#dict_certs) {
      chains.push({ cid: cid, akid: this.#dict_certs[cid].rec.akid, skid: this.#dict_certs[cid].rec.skid, nodes: [] });
    }

    // начинаем прикреплять узлы друг к другу до тех пор пока остаются варианты размещения
    let continue_move = true;
    while (continue_move) {
      continue_move = false;
      for (let i = 0; i < chains.length; i++) {
        if (this.#link_node(chains[i], i, chains)) {
          chains.splice(i, 1);
          continue_move = true;
          break;
        }
      }
    }

    // отображаем дерево в пространство DOM
    const root = document.getElementById(this.#tree_certs_ctrl_id);
    if (root) {
      root.replaceChildren();
      this.#draw_nodes(root, chains, 0);
    }

    this.#validate_state();
    this.#update_view();
    this.#update_selected();
    this.#add_listeners();
  }

  // читаем текущее состояние данных хранящихся в связанном с элементом поля, подписываемся на события
  load(certs) {
    this.#_set_certs(certs);
    this.#validate_state();
    this.#update_view();
    this.#update_selected();
    this.#add_listeners();
    // уведомляем подписчиков класса
    this.next(certs);
  }

  set_certs(certs) {
    if (this.is_readonly()) return;

    this.#_set_certs(certs);

    this.#validate_state();
    this.#update_certs();
    this.#update_selected();
  }

  // устанавливает текущее состояние выбора для одного сертификата
  toggle_cert(cid, target) {
    if (this.is_readonly()) return;

    // на всякий случай проверяем
    if (!(cid in this.#dict_certs)) return;

    if (!this.#is_cert_selectable(cid)) return;

    const selected = target.classList.contains("active") ? 0 : 1;

    if (this.#selection_mode === "client")
      this.#selected_certs = {};

    this.#selected_certs[cid] = selected;

    this.#validate_state();
    this.#update_certs();
    this.#update_selected();
  }

  // проверяем список выбранных сертификатов
  #validate_state() {}

  #_set_certs(certs) {
    // разворачиваем исходный массив или короткую форму записи списка
    this.#selected_certs = {};

    if (certs === undefined) return;

    if (Array.isArray(certs)) {
      this.#data_is_array = true;
      for (const c of certs) {
        this.#selected_certs[c] = 1;
      }
    } else {
      this.#data_is_array = false;
      this.#selected_certs[certs] = 1;
    }
  }

  // регистрируем событие реакции на изменение статуса сертификата
  #add_listeners() {
    // проходим по словарю всех сертификатов
    for (const cid in this.#dict_certs) {
      // ищем управляющий элемент соответствующий сертификату
      let elem = document.getElementById(this.#tree_certs_ctrl_id + "." + cid);

      if (elem == null)
        // ну нет так нет
        continue;

      elem.addEventListener("click", this);
    }
  }

  // централизованный метод обработки событий
  handleEvent(event) {
    if (event.type == "click") {
      let pref_id = this.#tree_certs_ctrl_id + ".";
      let target = event.target;
      while (target != null && target.id.indexOf(pref_id) !== 0) {
        target = target.parentElement;
      }
      let event_id = "";

      if (target != null) {
        event_id = target.id;
      }

      if (event_id.indexOf(pref_id) === 0) {
        let cid = target.id.substring(pref_id.length);
        this.toggle_cert(cid, target);
      }
    }
  }

  // обновляет содержимое элемента отображающего статус
  #update_view() {
    let view_elem = document.getElementById(this.#selected_certs_ctrl_id);
    if (view_elem == null) {
      // тревога
      return;
    }

    let v = "";

    // проходим по списку выбранного
    for (const c in this.#selected_certs) {
      if (!this.#is_selected(c)) continue;
      if (v.length) v += " ";
      v += "[" + c + "]";
    }

    view_elem.innerText = v;
  }

  // посылает новые данные подписчикам
  #update_certs() {
    this.#update_view();

    if (this.is_readonly()) return;

    let s = [];

    // проходим по списку выбранного
    for (const c in this.#selected_certs) {
      if (!this.#is_selected(c)) continue;

      s.push(c);
    }

    if (this.#data_is_array) {
      this.next(s);
    } else {
      this.next(s.join("|"));
    }
  }

  // основная логика класса управления визуальным состоянием набора
  // проход по данным и установка состояния элементов выбора сертификатов
  #update_selected() {
    // проходим по словарю всех сертификатов
    for (const c in this.#dict_certs) {
      // ищем управляющий элемент соответствующий сертификату
      let elem = document.getElementById(this.#tree_certs_ctrl_id + "." + c);
      // хмм, странно но его нет, ну что делать, пропускаем
      if (elem == null) continue;

      // сначала разберемся с состоянием checked

      // проверяем выбран ли сертификат пользователем ?
      if (this.#is_selected(c)) {
        // да, ставим отметку
        elem.classList.add("active");
      } else {
        elem.classList.remove("active");
      }
    }
  }

  // разрешено ли использовать сертификат ?
  #is_cert_selectable(c) {
    const cert = this.#dict_certs[c];
    if (cert) {
      if (this.#selection_mode === "client") {
        return cert.rec.hasprivkey;
      }
      return true;
    }
    return false;
  }

  // проверяет есть ли шифр в списке доп. выбранных
  #is_selected(c) {
    return c in this.#selected_certs && this.#selected_certs[c] !== 0 ? true : false;
  }
}

export { SomiUICertificates };
