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

// элемент редактирования адреса

import { somi } from "#somi/somiweb.mjs";
import { SomiUIControl } from "#somi/control.mjs";
import { SomiUIInputGroup } from "#somi/ui/input_group.mjs";
import { SomiDicomAddress } from "#somi/dicom/address.mjs";
import { SomiHL7Address } from "#somi/hl7/address.mjs";

let menu;

function init_menu() {
  if (menu !== undefined) return;

  // описание элементов динамического меню редактирования адресата
  menu = {
    req_cond: {
      // ветка выбора условий проверки адресов удаленных устройств выступающих как клиенты (без указания TCP порта)
      any: {
        // условие проверки условия на адрес от любого доступного устройства любого типа
        protocol: "*",
        description: somi.locale.gettext("Any"),
        explanation: somi.locale.gettext("Any device"),
        layout: {
          // доступен для проверки только адрес
          hostname: { any: true, registered: true },
        },
      },
      // условие проверки запроса от любого DICOM устройства любого поддерживаемого типа (TCP/TLS/WEB)
      anydicom: {
        protocol: "anydicom",
        description: somi.locale.gettext("Any DICOM"),
        explanation: somi.locale.gettext("Any DICOM (TCP/TLS/WEB) device"),
        layout: {
          // доступен для проверки только адрес
          hostname: { any: true, registered: true },
        },
      },
      // условие проверки запроса от любого DICOM устройства по протоколам TCP/TLS (DICOM NET)
      anydicomnet: {
        protocol: "anydicomnet",
        description: somi.locale.gettext("Any DICOM-NET"),
        explanation: somi.locale.gettext("Any DICOM (TCP/TLS) device"),
        layout: {
          hostname: { any: true, registered: true },
          ae: { any: true, registered: true },
        },
      },
      dicom: {
        protocol: "dicom",
        description: somi.locale.gettext("DICOM-TCP"),
        explanation: somi.locale.gettext("DICOM TCP device"),
        layout: {
          hostname: { any: true, registered: true },
          ae: { any: true, registered: true },
        },
      },
      dicoms: {
        protocol: "dicoms",
        description: somi.locale.gettext("DICOM-TLS"),
        explanation: somi.locale.gettext("DICOM TLS device"),
        layout: {
          hostname: { any: true, registered: true },
          ae: { any: true, registered: true },
        },
      },
      // условие проверки запроса от любого DICOM устройства по WEB протоколу
      anydicomweb: {
        protocol: "anydicomweb",
        description: somi.locale.gettext("Any DICOM-WEB"),
        explanation: somi.locale.gettext("Any DICOM-WEB device"),
        layout: {
          hostname: { any: true, registered: true },
        },
      },
      dicomweb: {
        protocol: "dicomweb",
        description: somi.locale.gettext("DICOM-HTTP"),
        explanation: somi.locale.gettext("DICOM-WEB HTTP device"),
        layout: {
          hostname: { any: true, registered: true },
        },
      },
      dicomwebs: {
        protocol: "dicomwebs",
        description: somi.locale.gettext("DICOM-HTTPS"),
        explanation: somi.locale.gettext("DICOM-WEB HTTPS device"),
        layout: {
          hostname: { any: true, registered: true },
        },
      },
      // условие проверки запроса от любого HL7 устройства по протоколам TCP/TLS (HL7 NET)
      anyhl7net: {
        protocol: "anyhl7net",
        description: somi.locale.gettext("Any HL7-NET"),
        explanation: somi.locale.gettext("Any HL7 TCP/TLS device"),
        layout: {
          hostname: { any: true, registered: true },
        },
      },
      // условие проверки запроса от любого HL7 TCP устройства
      hl7: {
        protocol: "hl7",
        description: somi.locale.gettext("HL7 TCP"),
        explanation: somi.locale.gettext("HL7 TCP device"),
        layout: {
          hostname: { any: true, registered: true },
        },
      },
      // условие проверки запроса от любого HL7 TLS устройства
      hl7s: {
        protocol: "hl7s",
        description: somi.locale.gettext("HL7 TLS"),
        explanation: somi.locale.gettext("HL7 TLS device"),
        layout: {
          hostname: { any: true, registered: true },
        },
      },
    },
    rsp_cond: {
      // ветка выбора условий проверки адресов удаленных устройств выступающих как сервисы
      any: {
        protocol: "*",
        description: somi.locale.gettext("Any"),
        explanation: somi.locale.gettext("Any device"),
        layout: {
          hostname: { any: true, registered: true },
        },
      },
      anydicom: {
        protocol: "anydicom",
        description: somi.locale.gettext("Any DICOM"),
        explanation: somi.locale.gettext("Any DICOM (TCP/TLS/WEB) device"),
        layout: {
          hostname: { any: true, registered: true },
          port: { any: true, registered: true },
        },
      },
      anydicomnet: {
        protocol: "anydicomnet",
        description: somi.locale.gettext("Any DICOM-NET"),
        explanation: somi.locale.gettext("Any DICOM (TCP/TLS) device"),
        layout: {
          hostname: { any: true, registered: true },
          port: { any: true, registered: true },
          ae: { any: true, registered: true },
        },
      },
      dicom: {
        protocol: "dicom",
        description: somi.locale.gettext("DICOM-TCP"),
        explanation: somi.locale.gettext("DICOM TCP device"),
        layout: {
          hostname: { any: true, registered: true },
          port: { any: true, registered: true },
          ae: { any: true, registered: true },
        },
      },
      dicoms: {
        protocol: "dicoms",
        description: somi.locale.gettext("DICOM-TLS"),
        explanation: somi.locale.gettext("DICOM TLS device"),
        layout: {
          hostname: { any: true, registered: true },
          port: { any: true, registered: true },
          ae: { any: true, registered: true },
        },
      },
      anydicomweb: {
        protocol: "anydicomweb",
        description: somi.locale.gettext("Any DICOM-WEB"),
        explanation: somi.locale.gettext("Any DICOM-WEB device"),
        layout: {
          hostname: { any: true, registered: true },
        },
      },
      dicomweb: {
        protocol: "dicomweb",
        description: somi.locale.gettext("DICOM-HTTP"),
        explanation: somi.locale.gettext("DICOM-WEB HTTP device"),
        layout: {
          hostname: { any: true, registered: true },
          port: { any: true, registered: true },
        },
      },
      dicomwebs: {
        protocol: "dicomwebs",
        description: somi.locale.gettext("DICOM-HTTPS"),
        explanation: somi.locale.gettext("DICOM-WEB HTTPS device"),
        layout: {
          hostname: { any: true, registered: true },
          port: { any: true, registered: true },
        },
      },
      s3: {
        protocol: "s3",
        description: somi.locale.gettext("S3 Storage"),
        explanation: somi.locale.gettext("Simple Storage Service (S3)"),
        layout: {
          hostname: { any: true, registered: true },
          port: { any: true, registered: true },
          path: { any: true, registered: true },
        },
      },
      file: {
        protocol: "file",
        description: somi.locale.gettext("File System"),
        explanation: somi.locale.gettext("Simple Storage Service (S3)"),
        layout: {
          path: {},
          query: {},
        },
      },
      // условие проверки запроса от любого HL7 устройства по протоколам TCP/TLS (HL7 NET)
      anyhl7net: {
        protocol: "anyhl7net",
        description: somi.locale.gettext("Any HL7-NET"),
        explanation: somi.locale.gettext("Any HL7 TCP/TLS device"),
        layout: {
          hostname: { any: true, registered: true },
          port: { any: true, registered: true },
        },
      },
      // условие проверки запроса от любого HL7 TCP устройства
      hl7: {
        protocol: "hl7",
        description: somi.locale.gettext("HL7 TCP"),
        explanation: somi.locale.gettext("HL7 TCP device"),
        layout: {
          hostname: { any: true, registered: true },
          port: { any: true, registered: true },
        },
      },
      // условие проверки запроса от любого HL7 TLS устройства
      hl7s: {
        protocol: "hl7s",
        description: somi.locale.gettext("HL7 TLS"),
        explanation: somi.locale.gettext("HL7 TLS device"),
        layout: {
          hostname: { any: true, registered: true },
          port: { any: true, registered: true },
        },
      },
    },
    srv_cond: {
      // ветка выбора условий проверки адресов локальных сервисов
      any: {
        // условие проверки условия на адрес от любого доступного устройства любого типа
        protocol: "*",
        description: somi.locale.gettext("Any"),
        explanation: somi.locale.gettext("Any service"),
        layout: {
          hostname: { any: true, registered: true },
        },
      },
      // условие проверки запроса от любого DICOM устройства любого поддерживаемого типа (TCP/TLS/WEB)
      anydicom: {
        protocol: "anydicom",
        description: somi.locale.gettext("Any DICOM"),
        explanation: somi.locale.gettext("Any DICOM (TCP/TLS/WEB) service"),
        layout: {
          hostname: { any: true, registered: true },
        },
      },
      // условие проверки запроса от любого DICOM устройства по протоколам TCP/TLS (DICOM NET)
      anydicomnet: {
        protocol: "anydicomnet",
        description: somi.locale.gettext("Any DICOM-NET"),
        explanation: somi.locale.gettext("Any DICOM (TCP/TLS) service"),
        layout: {
          hostname: { any: true, registered: true },
          port: { any: true, registered: true },
          ae: { any: true, registered: true },
        },
      },
      dicom: {
        protocol: "dicom",
        description: somi.locale.gettext("DICOM-TCP"),
        explanation: somi.locale.gettext("DICOM TCP service"),
        layout: {
          hostname: { any: true, registered: true },
          port: { any: true, registered: true },
          ae: { any: true, registered: true },
        },
      },
      dicoms: {
        protocol: "dicoms",
        description: somi.locale.gettext("DICOM-TLS"),
        explanation: somi.locale.gettext("DICOM TLS service"),
        layout: {
          hostname: { any: true, registered: true },
          port: { any: true, registered: true },
          ae: { any: true, registered: true },
        },
      },
      // условие проверки запроса от любого DICOM устройства по WEB протоколу
      anydicomweb: {
        protocol: "anydicomweb",
        description: somi.locale.gettext("Any DICOM-WEB"),
        explanation: somi.locale.gettext("Any DICOM-WEB service"),
        layout: {
          hostname: { any: true, registered: true },
        },
      },
      dicomweb: {
        protocol: "dicomweb",
        description: somi.locale.gettext("DICOM-HTTP"),
        explanation: somi.locale.gettext("DICOM-WEB HTTP service"),
        layout: {
          hostname: { any: true, registered: true },
        },
      },
      dicomwebs: {
        protocol: "dicomwebs",
        description: somi.locale.gettext("DICOM-HTTPS"),
        explanation: somi.locale.gettext("DICOM-WEB HTTPS service"),
        layout: {
          hostname: { any: true, registered: true },
        },
      },
      // условие проверки запроса от любого HL7 устройства по протоколам TCP/TLS (HL7 NET)
      anyhl7net: {
        protocol: "anyhl7net",
        description: somi.locale.gettext("Any HL7-NET"),
        explanation: somi.locale.gettext("Any HL7 TCP/TLS service"),
        layout: {
          hostname: { any: true, registered: true },
        },
      },
      // условие проверки запроса от любого HL7 TCP устройства
      hl7: {
        protocol: "hl7",
        description: somi.locale.gettext("HL7 TCP"),
        explanation: somi.locale.gettext("HL7 TCP service"),
        layout: {
          hostname: { any: true, registered: true },
          port: { any: true, registered: true },
        },
      },
      // условие проверки запроса от любого HL7 TLS устройства
      hl7s: {
        protocol: "hl7s",
        description: somi.locale.gettext("HL7 TLS"),
        explanation: somi.locale.gettext("HL7 TLS service"),
        layout: {
          hostname: { any: true, registered: true },
          port: { any: true, registered: true },
        },
      },
    },
    selector: {
      // указание на любое устройство любого типа
      any: {
        protocol: "*",
        description: somi.locale.gettext("All"),
        explanation: somi.locale.gettext("All devices"),
        layout: {
          hostname: { all: true, registered: true },
          port: { all: true, registered: true },
        },
      },
      // указание на любое DICOM устройство
      anydicom: {
        protocol: "anydicom",
        description: somi.locale.gettext("All DICOM"),
        explanation: somi.locale.gettext("All DICOM devices"),
        layout: {
          hostname: { all: true, registered: true },
          port: { all: true, registered: true },
        },
      },
      // указание на любые удалённые DICOM-NET устройства
      anydicomnet: {
        protocol: "anydicomnet",
        description: somi.locale.gettext("All DICOM-NET"),
        explanation: somi.locale.gettext("All DICOM-NET (TCP/TLS) devices"),
        layout: {
          hostname: { all: true, registered: true },
          port: { all: true, registered: true },
          ae: { all: true, registered: true },
        },
      },
      dicom: {
        protocol: "dicom",
        description: somi.locale.gettext("DICOM-TCP"),
        explanation: somi.locale.gettext("All DICOM-NET TCP devices"),
        layout: {
          hostname: { all: true, registered: true },
          port: { all: true, registered: true },
          ae: { all: true, registered: true },
        },
      },
      dicoms: {
        protocol: "dicoms",
        description: somi.locale.gettext("DICOM-TLS"),
        explanation: somi.locale.gettext("All DICOM-NET TLS devices"),
        layout: {
          hostname: { all: true, registered: true },
          port: { all: true, registered: true },
          ae: { all: true, registered: true },
        },
      },
      // указание на любые удалённые DICOM-WEB устройства
      anydicomweb: {
        protocol: "anydicomweb",
        description: somi.locale.gettext("All DICOM-WEB"),
        explanation: somi.locale.gettext("All DICOM-WEB HTTP/HTTPS devices"),
        layout: {
          hostname: { all: true, registered: true },
          port: { all: true, registered: true },
          path: { all: true, registered: true },
        },
      },
      dicomweb: {
        protocol: "dicomweb",
        description: somi.locale.gettext("DICOM-HTTP"),
        explanation: somi.locale.gettext("DICOM-WEB HTTP device"),
        layout: {
          hostname: { all: true, registered: true },
          port: { all: true, registered: true },
          path: { all: true, registered: true },
        },
      },
      dicomwebs: {
        protocol: "dicomwebs",
        description: somi.locale.gettext("DICOM-HTTPS"),
        explanation: somi.locale.gettext("DICOM-WEB HTTPS device"),
        layout: {
          hostname: { all: true, registered: true },
          port: { all: true, registered: true },
          path: { all: true, registered: true },
        },
      },
      s3: {
        protocol: "s3",
        description: somi.locale.gettext("S3 Storage"),
        explanation: somi.locale.gettext("Simple Storage Service (S3)"),
        layout: {
          hostname: { all: true, registered: true },
          port: { all: true, registered: true },
          path: { all: true, registered: true },
        },
      },
      file: {
        protocol: "file",
        description: somi.locale.gettext("File System"),
        explanation: somi.locale.gettext("Simple Storage Service (S3)"),
        layout: {
          path: {},
          query: {},
        },
      },
      anyhl7net: {
        protocol: "anyhl7net",
        description: somi.locale.gettext("All HL7-NET"),
        explanation: somi.locale.gettext("All HL7 (TCP/TLS) devices"),
        layout: {
          hostname: { all: true, registered: true },
          port: { all: true, registered: true },
          ae: { all: true, registered: true },
        },
      },
      hl7: {
        protocol: "hl7",
        description: somi.locale.gettext("HL7-TCP"),
        explanation: somi.locale.gettext("HL7-NET TCP device"),
        layout: {
          hostname: { all: true, registered: true },
          port: { all: true, registered: true },
        },
      },
      hl7s: {
        protocol: "hl7s",
        description: somi.locale.gettext("HL7-TLS"),
        explanation: somi.locale.gettext("HL7-NET TLS device"),
        layout: {
          hostname: { all: true, registered: true },
          port: { all: true, registered: true },
        },
      },
    },
    remote: {
      // конструкторы адресов удалённых устойств
      dicom: {
        protocol: "dicom",
        description: somi.locale.gettext("DICOM-TCP"),
        explanation: somi.locale.gettext("DICOM-NET TCP device"),
        layout: {
          hostname: { registered: true },
          port: { registered: true },
          ae: { registered: true },
        },
      },
      dicoms: {
        protocol: "dicoms",
        description: somi.locale.gettext("DICOM-TLS"),
        explanation: somi.locale.gettext("DICOM-NET TLS device"),
        layout: {
          hostname: { registered: true },
          port: { registered: true },
          ae: { registered: true },
        },
      },
      dicomweb: {
        protocol: "dicomweb",
        description: somi.locale.gettext("DICOM-HTTP"),
        explanation: somi.locale.gettext("DICOM-WEB HTTP device"),
        layout: {
          hostname: { registered: true },
          port: { registered: true },
          path: { registered: true },
        },
      },
      dicomwebs: {
        protocol: "dicomwebs",
        description: somi.locale.gettext("DICOM-HTTPS"),
        explanation: somi.locale.gettext("DICOM-WEB HTTPS device"),
        layout: {
          hostname: { registered: true },
          port: { registered: true },
          path: { registered: true },
        },
      },
      s3: {
        protocol: "s3",
        description: somi.locale.gettext("S3 Storage"),
        explanation: somi.locale.gettext("Simple Storage Service (S3)"),
        layout: {
          hostname: { registered: true },
          port: { registered: true },
          path: { registered: true },
        },
      },
      file: {
        protocol: "file",
        description: somi.locale.gettext("File System"),
        explanation: somi.locale.gettext("Simple Storage Service (S3)"),
        layout: {
          path: {},
          query: {},
        },
      },
      hl7: {
        protocol: "hl7",
        description: somi.locale.gettext("HL7-TCP"),
        explanation: somi.locale.gettext("HL7-NET TCP device"),
        layout: {
          hostname: { registered: true },
          port: { registered: true },
        },
      },
      hl7s: {
        protocol: "hl7s",
        description: somi.locale.gettext("HL7-TLS"),
        explanation: somi.locale.gettext("HL7-NET TLS device"),
        layout: {
          hostname: { registered: true },
          port: { registered: true },
        },
      },
    },
    local: {
      // конструкторы адресов локальных устройств
      dicom: {
        protocol: "dicom",
        description: somi.locale.gettext("DICOM-TCP"),
        explanation: somi.locale.gettext("DICOM-NET TCP service"),
        layout: {
          hostname: { interfaces: true },
          port: { registered: true },
          ae: { registered: true },
        },
      },
      dicoms: {
        protocol: "dicoms",
        description: somi.locale.gettext("DICOM-TLS"),
        explanation: somi.locale.gettext("DICOM-NET TLS service"),
        layout: {
          hostname: { interfaces: true },
          port: { registered: true },
          ae: { registered: true },
        },
      },
      hl7: {
        protocol: "hl7",
        description: somi.locale.gettext("HL7-TCP"),
        explanation: somi.locale.gettext("HL7-NET TCP service"),
        layout: {
          hostname: { interfaces: true },
          port: { registered: true },
        },
      },
      hl7s: {
        protocol: "hl7s",
        description: somi.locale.gettext("HL7-TLS"),
        explanation: somi.locale.gettext("HL7-NET TLS service"),
        layout: {
          hostname: { interfaces: true },
          port: { registered: true },
        },
      },
    },
  };
}

