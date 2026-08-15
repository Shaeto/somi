import parseDT from "/assets/somi/js/dicom/util/parseDT.mjs";

const inputStrings = [
  "2006",
  "2006-0500",
  "200612-0500",
  "20061225-0500",
  "2006122513+0300",
  "200612251315+0300",
  "20061225131555+0300",
  "20061225131555.123+0300",
  "20061225131555.123456",
];

for (const s of inputStrings) {
  const r = parseDT(s, true);
  console.log(r);
}
