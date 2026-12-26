"""Reconstitute the v1.3 release image exactly as flashed, filling unused memory with FF."""
from pathlib import Path
import hashlib
import sys

hex_bytes = Path(sys.argv[1]).read_bytes()
assert hashlib.sha256(hex_bytes).hexdigest() == '5fe70ab76277d17875284602d2d92637d3d5cca409321b5a81399e6ff17ac746'
flash = bytearray([255] * 32768)
end = False
for line in hex_bytes.splitlines():
    assert line.startswith(b':') and not end
    rec = bytes.fromhex(line[1:].decode('ascii'))
    assert not (sum(rec) & 255) and len(rec) == rec[0]+5
    start = int.from_bytes(rec[1:3], 'big')
    assert rec[3] in (0, 1)
    if rec[3] == 1:
        end = True
    else:
        assert start + rec[0] <= len(flash)
        flash[start:start+rec[0]] = rec[4:-1]
assert end and hashlib.sha256(flash).hexdigest() == '7db45bcded5ec1d260bc0bc156e19d61d51360b720f1d11964b54ed4cd85ce35'
Path(sys.argv[2]).write_bytes(flash)
