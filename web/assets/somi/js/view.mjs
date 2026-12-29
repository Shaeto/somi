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

// вспомогательные классы отображения внутренних типов данных в строки понятные человеку

class SomiViewType {
  static boolean(value, locale) {
    if (value === null) return "";
    const r = value ? "Yes" : "No";
    return locale ? locale.gettext(r) : r;
  }

  static number(value, locale) {
    if (value === null) return "";
    return value;
  }

  static integer(value, locale) {
    if (value === null) return "";
    return value;
  }
}

class SomiViewUnit {
  static datasize(value, locale, digits = 2) {
    if (value === null) return "0B";

    if (typeof value === "bigint") {
      if (value === 0n) return "0";

      value /= 1024n;
      if (value < 1024n) return Number(value).toFixed(digits) + "K";

      value /= 1024n;
      if (value < 1024n) return Number(value).toFixed(digits) + "M";

      value /= 1024n;
      if (value < 1024n) return Number(value).toFixed(digits) + "G";

      value /= 1024n;
      return Number(value).toFixed(digits) + "T";
    }

    if (value === 0) return "0";

    value /= 1024;
    if (value < 1024) return value.toFixed(digits) + "K";

    value /= 1024;
    if (value < 1024) return value.toFixed(digits) + "M";

    value /= 1024;
    if (value < 1024n) return value.toFixed(digits) + "G";

    value /= 1024;
    return value.toFixed(digits) + "T";
  }

  static datarate(value, locale) {
    if (value === null) return "0 bps";

    if (value === 0) return "0 bps";

    value /= 1024;
    if (value < 1024) return value.toFixed(2) + " KiB/s";

    value /= 1024;
    if (value < 1024) return value.toFixed(2) + " MiB/s";

    value /= 1024;
    if (value < 1024) return value.toFixed(2) + " GiB/s";

    value /= 1024;
    return value.toFixed(2) + " TiB/s";
  }

  static period(t, locale) {
    if (t === null) return "";

    let days = 0;
    if (t >= 86400) {
      days = Math.floor(t / 86400);
      t = t - days * 86400;
    }

    let hour = 0;
    if (t >= 3600) {
      hour = Math.floor(t / 3600);
      t = t - hour * 3600;
    }

    let min = 0;
    if (t >= 60) {
      min = Math.floor(t / 60);
      t = t - min * 60;
    }

    let res = "";
    if (days > 0) {
      if (res.length)
        res += " ";
      res += days.toString();
      if (days > 1) {
        res += " " + (locale ? locale.gettext("days") : "days");
      } else {
        res += " " + (locale ? locale.gettext("day") : "day");
      }
    }
    if (hour > 0) {
      if (res.length)
        res += " ";
      res += hour.toString();
      if (hour > 1) {
        res += " " + (locale ? locale.gettext("hours") : "hours");
      } else {
        res += " " + (locale ? locale.gettext("hour") : "hour");
      }
    }
    if (min > 0) {
      if (res.length)
        res += " ";
      res += min.toString() + " " + (locale ? locale.gettext("min") : "min");
    }
    if (t > 1) {
      if (res.length)
        res += " ";
      res += t.toString() + " " + (locale ? locale.gettext("sec") : "sec");
    }

    return res;
  }

  static period_ms(t, locale) {
    let res = SomiViewUnit.period(Number(BigInt(t) / 1000n), locale);
    const ms = t % 1000;
    if (ms > 0) {
      if (res.length)
        res += " ";
      res += ms.toString() + " " + (locale ? locale.gettext("ms") : "ms");
    }
    return res;
  }

  static age(t, locale) {
    if (t === null) return "";

    if (t >= 86400) {
      return Math.floor(t / 86400).toString() + (locale ? locale.gettext("d") : "d");
    }

    if (t >= 3600) {
      return Math.floor(t / 3600).toString() + (locale ? locale.gettext("h") : "h");
    }

    if (t >= 60) {
      return Math.floor(t / 60).toString() + (locale ? locale.gettext("m") : "m");
    }

    return t.toString() + (locale ? locale.gettext("s") : "s");
  }

  // конвертация в дату из ISO 8601
  static datetime(dt, locale) {
    if (dt === null) return "";

    return SomiViewUnit.format_date(new Date(dt), locale);
  }

  // конвертация в дату из секунд эпохи
  static timestamp(t, locale) {
    if (typeof t === "bigint") return SomiViewUnit.timestamp_ms(t * 1000n, locale);
    return SomiViewUnit.timestamp_ms(t * 1000, locale);
  }

  // конвертация в дату из миллисекунд эпохи
  static timestamp_ms(t, locale) {
    if (t === null) return "";

    return SomiViewUnit.format_date(new Date(Number(t)), locale);
  }

  // пока внутренний метод
  static format_date(date, locale) {
    if (date instanceof Date) {
      let tzo = -date.getTimezoneOffset(),
        dif = tzo >= 0 ? "+" : "-",
        pad = function (num, count = 2) {
          let c = num < 10 ? 1 : Math.ceil(Math.log10(num + 1));

          if (c >= count) return num + "";

          return "0".repeat(count - c) + num;
        };

      let str_date =
        date.getFullYear() +
        "-" +
        pad(date.getMonth() + 1) +
        "-" +
        pad(date.getDate()) +
        " " +
        pad(date.getHours()) +
        ":" +
        pad(date.getMinutes()) +
        ":" +
        pad(date.getSeconds());

      const ms = date.getMilliseconds();
      if (ms) str_date += "." + pad(ms, 3);

      if (0) {
        str_date += dif + pad(Math.floor(Math.abs(tzo) / 60)) + ":" + pad(Math.abs(tzo) % 60);
      }
      return str_date;
    }

    return "";
  }
}

class SomiViewStatus {
  static completed(value, locale) {
    if (status == 1) return locale.gettext("yes");

    return locale.gettext("no");
  }

  static onhold(value, locale) {
    switch (status) {
      case 1:
        return locale.gettext("yes");
      case 2:
        return locale.gettext("yes (auto)");
    }
    return locale.gettext("no");
  }

  static commited(value, locale) {
    switch (status) {
      case 1:
        return locale.gettext("in progress");
      case 2:
        return locale.gettext("fully");
      case 3:
        return locale.gettext("partially");
      case 4:
        return locale.gettext("failed");
    }
    return locale.gettext("no");
  }

  static routed(value, locale) {
    switch (status) {
      case 1:
        return locale.gettext("in progress");
      case 2:
        return locale.gettext("fully");
      case 3:
        return locale.gettext("partially");
      case 4:
        return locale.gettext("failed");
    }
    return locale.gettext("no");
  }
}

export { SomiViewType, SomiViewUnit, SomiViewStatus };
