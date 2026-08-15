import { SomiDataTimeSeriesIntervals } from "/assets/somi/js/data/timeseries.mjs";
import { RationalNumber } from "/assets/somi/js/math/rational.mjs";

function getRandomIntInclusive(min, max) {
  min = Math.ceil(min); // Ensure min is an integer
  max = Math.floor(max); // Ensure max is an integer
  return Math.floor(Math.random() * (max - min + 1)) + min;
}

const x0 = 99,
  x1 = 1234568;
const s0 = 1,
  s1 = 1024 * 1024 * 1024;

let a = [];

if (0) {
  a = [
    [1047486, 1196609, 523383605],
    [979057, 1055393, 774270624],
    [217973, 529280, 757720684],
  ];
} else {
  for (let i = 0; i < 300; i++) {
    const t1 = getRandomIntInclusive(x0, x1 - 1);
    const t2 = getRandomIntInclusive(t1 + 1, x1);
    const s = getRandomIntInclusive(s0, s1);
    a.push([t1, t2, s]);
  }
}

if (0) {
  let dump = "[";
  for (const v of a) {
    dump += "[" + v[0] + ", " + v[1] + ", " + v[2] + "], ";
  }
  dump += "]";
  console.log("let a = " + dump);
}

let checksum = 0n;
for (const v of a) {
  checksum += BigInt(v[2]);
}

console.log("checksum = " + checksum.toString());

const tsi = new SomiDataTimeSeriesIntervals();
tsi.add(a);

const series = tsi.series;
console.log("number of resulting segments: " + series.length);

let sum = new RationalNumber(0, 1);
for (const v of series) {
  sum = sum.add(v[2]);
}

console.log("sum = " + sum.toString());
console.log("sum = " + sum.toDecimal(3));
