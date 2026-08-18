// src/serializers/json-serializer.ts
var JsonSerializer = class {
  protocol = "json";
  isBinary = false;
  encode(data) {
    return JSON.stringify(data);
  }
  decode(data) {
    return JSON.parse(data);
  }
};
export {
  JsonSerializer
};
//# sourceMappingURL=json-serializer.js.map