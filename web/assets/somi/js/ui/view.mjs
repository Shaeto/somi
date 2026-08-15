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

class SomiUIViewStatus {
  static completed(value, locale, classes = "") {
    if (status == 1) return '<span class="' + classes + ' text-bg-success">' + locale.gettext("yes") + "</span>";

    return '<span class="' + classes + ' text-bg-light">' + locale.gettext("no") + "</span>";
  }

  static onhold(value, locale, classes = "") {
    switch (status) {
      case 1:
        return '<span class="' + classes + ' text-bg-info">' + locale.gettext("yes") + "</span>";
      case 2:
        return '<span class="' + classes + ' text-bg-info">' + locale.gettext("yes (auto)") + "</span>";
    }
    return '<span class="' + classes + ' text-bg-light">' + locale.gettext("no") + "</span>";
  }

  static commited(value, locale, classes = "") {
    switch (status) {
      case 1:
        return '<span class="' + classes + ' text-bg-info">' + locale.gettext("in progress") + "</span>";
      case 2:
        return '<span class="' + classes + ' text-bg-success">' + locale.gettext("fully") + "</span>";
      case 3:
        return '<span class="' + classes + ' text-bg-secondary">' + locale.gettext("partially") + "</span>";
      case 4:
        return '<span class="' + classes + ' text-danger">' + locale.gettext("failed") + "</span>";
    }
    return '<span class="' + classes + ' text-bg-light">' + locale.gettext("no") + "</span>";
  }

  static routed(value, locale, classes = "") {
    switch (status) {
      case 1:
        return '<span class="' + classes + ' text-bg-info">' + locale.gettext("in progress") + "</span>";
      case 2:
        return '<span class="' + classes + ' text-bg-success">' + locale.gettext("fully") + "</span>";
      case 3:
        return '<span class="' + classes + ' text-bg-secondary">' + locale.gettext("partially") + "</span>";
      case 4:
        return '<span class="' + classes + ' text-danger">' + locale.gettext("failed") + "</span>";
    }
    return '<span class="' + classes + ' text-bg-light">' + locale.gettext("no") + "</span>";
  }
}

export { SomiUIViewStatus };
