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

import { SomiUrl } from "./url.mjs";
import { SomiHTTPData } from "./data.mjs";

class SomiPropertyTable extends SomiHTTPData {
  #name;
  #url;
  #entries = new Map();
  #client;

  constructor(name, auth, url, options) {
    super(auth, options);
    this.#name = name;
    this.#url = url;
    if (options !== null && typeof options === "object" && "client" in options) this.#client = options["client"];
    this.next();
  }

  // перекрываем метод подписки на данные
  // с целью организации дополнительного канала событий
  // от клиента (WAMP)
  subscribe(events) {
    const unsub = super.subscribe(events);
    if (this.#client !== undefined) {
      this.#client.table(this.#name, events);
    }
    return unsub;
  }

  next(value) {
    if (value !== undefined) {
      return super.next(value);
    }

    if (this.inprogress) return;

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

    let opts = {};
    if (this.#client !== undefined) {
      opts["client"] = this.#client;
    }
    const obj = new SomiPropertyEntry(this.#name, entry_id, this.auth, this.#url, opts);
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
  #name;
  #id;
  #url;
  #client;

  constructor(name, id, auth, url, options) {
    super(auth, options);
    this.#name = name;
    this.#id = id;
    this.#url = url;
    if (options !== null && typeof options === "object" && "client" in options) this.#client = options["client"];
    this.next();
  }

  // перекрываем метод подписки на данные
  // с целью организации дополнительного канала событий
  // от клиента (WAMP)
  subscribe(events) {
    const unsub = super.subscribe(events);
    if (this.#client !== undefined) {
      this.#client.entry(this.#name, this.#id, events);
    }
    return unsub;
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
  #name;
  #url;
  #client;

  constructor(name, auth, url, options) {
    super(auth, options);
    this.#name = name;
    this.#url = url;
    if (options !== null && typeof options === "object" && "client" in options) this.#client = options["client"];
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

  // перекрываем метод подписки на данные
  // с целью организации дополнительного канала событий
  // от клиента (WAMP)
  subscribe(events) {
    const unsub = super.subscribe(events);
    if (this.#client !== undefined) {
      this.#client.scalar(this.#name, events);
    }
    return unsub;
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
    if (options !== null && typeof options === "object" && "client" in options) this.#client = options["client"];
  }

  table(name) {
    if (this.#properties.has(name)) return this.#properties.get(name);

    let opts = {};
    if (this.#client !== undefined) {
      opts["client"] = this.#client;
    }
    const obj = new SomiPropertyTable(name, this.#auth, new SomiUrl(this.#base_url).property(name), opts);
    this.#properties.set(name, obj);
    return obj;
  }

  scalar(name) {
    if (this.#properties.has(name)) return this.#properties.get(name);

    let opts = {};
    if (this.#client !== undefined) {
      opts["client"] = this.#client;
    }
    const obj = new SomiPropertyScalar(name, this.#auth, new SomiUrl(this.#base_url).property(name), opts);
    this.#properties.set(name, obj);
    return obj;
  }
}

export { SomiPropertyTable, SomiPropertyEntry, SomiPropertyScalar, SomiProperties };
