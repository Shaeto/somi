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

class SomiObservable {
  #next_sub_id = 0;
  #subscriptions = new Map();

  constructor() {
  }

  subscribe(events) {
    const id = this.#next_sub_id++;
    this.#subscriptions.set(id, events);
    return new SomiSubscription(() => this.#subscriptions.delete(id));
  }

  event(name, value) {
     this.#subscriptions.forEach((f) => {
        if (name in f) f[name](value);
     });
  }

  error(error) {
    this.#subscriptions.forEach((f) => {
      if ("onerror" in f) f.onerror(error);
    });
  }
}

class SomiObservableValue extends SomiObservable {
  #value;

  constructor(value) {
    super();
    this.#value = value;
  }

  subscribe(events) {
    const sub = super.subscribe(events);
    if (this.#value !== undefined) {
      if ("onvalue" in events) events.onvalue(this.#value);
    } else {
      // this.next();
    }
    return sub;
  }

  next(value) {
    if (value !== undefined) {
      this.#value = value;
      this.event("onvalue", value);
    }
  }

  get value() {
    return this.#value;
  }
}

class SomiSubscription {
  constructor(unsubscribe = () => void 0) {
    this.unsubscribe = unsubscribe;
  }
}

export { SomiObservable, SomiObservableValue, SomiSubscription };
