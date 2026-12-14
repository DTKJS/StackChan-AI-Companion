"""Assemble a clean K151 Neon image, without opening a serial port or reading a device."""
from pathlib import Path
from hashlib import sha256
import struct
import sys
import zlib


def assemble(images):
    def load(name):
        return (images / name).read_bytes()
    boot = load('bootloader.bin')
    table = load('partitions.bin')
    app = load('StackChanStatus.ino.bin')
    frames = load('neon-midpoints.bin')
    if sha256(table).hexdigest() != 'e30325eb0665f4d444b31903f2b079372cb4f146d3d0606500b768b475d61a5c':
        raise ValueError('Not the expected 16 MiB K151 partition table')
    for payload, limit in ((boot, 0x8000), (app, 0x4f0000)):
        if not 24 < len(payload) <= limit or payload[0] != 0xe9 or payload[12:14] != b'\x09\x00':
            raise ValueError('Check ESP32-S3 image size and chip ID')
        if payload[23] != 1 or sha256(payload[:-32]).digest() != payload[-32:]:
            raise ValueError('ESP32 image hash failed')
    if len(frames) != 3619802 or zlib.crc32(frames) != 0x178dd711:
        raise ValueError('Wrong Neon 30 FPS midpoint data')
    # ota_0 sequence=1, ESP_OTA_IMG_VALID=2. Do not clone flash/NVS from a device.
    seq = struct.pack('<I', 1)
    record = seq + b'\xff' * 20 + struct.pack('<II', 2, zlib.crc32(seq, 0xffffffff))
    data = bytearray(b'\xff') * 0x1000000
    for offset, blob in [(0, boot), (0x8000, table), (0xd000, record),
                         (0x20000, app), (0x9f0000, frames)]:
        data[offset:offset+len(blob)] = blob
    return data


if __name__ == '__main__':
    if len(sys.argv) != 3:
        raise SystemExit('usage: python build_image.py IMAGES_DIR NEW_OUTPUT.bin')
    data = assemble(Path(sys.argv[1]))
    with Path(sys.argv[2]).open('xb') as f:
        f.write(data)
    print(sha256(data).hexdigest(), sys.argv[2])
