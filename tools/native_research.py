"""Exact-byte intake verifier for the December native research corpus.
Reports are inert evidence; structural inventory does not certify their claims.
"""
import base64
import hashlib
import re
from pathlib import Path
from urllib.parse import quote

BASE = Path('docs/long-term-memory/research')
RAW = BASE / 'raw-native'
ORIGINALS = (('P01', 'Complete LILYGO T-LoRa Pager LR1121 Hardware Architecture and Board Integration.md', 67480, 8, 0, 'b048607af9c5de7fdac70832cfa386ccafc3938b5e1151a7e202b961e9cc6b33'), ('P02', 'ESP32-S3 Native Build Environment.md', 458468, 46, 3, '72b4c75a6d620f47ba02c8c7e791692538b90261695071fe39f07ad122f92f01'), ('P03', 'Semtech LR1121 Pager Radio Integration.md', 548146, 34, 4, 'f8cba0fa3d85a0194c808c0f61a68d0ae502edb3aff5e153c0635a5c75d451f0'), ('P04', 'Native MeshCore ESP32-S3 Integration.md', 604180, 53, 3, '8bb4c3a674e01e4347335b789c8bd549d9bdf8c14ab844bb37ad313b042f8c35'), ('P05', 'Native Meshtastic Protocol Integration.md', 767890, 55, 4, '5995d2f5fcad0e4e42959ee5c99f83e19eb11f2525fe3869d4493e5e1cf8e5a8'), ('P06', 'T-LoRa Pager UI Integration.md', 477510, 36, 3, 'b43fbe765c049803dee66840fc0a4bc048776b7de4b8e2f78468bb62efb28652'), ('P07', 'T-LoRa Pager Power Architecture.md', 441572, 31, 2, 'ae42f5e46889a75769d76e816d0de43e52df4bc43588579173cd4eebe48305eb'), ('P08', 'ESP32-S3 Native SD Storage Architecture.md', 585757, 56, 4, '026b066c19b7925e1062be508e946b8b69809511619cc758bc7ee534ecf72f44'), ('P09', 'ESP32-S3 Pager Flashing and Recovery.md', 751359, 85, 3, '1b7570f7b6271024193bce8ebeb8e6cd530d6f213afcb1d8e8f58cf8ecaf17b8'), ('P10', 'Meshable OS Native Embedded Architecture for LILYGO T-LoRa Pager LR1121.md', 8705, 4, 0, '85e710bf034b34727ba4a787abd71de3d5833efa4062d0ed3339a543ef5091c4'), ('P11', 'Meshable OS T-LoRa Pager Integration.md', 612968, 35, 3, '8b62d3a19b678729ec456567f43f977ae7f0036310fe558972d09e081183621e'), ('P12', 'Meshable OS — Native Hardware and Firmware Integration Research.md', 46003, 8, 0, 'b690ad8451f52ff012467fb2a9afa23de168c3bd20dd1d8c3f6ca745507ad5fc'))
IMAGE_COLLISIONS = (('Semtech LR1121 Pager Radio Integration.md', 'f8cba0fa3d85a0194c808c0f61a68d0ae502edb3aff5e153c0635a5c75d451f0', '4e574302aa8cbb0127c4a1eaa1a849f6f36c6e840c49f75af78990ccad80ecbc', 'b4713da37e3abd78fc57b63023c3b62a9a901b7ed8bf5eddf35dbc4a88ac4b63'), ('Native MeshCore ESP32-S3 Integration.md', '8bb4c3a674e01e4347335b789c8bd549d9bdf8c14ab844bb37ad313b042f8c35', '6d4adfc967baf30f41ae5a0f458b061e88ef0cf2dec624042e1498124a73af43', '8b04d519288dce3ca9a572d484790df4b5c97db6543176fde55d452c2fc471da'), ('Native Meshtastic Protocol Integration.md', '5995d2f5fcad0e4e42959ee5c99f83e19eb11f2525fe3869d4493e5e1cf8e5a8', 'ed4ad4bf760257939e1d8b87e8ea5a79515b308e6d456a430a013de5fc4e785b', '311e26ecb24e17687c68f6c35f5f62ce927dda83f348f0bf6298125cfe42e67f'), ('Meshable OS T-LoRa Pager Integration.md', '8b62d3a19b678729ec456567f43f977ae7f0036310fe558972d09e081183621e', '8bdc76f9cafd9a58ecaa3674d113944018e572246ac11127b2c66745c238f0be', 'f94f1152f590c5a3dca5ba3f5ef1eed2eb671beb1310278eedd89a35d6703e52'))


