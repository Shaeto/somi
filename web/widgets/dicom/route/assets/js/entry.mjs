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

// базовый класс для записи

class entry {
  rec = {};

  constructor(rec) {
    if (rec !== undefined && rec !== null) {
      this.rec = rec;
    }
  }

  view_type(locale) {
    if (!("type" in this.rec) || this.rec["type"] === null)
      return '';
    switch (this.rec["type"]) {
      case 'rtStandard':
        return locale.gettext("standard");
      case 'rtFailover':
        return locale.gettext("failover");
      case 'rtLoadBalancer':
        return locale.gettext("load balancing");
    }
    return locale.gettext("unknown");
  }

  view_subject(locale) {
    if (!("subject" in this.rec) || this.rec["subject"] === null)
      return '';
    switch (this.rec["subject"]) {
      case 'rsubjImage':
        return locale.gettext("object");
      case 'rsubjSeries':
        return locale.gettext("series");
      case 'rsubjStudy':
        return locale.gettext("study");
    }
    return locale.gettext("unknown");
  }
}

export { entry };
