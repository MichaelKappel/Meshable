# meshtastic protocol foundation

Implemented-host structural subset: Meshtastic v2.7.26.54e0d8d 16-byte header: explicit little-endian destination/sender/ID, hop and ACK/MQTT flags, channel hint and relay metadata, opaque payload.

See [wire-envelope proof](../../../docs/long-term-memory/reports/wire-envelope-proof.md#implemented-contract) and [portable implementation](../../core/src/wire_frame.cpp). The project-owned parser and exact-byte serializer are not a native protocol engine. No upstream source imported; no decryption, signature verification, protobuf payload handling, ACK/retry, actual radio owner or interoperability claim. Host inspection never publishes a message or authorizes RF.
