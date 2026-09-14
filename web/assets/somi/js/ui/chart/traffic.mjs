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

// Класс отображения на диаграмме графиков процессов передачи данных
// с поддержкой пересекающихся по времени событий (параллельная передача)

import * as d3 from "d3";

import { SomiUIControl, SomiUIUtil } from "../../control.mjs";
import { RationalNumber } from "../../math/rational.mjs";
import { SomiDataTimeSeriesIntervals } from "../../data/timeseries.mjs";

class SomiUIChartTraffic extends SomiUIControl {
  // ссылка на локализатор
  #locale;

  // данные процессов для отображения
  #processes = {};

  // ширина элемента диаграммы
  #width;

  // высота элемента диаграммы
  #height;

  // отступы от краев элемента задающие зону для графиков
  #margin = { top: 20, right: 20, bottom: 30, left: 40 };

  // DOM объект диаграммы
  #node;

  // внутренняя статистика по данным
  #statistics;

  // конструктор
  constructor(width = 1000, height = 250, options) {
    super(options);

    this.#width = width;
    this.#height = height;

    if (options !== undefined && "margin" in options) {
      this.#margin = options["margin"];
    }
  }

  // инициализация диаграммы
  init(locale) {
    if (!super.init()) return false;

    this.#locale = locale;
    this.#node = d3.create("div");

    const svg = this.#node
      .append("svg")
      .attr("width", this.#width)
      .attr("height", this.#height)
      .attr("viewBox", [0, 0, this.#width, this.#height])
      .attr("style", "width: 100%; height: auto;")
      .attr("preserveAspectRatio", "xMinYMin meet");

    svg.append("g").attr("transform", `translate(${this.#margin.left},${this.#margin.top})`);

    const x = d3
      .scaleTime()
      .domain([new Date(0), new Date(0)])
      .range([this.#margin.left, this.#width - this.#margin.right]);

    const y = d3
      .scaleLinear()
      .domain([0, 0])
      .nice(6)
      .range([this.#height - this.#margin.bottom, this.#margin.top]);

    const xAxis = d3.axisBottom(x);
    const yAxis = d3.axisLeft(y);

    const gX = svg
      .append("g")
      .attr("data-axis", "x")
      .attr("transform", `translate(0,${this.#height - this.#margin.bottom})`)
      .call(xAxis);

    const gY = svg
      .append("g")
      .attr("data-axis", "y")
      .attr("transform", `translate(${this.#margin.left},0)`)
      .call(yAxis)
      .call((g) => g.select(".domain").remove());
    /*
      .call((g) => g.select(".tick:last-of-type text").clone()
          .attr("x", 3)
          .attr('transform', 'rotate(-90)')
          .attr("text-anchor", "start")
          .attr("font-weight", "bold")
          .text(this.#locale.gettext("Speed"))
      );
*/

    const clip_id = this.id + "-clip";

    svg
      .append("clipPath")
      .attr("id", clip_id)
      .append("rect")
      .attr("x", this.#margin.left)
      .attr("y", this.#margin.top)
      .attr("width", this.#width - this.#margin.left - this.#margin.right)
      .attr("height", this.#height - this.#margin.top - this.#margin.bottom);

    return true;
  }

  /** добавить график процесса, исходные данные - [[Unix время начала ms, Unix время окончания ms, значение на отрезке], ...]
   * @param id   - идентификатор процесса
   * @param data - либо массив троек чисел либо ссылка на структуру из которой можно из получить путём вызова get_func
   * @param fget - функция, если задана то вызывается для каждого элемента data,
   *                   должна возвращать массив троек чисел либо undefined если нужно прекратить итерацию
   */
  add(id, data, fget) {
    // нормальзуем данные и добавляем процесс
    const tsi = new SomiDataTimeSeriesIntervals();
    tsi.add(data, fget);

    this.#processes[id] = { id: id, series: tsi.series };
    this.#statistics = undefined;
  }

  // статистика по данным процессов
  #stats() {
    if (this.#statistics !== undefined) return this.#statistics;

    let t_min, t_max, d_max, s_min;
    for (const pid in this.#processes) {
      const p = this.#processes[pid];
      if (p.series.length) {
        if (t_min === undefined) {
          t_min = p.series[0][0];
          t_max = p.series.at(-1)[1];
        } else {
          if (t_min > p.series[0][0]) t_min = p.series[0][0];
          if (t_max < p.series.at(-1)[1]) t_max = p.series.at(-1)[1];
        }
      }
      for (const d of p.series) {
        const v = Number(d[2].toDecimal(2));
        if (d_max === undefined) {
          d_max = v;
        } else if (d_max < v) {
          d_max = v;
        }
        const l = d[1] - d[0] + 1n;
        if (s_min === undefined) {
          s_min = l;
        } else if (s_min > l) {
          s_min = l;
        }
      }
    }

    this.#statistics = { xmin: t_min, xmax: t_max, ymax: d_max, smin: s_min };

    return this.#statistics;
  }

  // расчет данных для диаграммы процесса в зависимости от масштаба отображения графика
  #steps(proc_id, scale = 1.0) {
    const proc = this.#processes[proc_id];
    if (!proc) return null;

    // определяем минимальную длину временного отрезка который мы считаем видимым
    const stats = this.#stats();
    const ms_per_px = Number(stats.xmax - stats.xmin) / (this.#width - this.#margin.left - this.#margin.right);
    const step_minlen = (ms_per_px * 2.0) / scale;

    const steps = [];
    const series = proc.series;

    // исходные данные представляют собой отрезки
    // нужно превратить их в точки согласно логике D3 curveStepAfter
    for (let i = 0; i < series.length; i++) {
      const d = series[i];

      // вычисляем скорость <значений/секунду>
      const speed = Number(d[2].divide(new RationalNumber(d[1] - d[0] + 1n, 1000n)).toDecimal(2));
      const t1 = d[0];
      const t2 = d[1];

      if (i === 0) {
        steps.push([t1, speed]);
      } else {
        if (t1 - steps.at(-1)[0] <= step_minlen) {
          steps.at(-1)[1] = speed;
        } else {
          steps.push([t1, speed]);
        }
      }
      steps.push([t2, 0]);
    }
    return steps;
  }

  render() {
    // собираем статистику по исходным данным
    const stats = this.#stats();

    // вычисляем данные для отображения
    const proc_data = {};
    let r_max;
    for (const pid in this.#processes) {
      const data = this.#steps(pid, 1.0);
      proc_data[pid] = data;
      for (const d of data) {
        if (r_max === undefined) {
          r_max = d[1];
        } else {
          if (r_max < d[1])
            r_max = d[1];
        }
      }
    }

    let t_window_min = stats.xmin,
      t_window_max = stats.xmax;

    if (1) {
      // на 2% увеличиваем временное окно слева и справа чтобы графики крайних значений были заметнее
      if (stats.xmax - stats.xmin > 0) {
        const t_shift = (stats.xmax - stats.xmin) / 50n;
        t_window_min -= t_shift;
        t_window_max += t_shift;
      }
    }

    const x = d3
      .scaleTime()
      .domain([new Date(Number(t_window_min)), new Date(Number(t_window_max))])
      .range([this.#margin.left, this.#width - this.#margin.right]);

    const y = d3
      .scaleLinear()
      .domain([0, r_max])
      .nice(6)
      .range([this.#height - this.#margin.bottom, this.#margin.top]);

    // const xAxis = d3.axisBottom(x);
    const xAxis = (g, x) =>
      g.call(
        d3
          .axisBottom(x)
          .ticks(this.#width / 80)
          .tickSizeOuter(0),
      );
    const yAxis = d3.axisLeft(y).ticks(null, "s");

    const gX = this.#node.select("[data-axis='x']");
    gX.call(xAxis, x);

    const gY = this.#node.select("[data-axis='y']");
    gY.call(yAxis);

    const area = (x) =>
      d3
        .area()
        .curve(d3.curveStepAfter)
        .x((d) => x(new Date(Number(d[0]))))
        .y0(y(0))
        .y1((d) => y(d[1]));

    const clip_id = this.id + "-clip";

    for (const pid in this.#processes) {
      const p = this.#processes[pid];
      this.#node
        .select("svg")
        .append("path")
        .datum(this.#steps(pid, 1.0))
        .attr("clip-path", "url(#" + clip_id + ")")
        .attr("data-process", p.id)
        .attr("fill", "currentColor")
        .attr("d", area(x))
        .attr("stroke-width", 2);
    }

    let m_zoom_ext_min = 1;
    let m_zoom_ext_max = 32;

    // вычисляем максимальный фактор приближения на основе знания о самом коротком отрезке
    if (stats.smin !== undefined) {
      const ms_per_px = Number(t_window_max - t_window_min) / (this.#width - this.#margin.left - this.#margin.right);
      m_zoom_ext_max = Math.round((ms_per_px * 50.0) / Number(stats.smin));
      if (m_zoom_ext_max < 1) m_zoom_ext_max = 1;
    }

    const zoom = d3
      .zoom()
      .scaleExtent([m_zoom_ext_min, m_zoom_ext_max])
      .extent([
        [this.#margin.left, 0],
        [this.#width - this.#margin.right, this.#height],
      ])
      .translateExtent([
        [this.#margin.left, -Infinity],
        [this.#width - this.#margin.right, Infinity],
      ])
      .on("zoom", (event) => {
        const gX = this.#node.select("[data-axis='x']");
        const xz = event.transform.rescaleX(x);

        for (const pid in this.#processes) {
          const p = this.#processes[pid];
          const path = this.#node.select("[data-process='" + p.id + "']");

          if (path) path.datum(this.#steps(pid, event.transform.k)).attr("d", area(xz));
        }
        gX.call(xAxis, xz);
      });

    this.#node.select("svg").call(zoom);
  }

  // ссылка на актуальный DOM объект представляющий диаграмму
  node() {
    return this.#node.node();
  }
}

export { SomiUIChartTraffic };
