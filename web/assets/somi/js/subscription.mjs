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
      this.next();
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
