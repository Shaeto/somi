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

import { SomiUrl } from "./url.mjs";
import { SomiHTTPData } from "./data.mjs";

class SomiPropertyTable extends SomiHTTPData {
  #url;
  #entries = new Map();

  constructor(auth, url, options) {
    super(auth, options);
    this.#url = url;
  }

  next(value) {
    if (value !== undefined) {
      return super.next(value);
    }

    if (this.inprogress)
      return;

    let req = {
      method: "GET",
      url: this.#url,
    };

    this.request(req).then(
      (data) => {
        const response = JSON.parse(data);
        super.next(response.value);
      },
      (error) => {
        this.error(error);
      },
    );
  }

  entry(entry_id) {
    if (this.#entries.has(entry_id)) return this.#entries.get(entry_id);

    const obj = new SomiPropertyEntry(this.auth, this.#url, entry_id);
    this.#entries.set(entry_id, obj);

    return obj;
  }

  create(value) {
    const req = {
      method: "POST",
      url: this.#url,
      headers: {
        "Content-Type": "application/json;charset=UTF-8",
      },
      body: JSON.stringify({ value: value }),
    };

    return new Promise((resolve, reject) => {
      this.request(req).then(
        (data) => {
          const response = JSON.parse(data);
          let v = this.value || [];
          v.push(response);
          super.next(v);
          resolve(response);
        },
        (error) => {
          reject(error);
        },
      );
    });
  }

  remove(id) {
    const req = {
      method: "DELETE",
      url: this.#url + "/" + encodeURIComponent(id),
    };

    return new Promise((resolve, reject) => {
      this.request(req).then(
        (data) => {
          let v = this.value;
          if (v !== undefined) {
            let updated = false;
            for (let i = 0; i < v.length; ) {
              if (v[i].id == id) {
                v.splice(i, 1);
                updated = true;
                break;
              } else i++;
            }
            if (updated) super.next(v);
          }
          resolve();
        },
        (error) => {
          reject(error);
        },
      );
    });
  }
}

class SomiPropertyEntry extends SomiHTTPData {
  #id;
  #url;

  constructor(auth, url, id, options) {
    super(auth, options);
    this.#id = id;
    this.#url = url;
  }

  next(value) {
    if (value !== undefined) {
      return super.next(value);
    }

    const req = {
      method: "GET",
      url: this.#url + "/" + encodeURIComponent(this.#id),
    };

    this.request(req).then(
      (data) => {
        const response = JSON.parse(data);
        super.next(response.value);
      },
      (error) => {
        this.error(error);
      },
    );
  }

  set(value) {
    const req = {
      method: "PUT",
      url: this.#url + "/" + encodeURIComponent(this.#id),
      headers: {
        "Content-Type": "application/json;charset=UTF-8",
      },
      body: JSON.stringify({ id: this.#id, value: value }),
    };

    return new Promise((resolve, reject) => {
      this.request(req).then(
        (data) => {
          const response = JSON.parse(data);
          super.next(response.value);
          resolve(response.value);
        },
        (error) => {
          reject(error);
        },
      );
    });
  }

  remove() {
    const req = {
      method: "DELETE",
      url: this.#url + "/" + encodeURIComponent(this.#id),
    };

    return new Promise((resolve, reject) => {
      this.request(req).then(
        (data) => {
          const response = JSON.parse(data);
          resolve(response);
        },
        (error) => {
          reject(error);
        },
      );
    });
  }
}

class SomiPropertyScalar extends SomiHTTPData {
  #url;

  constructor(auth, url, options) {
    super(auth, options);
    this.#url = url;
    this.next();
  }

  next(value) {
    if (value !== undefined) {
      return super.next(value);
    }

    const req = {
      method: "GET",
      url: this.#url,
    };

    this.request(req).then(
      (data) => {
        const response = JSON.parse(data);
        super.next(response.value);
      },
      (error) => {
        this.error(error);
      },
    );
  }

  set(value) {
    const req = {
      method: "PUT",
      url: this.#url,
      headers: {
        "Content-Type": "application/json;charset=UTF-8",
      },
      body: JSON.stringify({ value: value }),
    };

    return new Promise((resolve, reject) => {
      this.request(req).then(
        (data) => {
          const response = JSON.parse(data);
          super.next(response.value);
          resolve(response.value);
        },
        (error) => {
          reject(error);
        },
      );
    });
  }
}

class SomiProperties {
  #base_url;
  #auth;
  #client;
  #properties = new Map();

  constructor(auth, base_url, options = {}) {
    this.#base_url = base_url;
    this.#auth = auth;
    if ("client" in options) this.#client = options["client"];
  }

  table(name) {
    if (this.#properties.has(name)) return this.#properties.get(name);

    const obj = new SomiPropertyTable(
      this.#auth,
      new SomiUrl(this.#base_url).property(name),
    );
    this.#properties.set(name, obj);
    if (this.#client !== undefined) {
        this.#client.table(name, obj);
    }

    return obj;
  }

  scalar(name) {
    if (this.#properties.has(name)) return this.#properties.get(name);

    const obj = new SomiPropertyScalar(
      this.#auth,
      new SomiUrl(this.#base_url).property(name),
    );
    this.#properties.set(name, obj);

    return obj;
  }
}

export { SomiPropertyTable, SomiPropertyEntry, SomiPropertyScalar, SomiProperties };
