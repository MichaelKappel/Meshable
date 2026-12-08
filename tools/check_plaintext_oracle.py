"""Optional offline host fixture check. Requires an already installed google.protobuf.
Project-owned descriptor from tagged field numbers/types; not a full upstream schema,
not a firmware-generated capture. No runtime or distribution dependency.
"""
import argparse
import subprocess
from pathlib import Path
from google.protobuf import descriptor_pb2, descriptor_pool, message_factory, __version__


def messages():
    file = descriptor_pb2.FileDescriptorProto(name='local_fixture.proto', package='fixture', syntax='proto3')
    data = file.message_type.add(name='DataSubset')
    # Explicit presence for the optional bitfield, including zero.
    data.oneof_decl.add(name='_bitfield')
    for name, number, typ in [('portnum', 1, 13), ('payload', 2, 12), ('request_id', 6, 7), ('reply_id', 7, 7), ('bitfield', 9, 13)]:
        field = data.field.add(name=name, number=number, type=typ, label=1)
        if number == 9:
            field.proto3_optional = True
            field.oneof_index = 0
    routing = file.message_type.add(name='RoutingSubset')
    routing.oneof_decl.add(name='variant')
    routing.field.add(name='error_reason', number=3, type=13, label=1, oneof_index=0)
    pool = descriptor_pool.DescriptorPool()
    pool.Add(file)
    return tuple(message_factory.GetMessageClass(pool.FindMessageTypeByName(f'fixture.{name}')) for name in ('DataSubset', 'RoutingSubset'))


def check(executable):
    Data, Routing = messages()
    count = 0
    for text in ('Hello', 'café', '你好', '🙂', '\n', 'x'*127, 'x'*128, 'x'*226, 'x'*227, 'x'*233):
        body = text.encode('utf-8')
        for reply in (0, 0x01020304):
            for bitfield in (None, 0, 127, 128, 255):
                data = Data(portnum=1, payload=body, reply_id=reply)
                if bitfield is not None:
                    data.bitfield = bitfield
                raw = data.SerializeToString(deterministic=True)
                budget = min(233, 239 - 5 - (5 if reply else 0) - (0 if bitfield is None else 3 if bitfield >= 128 else 2))
                result = subprocess.run([str(executable), 'mt-data', raw.hex()], capture_output=True, text=True, timeout=5)
                if len(body) <= budget:
                    expected = f'Text bytes {len(body)} | Canonical Data bytes {len(raw)} | Reply ID {reply} | Plaintext text budget {budget}'
                    if result.returncode or expected not in result.stdout or 'unauthenticated' not in result.stdout:
                        raise RuntimeError((expected, result.returncode, result.stdout, result.stderr))
                elif result.returncode != 1 or result.stdout:
                    raise RuntimeError('Over-budget fixture not rejected')
                count += 1
    golden = Data(portnum=1, payload=b'Hello', reply_id=0x01020304, bitfield=128).SerializeToString(deterministic=True)
    if golden.hex() != '0801120548656c6c6f3d04030201488001':
        raise RuntimeError('Independent serialization disagrees with C++ exact-byte fixture')
    for reason in range(40):
        raw = Data(portnum=5, payload=Routing(error_reason=reason).SerializeToString(deterministic=True), request_id=0x01020304).SerializeToString(deterministic=True)
        result = subprocess.run([str(executable), 'mt-routing', raw.hex()], capture_output=True, text=True, timeout=5)
        if reason <= 9 or reason >= 32:
            if result.returncode or f'Request ID 16909060 | Reported reason {reason}' not in result.stdout or 'not a delivery receipt' not in result.stdout:
                raise RuntimeError('Routing oracle mismatch')
        elif result.returncode != 1 or result.stdout:
            raise RuntimeError('Unknown reason was not rejected')
        count += 1
    print(f'Independent protobuf runtime {__version__}: {count} generated fixture cases passed; exact text fixture {golden.hex()}; local descriptor, not upstream firmware capture.')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('inspector', type=Path)
    check(parser.parse_args().inspector.resolve())
