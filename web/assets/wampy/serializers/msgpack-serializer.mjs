// src/serializers/msgpack-serializer.ts
import { unpack, pack } from "msgpackr";
var MsgpackSerializer = class {
  protocol = "msgpack";
  isBinary = true;
  encode(data) {
    return pack(data);
  }
  decode(data) {
    return unpack(new Uint8Array(data));
  }
};
export {
  MsgpackSerializer
};
//# sourceMappingURL=msgpack-serializer.js.map