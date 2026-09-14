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

import { SomiHTTPrequest } from "../http.mjs";

/**
 * Класс буфферизации записей журналов
 * и обеспечения оконного перемещения по записям вперед и назад
 */

class SomiLogStream {
  // копия класса генерации путей к ресурсам приложения
  #url;

  // буфер сообщений из журналов
  #messages;

  // максимальное количество сообщений которое мы можем держать в буфере
  #max_buf_len;

  // максимальное количество сообщений которое мы можем запросить с сервера
  #max_fetch_num;

  // текущая позиция курсора в буфере
  #pos;

  // параметры выборки
  #search_params;

  constructor(url, params = {}) {
    this.#url = url;
    this.#messages = [];
    this.#max_buf_len = 500;
    this.#max_fetch_num = 250;
    this.#pos = 0;
    this.#search_params = params;
  }

  // возвращает сколько записей доступно в буфере для немедленного получения через next
  avail_next() {
    return this.#messages.length > this.#pos ? this.#messages.length - this.#pos : 0;
  }

  // возвращает сколько записей доступно в буфере для немедленного получения через prev
  avail_prev() {
    return this.#pos;
  }

  // обещание получить следующие num сообщений
  next(num) {
    return new Promise((resolve, reject) => {
      if (this.#pos + num < this.#messages.length) {
        resolve(this.#messages.slice(this.#pos, this.#pos + num));
        this.#pos += num;
      } else {
        let params = {};
        this.#set_search_parameters(params);
        if (this.#messages.length) {
          params.start_time = this.#messages.at(-1).t;
        }

        const ctrl_url = this.#url.call("somi.widgets.logs.history", params);

        let req = {
          method: "GET",
          url: ctrl_url,
        };

        new SomiHTTPrequest().request(req).then(
          (data) => {
            const response = JSON.parse(data);
            let messages = [];

            // склеиваем сообщения из всех поступивших журналов
            let index = 0;
            for (const log in response.value) {
              for (const message of response.value[log]) {
                // нужно завести список приоритетов логов
                message.lp = 0;
                message.i = index++;
                message.log = log;
                messages.push(message);
              }
            }
            messages.sort((a, b) => {
              if (a.t < b.t) return -1;
              if (a.t > b.t) return 1;
              if (a.lp < b.lp) return -1;
              if (a.lp > b.lp) return 1;
              if (a.i < b.i) return -1;
              if (a.i > b.i) return 1;
              return 0;
            });

            // пропускаем повторы если они есть
            let i = 0;
            if (this.#messages.length) {
              for (; i < messages.length && messages[i].t === this.#messages.at(-1).t; i++) {
                let found_dup = false;
                for (let j = -1; j >= -this.#messages.length && this.#messages.at(j).t == messages[i].t; j--) {
                  if (messages[i].m === this.#messages.at(j).m) {
                    found_dup = true;
                    break;
                  }
                }
                if (!found_dup) break;
              }
            }

            if (i === 0) this.#messages = this.#messages.concat(messages);
            else this.#messages = this.#messages.concat(messages.slice(i));

            num = this.#pos + num < this.#messages.length ? num : this.#messages.length - this.#pos;

            resolve(this.#messages.slice(this.#pos, this.#pos + num));
            this.#pos += num;
            // нужно оставить не более чем #max_buf_len в сумме, удаляем с головы
            if (this.#messages.length > this.#max_buf_len) {
              let num_delete = this.#messages.length - this.#max_buf_len;
              if (num_delete > this.#pos) num_delete = this.#pos;

              if (num_delete > 0) {
                this.#messages.splice(0, num_delete);
                this.#pos -= num_delete;
              }
            }
          },
          (error) => {
            reject(error);
          },
        );
      }
    });
  }

  // обещание получить предыдущие num сообщений
  prev(num) {
    return new Promise((resolve, reject) => {
      if (this.#pos - num >= 0) {
        this.#pos -= num;
        resolve(this.#messages.slice(this.#pos, this.#pos + num));
      } else {
        let params = {};
        this.#set_search_parameters(params);
        if (this.#messages.length) {
          params.start_time = this.#messages.at(0).t;
        }
        params.direction = "BACKWARD";

        const ctrl_url = this.#url.call("somi.widgets.logs.history", params);

        let req = {
          method: "GET",
          url: ctrl_url,
        };

        new SomiHTTPrequest().request(req).then(
          (data) => {
            const response = JSON.parse(data);
            let messages = [];

            // склеиваем сообщения из всех поступивших журналов
            let index = 0;
            for (const log in response.value) {
              for (const message of response.value[log]) {
                // нужно завести список приоритетов логов
                message.lp = 0;
                message.i = index++;
                message.log = log;
                messages.push(message);
              }
            }
            messages.sort((a, b) => {
              if (a.t < b.t) return -1;
              if (a.t > b.t) return 1;
              if (a.lp < b.lp) return -1;
              if (a.lp > b.lp) return 1;
              if (a.i < b.i) return -1;
              if (a.i > b.i) return 1;
              return 0;
            });

            // пропускаем повторы если они есть
            let i = -1;
            if (this.#messages.length) {
              for (; i >= -messages.length && messages.at(i).t === this.#messages[0].t; i--) {
                let found_dup = false;
                for (let j = 0; j < this.#messages.length && this.#messages[j].t == messages.at(i).t; j++) {
                  if (messages.at(i).m === this.#messages[j].m) {
                    found_dup = true;
                    break;
                  }
                }
                if (!found_dup) break;
              }
            }

            this.#pos += messages.length + i + 1;

            if (i === -1) this.#messages = messages.concat(this.#messages);
            else this.#messages = messages.slice(0, i + 1).concat(this.#messages);

            // вычисляем сколько можем вернуть из запрошенных num записей
            num = this.#pos >= num ? num : this.#pos;

            this.#pos -= num;
            resolve(this.#messages.slice(this.#pos, this.#pos + num));

            // нужно оставить не более чем #max_buf_len в сумме, удаляем с хвоста
            if (this.#messages.length > this.#max_buf_len) {
              let num_delete = this.#messages.length - this.#max_buf_len;
              if (this.#messages.length - num_delete < this.#pos) num_delete = this.#messages.length - this.#pos;

              if (num_delete > 0) {
                this.#messages.splice(this.#messages.length - num_delete, num_delete);
              }
            }
          },
          (error) => {
            reject(error);
          },
        );
      }
    });
  }

  #set_search_parameters(params) {
    params.limit = this.#max_fetch_num;
    if (this.#search_params.cid !== undefined && this.#search_params.cid.length) {
      params.cid = this.#search_params.cid;
    }
    if (this.#search_params.text !== undefined && this.#search_params.text.length) {
      params.text = this.#search_params.text;
    }
    if (this.#search_params.severity !== undefined && this.#search_params.severity.length) {
      params.lvl = this.#search_params.severity;
    } else {
      params.lvl = "*";
    }
    if (this.#search_params.start_time !== undefined && this.#search_params.start_time) {
      params.start_time = this.#search_params.start_time;
    }
    if (this.#search_params.end_time !== undefined && this.#search_params.end_time) {
      params.end_time = this.#search_params.end_time;
    }
    if (Array.isArray(this.#search_params.modules) && this.#search_params.modules.length) {
      params.module = this.#search_params.modules.join(",");
    }
  }

  get severity() {
    return this.#search_params.severity ?? "*";
  }

  get modules() {
    return this.#search_params.modules ?? [];
  }

  get text() {
    return this.#search_params.text ?? "";
  }

  get cid() {
    return this.#search_params.cid ?? "";
  }
}

export { SomiLogStream };
