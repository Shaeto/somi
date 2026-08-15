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
  #value;
  #next_sub_id = 0;
  #subscriptions = new Map();

  constructor(value) {
    this.#value = value;
  }

  subscribe(events) {
    const id = this.#next_sub_id++;
    this.#subscriptions.set(id, events);
    if (this.#value !== undefined) {
      if ("onvalue" in events) events.onvalue(this.#value);
    } else {
      this.next();
    }
    return new SomiSubscription(() => this.#subscriptions.delete(id));
  }

  next(value) {
    if (value !== undefined) {
      this.#value = value;
      this.#subscriptions.forEach((f) => {
        if ("onvalue" in f) f.onvalue(this.#value);
      });
    }
  }

  error(error) {
    this.#subscriptions.forEach((f) => {
      if ("onerror" in f) f.onerror(error);
    });
  }

  pipe(...fList) {
    const obs = new SomiObservable();
    const res = fList.slice(1).reduce((val, f) => f(val), fList[0](this.#value));
    obs.next(res);
    return obs;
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

export { SomiObservable, SomiSubscription };