class SomiUIAddress extends SomiUIControl {
  // список профилей вариантов адресов
  #profiles = [];

  // временный объект
  #profiles_raw;

  // базовый идентификатор
  #ctrl_id;

  // идентификатор владельца, если известен
  #parent_id;

  // список устройств уже известных системе
  #dict_addresses = {};

  // URL удалённого устройства
  #url;

  // текущий выбранный профиль меню
  #current_profile;

  // список идентификаторов элементов ввода текущей раскладки
  // спользуется для проверки правильности и фокуса
  #input_ids = [];

  constructor(ctrl_id, dict_addresses, options = {}) {
    super(options);

    this.#ctrl_id = ctrl_id;

    if ("interfaces" in dict_addresses) this.#dict_addresses["interfaces"] = dict_addresses["interfaces"];

    if ("registered" in dict_addresses) {
      this.#dict_addresses["registered"] = [];

      let addresses = [];
      for (const a of dict_addresses["registered"]) {
        try {
          addresses.push(new SomiDicomAddress(a));
        } catch (error) {}
      }
      this.#dict_addresses["registered"] = addresses;
    }

    if ("parent_id" in options) this.#parent_id = options.parent_id;

    if ("profiles" in options) this.#profiles_raw = options.profiles;
  }

  init() {
    if (!super.init()) return false;

    init_menu();
    if (this.#profiles_raw !== undefined) {
      for (const name of this.#profiles_raw) {
        const names = name.split(".");
        if (names.length === 2 && names[0] in menu && names[1] in menu[names[0]])
          this.#profiles.push(menu[names[0]][names[1]]);
      }
    }
    this.#init_menu();
    return true;
  }