def digest(data):
    return hashlib.sha256(data).hexdigest()


def reviewed_native_image_collision(rel, data, match):
    if rel.parent != RAW:
        return False
    end = data.find(b'\n', match.end())
    line = data[data.rfind(b'\n', 0, match.start())+1:end if end >= 0 else len(data)].rstrip(b'\r')
    if not re.fullmatch(rb'\[image\d+\]: <data:image/png;base64,[A-Za-z0-9+/=]+>', line):
        return False
    return (rel.name, digest(data), digest(line), digest(match.group())) in IMAGE_COLLISIONS


def verify_native_research(root):
    root = Path(root)
    folder = root / RAW
    paths = {folder/name for _,name,*_ in ORIGINALS}
    if folder.is_symlink() or not folder.is_dir() or set(folder.iterdir()) != paths:
        raise ValueError('Native research original inventory mismatch')
    rows = []
    spans = ['ID\tFirst line\tLast line\tExact span SHA256\tHeading']
    figures = ['ID\tLine\tMedia type\tDecoded bytes\tSHA256 of decoded image']
    for rid,name,size,count,fig_count,sha in ORIGINALS:
        path = folder/name
        if path.is_symlink() or not path.is_file() or not path.resolve().is_relative_to(root.resolve()):
            raise ValueError('Unsafe native research original')
        data = path.read_bytes()
        if len(data)!=size or digest(data)!=sha:
            raise ValueError('Native research original bytes changed: '+name)
        lines = data.splitlines(keepends=True)
        heads = [i for i,line in enumerate(lines) if re.match(rb'^#{1,6} +',line)]
        if len(heads)!=count or heads[0]!=0:
            raise ValueError('Native research heading count mismatch')
        for j,(a,b) in enumerate(zip(heads,heads[1:]+[len(lines)]),1):
            spans.append(f'{rid}-S{j:03}\t{a+1}\t{b}\t{digest(b"".join(lines[a:b]))}\t{lines[a].decode().strip()}')
        seen=set()
        for j,line in enumerate(lines,1):
            match=re.fullmatch(rb'\[image(\d+)\]: <data:image/([^;]+);base64,([A-Za-z0-9+/=]+)>',line.rstrip(b'\r\n'))
            if match:
                if match[1] in seen:
                    raise ValueError('Duplicate image reference')
                seen.add(match[1]);img=base64.b64decode(match[3],validate=True)
                figures.append(f'{rid}-F{match[1].decode()}\t{j}\t{match[2].decode()}\t{len(img)}\t{digest(img)}')
        if len(seen)!=fig_count:
            raise ValueError('Native research embedded figure count mismatch')
        rows.append(f'| {rid} | [{name}](raw-native/{quote(name)}) | {size} | {count} | {fig_count} | `{sha}` |')
    manifest=(root/BASE/'native-research-intake.md').read_text(encoding='utf-8')
    if re.findall(r'^\| P\d\d \| .*$',manifest,re.M)!=rows:
        raise ValueError('Native research manifest mismatch')
    for name,values in [('native-research-sections.txt',spans),('native-research-figures.txt',figures)]:
        if (root/BASE/name).read_text(encoding='utf-8')!='\n'.join(values)+'\n':
            raise ValueError('Native research ledger mismatch: '+name)
    return paths,len(spans)-1,len(figures)-1
