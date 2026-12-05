#!/usr/bin/env python3
"""Generate the Win32 resource file and immutable expected file metadata."""
import json
import struct
from pathlib import Path

base = Path(__file__).resolve().parents[1]
manifest = json.loads((base / 'resources/packages/manifest.json').read_text(encoding='utf-8'))
names = ['vulkan-x64', 'vulkan-x86', 'directx11-x64', 'directx11-x86']
out = ['// Generated. Do not edit.', '#pragma once', '#include <stdint.h>',
       'struct PayloadFile { const wchar_t *path; unsigned offset, compressed, size; unsigned char sha[32]; };',
       'struct Payload { int resource; const wchar_t *exe; const PayloadFile *files; unsigned count; };']
rc = ['1 ICON "launcher/resources/vlither.ico"']
import zipfile
for idx, name in enumerate(names):
    p = manifest['packages'][name]
    zip_path = base / 'resources/packages' / p['archive']
    blob = zip_path.read_bytes()
    import hashlib
    if hashlib.sha256(blob).hexdigest() != p['sha256']:
        raise ValueError('Package SHA-256 mismatch: ' + name)
    rc.append(f'{101+idx} RCDATA "launcher/resources/packages/{p["archive"]}"')
    out.append(f'static const PayloadFile files_{idx}[] = {{')
    with zipfile.ZipFile(zip_path) as z:
        for f in p['files']:
            info = z.getinfo(f['path'])
            if info.compress_type not in (0, 8): raise ValueError('Unsupported compression')
            off = info.header_offset
            sig, = struct.unpack_from('<I', blob, off)
            if sig != 0x04034b50: raise ValueError('Invalid ZIP local header')
            namelen, extralen = struct.unpack_from('<HH', blob, off + 26)
            start = off + 30 + namelen + extralen
            if start + info.compress_size > len(blob): raise ValueError('Truncated ZIP')
            if info.compress_type != 8: raise ValueError('Only deflate supported')
            path = f['path'].replace('\\','/').replace('"','\\"')
            sha = ','.join('0x'+f['sha256'][i:i+2] for i in range(0,64,2))
            out.append(f'{{L"{path}",{start}u,{info.compress_size}u,{f["size"]}u,{{{sha}}}}},')
    out.append('};')
out.append('static const Payload payloads[] = {')
for idx, name in enumerate(names):
    p = manifest['packages'][name]
    out.append(f'{{{101+idx},L"{p["executable"]}",files_{idx},sizeof(files_{idx})/sizeof(files_{idx}[0])}},')
out.append('};')
(base / 'src/payload_generated.h').write_text('\n'.join(out)+'\n', encoding='utf-8')
(base / 'resources/payloads.rc').write_text('\n'.join(rc)+'\n', encoding='utf-8')
