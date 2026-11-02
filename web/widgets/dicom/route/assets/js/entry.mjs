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

import { SomiDataEntry } from "#somi/data/entry.mjs";

// базовый класс для записи
class entry extends SomiDataEntry {
  constructor(rec) {
    super(rec);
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