  load(address) {
    this.url = address;
  }

  #update_address() {
    const scheme = this.#url.protocol;

    if (scheme !== undefined && scheme.length) {
      if (scheme.indexOf("hl7") >= 0) this.next(new SomiHL7Address(this.#url).toString({ authority: true }));
      else this.next(this.#url.toString({ authority: true }));
    }
  }

  set url(value) {
    try {
      this.#url = new SomiDicomAddress(value);
    } catch (error) {
      this.#url = new SomiDicomAddress();
      this.#url.protocol = this.#profiles.length ? this.#profiles[0].protocol : "";
      this.#url.hostname = "";
      this.#url.port = "";
      this.#url.ae = "";
    }

    // уведомляем подписчиков
    this.next(value);

    this.#update_menu();

    const ids = this.#input_ids;
    for (const id of ids) {
      const elem = document.getElementById(this.#ctrl_id + "." + id);
      let s;
      switch (id) {
        case "hostname":
          s = this.#url.hostname;
          elem.value = s === undefined || s === null ? "" : s;
          break;
        case "port":
          s = this.#url.port;
          elem.value = s === undefined || s === null ? "" : s;
          break;
        case "path":
          s = this.#url.path;
          elem.value = s === undefined || s === null ? "" : s;
          break;
        case "query":
          s = this.#url.query;
          elem.value = decodeURIComponent(s === undefined || s === null ? "" : s);
          break;
        case "ae":
          s = this.#url.ae;
          elem.value = s === undefined || s === null ? "" : s;
          break;
      }
    }
  }

  #init_menu() {
    const ig = new SomiUIInputGroup(document, { id: this.#ctrl_id, parent_id: this.#parent_id });

    // вырезаем всё включая элемент выбора типа протокола
    ig.truncate(this.#ctrl_id + ".protocol", true);

    let protocols = [];

    for (const profile of this.#profiles) {
      let p = { value: profile.protocol };

      if ("description" in profile) p.description = profile.description;

      if ("explanation" in profile) p.explanation = profile.explanation;

      protocols.push(p);
    }

    ig.appendText(somi.locale.gettext("protocol:"), { classList: ["text-secondary"] });
    ig.appendDropdown("", protocols, {
      id: this.#ctrl_id + ".protocol",
      required: this.is_required(),
      disabled: this.is_readonly(),
      classList: ["btn-outline-secondary"],
      onclick: (e) => {
        this.protocol = e.currentTarget.getAttribute("data-somi-value");
      },
    });
  }

  #update_menu() {
    let next_profile = null;

    for (const profile of this.#profiles) {
      if (profile.protocol == this.#url.protocol) {
        next_profile = profile;
        break;
      }
    }

    if (next_profile === null) {
      console.error("Unknown protocol " + this.#url.protocol);
      return;
    }

    this.#select_menu(next_profile);
  }

  #select_menu(profile) {
    if (profile === undefined || profile === null) {
      console.error("Wrong menu item");
      return;
    }

    if (profile == this.#current_profile) return;

    const ig = new SomiUIInputGroup(document, { id: this.#ctrl_id, parent_id: this.#parent_id });

    // вырезаем всё кроме элемента выбора типа протокола
    ig.truncate(this.#ctrl_id + ".protocol");

    this.#url.protocol = profile.protocol;

    const elem = document.getElementById(this.#ctrl_id + ".protocol");
    elem.innerHTML = profile.description;

    this.#input_ids = [];

    for (const l in profile.layout) {
      switch (l) {
        case "hostname":
          this.#input_ids.push(l);
          ig.appendText(somi.locale.gettext("host:"), { classList: ["text-secondary"] });
          ig.appendInput(this.#url.hostname, {
            id: this.#ctrl_id + ".hostname",
            required: this.is_required(),
            disabled: this.is_readonly(),
            placeholder: somi.locale.gettext("Name or TCP/IP address"),
            oninput: (e) => {
              this.hostname = e.target.value;
            },
          });

          {
            const options = profile.layout[l];
            let list = [];

            if ("interfaces" in options && options.interfaces && "interfaces" in this.#dict_addresses) {
              for (const i of this.#dict_addresses.interfaces) {
                list.push({
                  value: i,
                  description: somi.locale.gettext("interface ") + i,
                  explanation:
                    somi.locale.gettext("The service is only responsible for requests received at address ") + i,
                });
              }
              if (list.length) list.unshift({ divider: true });
              list.unshift({
                value: "*",
                description: somi.locale.gettext("All interfaces"),
                explanation: somi.locale.gettext("The service is bound to all network interfaces"),
              });
            }

            if ("registered" in options && options.registered && "registered" in this.#dict_addresses) {
              const _added = {};
              for (const r of this.#dict_addresses.registered) {
                if (r.hostname !== undefined && r.hostname !== "*" && !(r.hostname in _added)) {
                  list.push({
                    value: r.hostname,
                    description: somi.locale.gettext("host") + " " + r.hostname,
                  });
                  _added[r.hostname] = true;
                }
              }
              if ("all" in options) {
                if (list.length) list.unshift({ divider: true });
                list.unshift({
                  value: "*",
                  description: somi.locale.gettext("All hosts"),
                });
              } else if ("any" in options) {
                if (list.length) list.unshift({ divider: true });
                list.unshift({
                  value: "*",
                  description: somi.locale.gettext("Any host"),
                });
              }
            }

            if (list.length) {
              ig.appendDropdown("", list, {
                classList: ["btn-outline-secondary"],
                required: this.is_required(),
                disabled: this.is_readonly(),
                onclick: (e) => {
                  this.hostname = e.currentTarget.getAttribute("data-somi-value");
                },
              });
            }
          }
          break;
        case "port":
          this.#input_ids.push(l);
          ig.appendText(somi.locale.gettext("port:"), { classList: ["text-secondary"] });
          ig.appendInput(this.#url.port, {
            id: this.#ctrl_id + ".port",
            required: this.is_required(),
            disabled: this.is_readonly(),
            placeholder: somi.locale.gettext("TCP Port"),
            pattern: "any" in profile.layout[l] || "all" in profile.layout[l] ? "\\d{1,16}|\\*" : "\\d{1,16}",
            oninput: (e) => {
              this.port = e.target.value;
            },
          });

          {
            const options = profile.layout[l];
            const list = [];
            if ("registered" in options && options.registered && "registered" in this.#dict_addresses) {
              const _added = {};
              for (const r of this.#dict_addresses.registered) {
                if (r.port !== undefined && r.port !== "*" && !(r.port in _added)) {
                  list.push({
                    value: r.port,
                    description: somi.locale.gettext("port") + " " + r.port,
                  });
                  _added[r.port] = true;
                }
              }
              if ("all" in options) {
                if (list.length) list.unshift({ divider: true });
                list.unshift({
                  value: "*",
                  description: somi.locale.gettext("All ports"),
                });
              } else if ("any" in options) {
                if (list.length) list.unshift({ divider: true });
                list.unshift({
                  value: "*",
                  description: somi.locale.gettext("Any port"),
                });
              }
            }
            if (list.length) {
              ig.appendDropdown("", list, {
                classList: ["btn-outline-secondary"],
                required: this.is_required(),
                disabled: this.is_readonly(),
                onclick: (e) => {
                  this.port = e.currentTarget.getAttribute("data-somi-value");
                },
              });
            }
          }
          break;
        case "ae":
          this.#input_ids.push(l);
          ig.appendText(somi.locale.gettext("AE:"), { classList: ["text-secondary"] });
          ig.appendInput(this.#url.ae, {
            id: this.#ctrl_id + ".ae",
            required: this.is_required(),
            disabled: this.is_readonly(),
            placeholder: somi.locale.gettext("AE Title"),
            oninput: (e) => {
              this.ae = e.target.value;
            },
          });
          {
            const options = profile.layout[l];
            const list = [];
            if ("registered" in options && options.registered && "registered" in this.#dict_addresses) {
              const _added = {};
              for (const r of this.#dict_addresses.registered) {
                if (r.ae !== undefined && r.ae !== "*" && !(r.ae in _added)) {
                  list.push({
                    value: r.ae,
                    description: r.ae,
                  });
                  _added[r.ae] = true;
                }
              }
              if ("all" in options) {
                if (list.length) list.unshift({ divider: true });
                list.unshift({
                  value: "*",
                  description: somi.locale.gettext("All AE Titles"),
                });
              } else if ("any" in options) {
                if (list.length) list.unshift({ divider: true });
                list.unshift({
                  value: "*",
                  description: somi.locale.gettext("Any AE Title"),
                });
              }
            }
            if (list.length) {
              ig.appendDropdown("", list, {
                classList: ["btn-outline-secondary"],
                required: this.is_required(),
                disabled: this.is_readonly(),
                onclick: (e) => {
                  this.ae = e.currentTarget.getAttribute("data-somi-value");
                },
              });
            }
          }
          break;
        case "path":
          this.#input_ids.push(l);
          ig.appendText(somi.locale.gettext("path:"), { classList: ["text-secondary"] });
          ig.appendInput(this.#url.path, {
            id: this.#ctrl_id + ".path",
            required: this.is_required(),
            disabled: this.is_readonly(),
            placeholder: somi.locale.gettext("Base URI"),
            oninput: (e) => {
              this.path = e.target.value;
            },
          });
          break;
        case "query":
          this.#input_ids.push(l);
          // ig.appendText(somi.locale.gettext("template:"), { classList: ["text-secondary"] });
          ig.appendInputArea(decodeURIComponent(this.#url.query), {
            id: this.#ctrl_id + ".query",
            //      required: this.is_required(),
            disabled: this.is_readonly(),
            placeholder: somi.locale.gettext("Path template"),
            oninput: (e) => {
              this.query = encodeURIComponent(e.target.value);
            },
          });
          break;
      }
    }
    this.#current_profile = profile;
  }

  set protocol(value) {
    this.#url.protocol = value;
    this.#update_address();
    this.#update_menu();
  }

  set hostname(value) {
    this.#url.hostname = value;
    const elem = document.getElementById(this.#ctrl_id + ".hostname");
    if (elem !== null) elem.value = value;
    this.#update_address();
  }

  set port(value) {
    this.#url.port = value;
    const elem = document.getElementById(this.#ctrl_id + ".port");
    if (elem !== null) elem.value = value;
    this.#update_address();
  }

  set ae(value) {
    this.#url.path = "/" + value;
    const elem = document.getElementById(this.#ctrl_id + ".ae");
    if (elem !== null) elem.value = value;
    this.#update_address();
  }

  set path(value) {
    this.#url.path = value;
    const elem = document.getElementById(this.#ctrl_id + ".path");
    if (elem !== null) elem.value = value;
    this.#update_address();
  }

  set query(value) {
    this.#url.query = encodeURIComponent(value);
    const elem = document.getElementById(this.#ctrl_id + ".query");
    if (elem !== null) elem.value = value;
    this.#update_address();
  }

  checkValidity() {
    const ids = this.#input_ids;
    if (ids.length === 0) return false;
    for (const id of ids) {
      const elem = document.getElementById(this.#ctrl_id + "." + id);
      if (!elem.checkValidity()) return false;
    }
    return true;
  }

  focus() {
    const ids = this.#input_ids;
    for (const id of ids) {
      const elem = document.getElementById(this.#ctrl_id + "." + id);
      if (!elem.checkValidity()) {
        elem.focus();
        return this;
      }
    }
    if (ids.length) {
      const elem = document.getElementById(this.#ctrl_id + "." + ids[0]);
      elem.focus();
    }
    return this;
  }
}

export { SomiUIAddress };
