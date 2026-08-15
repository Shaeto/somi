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

// классы описания конфигурации абстрактных синтаксисов

import { SomiDicomUID } from "./uid.mjs";

class SomiTransferSyntax extends SomiDicomUID {
  constructor(str_uid, enabled) {
    super(str_uid, enabled);
  }
}

class SomiAbstractSyntax extends SomiDicomUID {
  #xfers = [];

  constructor(str_uid, value) {
    super(str_uid);

    if (this === undefined) return;

    if (value !== undefined && Array.isArray(value)) {
      for (const x of value) {
        this.add(new SomiTransferSyntax(x));
      }
    }
  }

  // add transfer syntax
  add(xfer) {
    if (xfer !== undefined && xfer.uid !== undefined) {
      this.#xfers.push(xfer);
    }
  }

  // удалить синтаксис передачи данных
  del(uid) {
    for (let i = 0; i < this.#xfers.length; i++) {
      const xfer = this.#xfers[i];
      if (xfer.uid === uid) {
        this.#xfers.splice(i, 1);
        return this;
      }
    }
  }

  clear() {
    this.#xfers = [];
  }

  // разрешить использование синтаксиса передачи данных
  enable(uid) {
    if (uid === undefined)
      return super.enable();

    for (const xfer of this.#xfers) {
      if (xfer.uid === uid) return xfer.enable();
    }
  }

  // запретить использование синтаксиса передачи данных
  disable(uid) {
    if (uid === undefined)
      return super.disable();

    for (const xfer of this.#xfers) {
      if (xfer.uid === uid) return xfer.disable();
    }
  }

  // есть ли хоть один включеный синтаксис ?
  get has_enabled() {
    for (const x of this.#xfers) {
      if (x.enabled) return true;
    }
    return false;
  }

  supported(uid) {
    for (const xfer of this.#xfers) {
      if (xfer.uid === uid) return true;
    }
    return false;
  }

  // получить список синтаксисов передачи данных как массив строк
  to_array(use_code = true) {
    let xfers = [];

    if (this.enabled) {
      for (const xfer of this.#xfers) {
        xfers.push(xfer.stringify(use_code));
      }
    }
    return xfers;
  }

  // получить класс синтаксиса передачи данных
  get(index) {
    if (index < 0 || index >= this.#xfers.length) return undefined;
    return this.#xfers[index];
  }

  get length() {
    return this.#xfers.length;
  }

  [Symbol.iterator]() {
    let index = 0;
    return {
      next: () => {
        if (index < this.#xfers.length) {
          return {
            value: this.#xfers[index++],
            done: false,
          };
        } else {
          return { value: undefined, done: true };
        }
      },
    };
  }
}

class SomiSyntaxConfiguration {
  #classes = {};

  constructor(obj) {
    for (const name in obj) {
      const as = new SomiAbstractSyntax(name, obj[name]);
      if (as.uid !== undefined) {
        this.#classes[as.uid] = as;
      }
    }
  }

  supported(class_uid, xfer_uid) {
    const abstract_syntax = this.#classes[class_uid];
    if (!abstract_syntax) return false;

    if (xfer_uid !== undefined) {
      return abstract_syntax.supported(xfer_uid);
    }
    return true;
  }

  // получить класс абстрактного синтаксиса если он есть
  get(uid) {
    return this.#classes[uid];
  }

  // add abstract syntax
  add(abstract_syntax) {
    if (abstract_syntax !== undefined && abstract_syntax.uid !== undefined) {
      this.#classes[abstract_syntax.uid] = abstract_syntax;
    }
  }

  // удалить синтаксис передачи данных
  del(uid) {
    delete this.#classes[uid];
  }

  get classes() {
    // интерпретируем абстрактный синтаксис как SOP класс
    return this.#classes;
  }

  // получить конфигурацию синтаксисов в виде объекта содержащего строковые значения конфигурации
  to_object(use_code = true) {
    const obj = {};

    for (const uid in this.#classes) {
      const aclass = this.get(uid);
      obj[aclass.stringify(use_code)] = aclass.to_array(use_code);
    }
    return obj;
  }
}

export { SomiTransferSyntax, SomiAbstractSyntax, SomiSyntaxConfiguration };
