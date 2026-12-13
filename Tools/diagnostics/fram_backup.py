"""DiagFRAM06B read-only backup utility. Requires pyserial."""
import argparse
import hashlib
import json
import re
import time
import zlib
from datetime import datetime, timezone
from pathlib import Path

EXPECTED = 0x1f40fa9e


def crc32_nuttx(data):
    return (zlib.crc32(data, 0xffffffff) ^ 0xffffffff) & 0xffffffff


def parse_dump(line, expected):
    while line() != 'FRAM_DUMP_BEGIN':
        pass
    for header in ('BLOCK_SIZE=32', 'BLOCK_COUNT=512', 'CAPACITY=16384'):
        if line() != header:
            raise ValueError(f'Expected {header}')
    data = bytearray()
    for i in range(512):
        record = line()
        match = re.fullmatch(r'BLOCK (\d{4}) ([0-9a-fA-F]{64})', record)
        if not match or int(match[1]) != i:
            raise ValueError(f'Invalid or missing block {i}: {record!r}')
        data.extend(bytes.fromhex(match[2]))
    match = re.fullmatch(r'CRC32=([0-9a-fA-F]{8})', line())
    if not match or line() != 'FRAM_DUMP_END':
        raise ValueError('Missing CRC or completion marker')
    crc = crc32_nuttx(data)
    if len(data) != 16384 or crc != int(match[1], 16) or crc != expected:
        raise ValueError(f'Length or CRC validation failed: {len(data)} bytes, {crc:08x}')
    return bytes(data)


def capture(port, log, expected):
    deadline = time.monotonic() + 120
    def line():
        while time.monotonic() < deadline:
            raw = port.read_until(b'\n', 4096)
            if raw:
                log.write(raw)
                log.flush()
                if not raw.endswith(b'\n'):
                    raise ValueError('Incomplete serial line')
                return raw.decode('ascii', errors='strict').strip()
        raise TimeoutError('FRAM transfer timed out')
    port.reset_input_buffer()
    port.write(b'mtd dump\r')
    port.flush()
    return parse_dump(line, expected)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('port', nargs='?', help='Windows COM port, e.g. COM4')
    parser.add_argument('--output', type=Path, default=Path('FRAM-backups'))
    parser.add_argument('--check-log', type=Path, help='Validate an existing capture without opening a serial port')
    args = parser.parse_args()
    if args.check_log:
        try:
            with args.check_log.open('rb') as log:
                def line():
                    raw = log.readline()
                    if not raw or not raw.endswith(b'\n'):
                        raise ValueError('Incomplete capture log')
                    return raw.decode('ascii').strip()
                data = parse_dump(line, EXPECTED)
            print(f'PASS: {len(data)} bytes')
            print(f'NuttX CRC32: {crc32_nuttx(data):08x}')
            print(f'Standard CRC32: {zlib.crc32(data):08x}')
            print(f'SHA256: {hashlib.sha256(data).hexdigest()}')
            return 0
        except Exception as exc:
            print(f'FAIL: {exc}')
            return 1
    if not args.port:
        parser.error('Specify a COM port or --check-log')
    import serial
    folder = args.output / datetime.now(timezone.utc).strftime('%Y%m%dT%H%M%S_%fZ')
    folder.mkdir(parents=True, exist_ok=False)
    images = []
    try:
        with serial.Serial(args.port, 115200, timeout=2, write_timeout=5,
                           xonxoff=False, rtscts=False, dsrdtr=False) as port:
            time.sleep(2)
            for i in (1, 2):
                with (folder / f'capture{i}.log').open('xb') as log:
                    images.append(capture(port, log, EXPECTED))
                print(f'Capture {i}: CRC32 {EXPECTED:08x}, 16384 bytes')
                time.sleep(1)
        if images[0] != images[1]:
            raise ValueError('Independent captures differ')
        for i, data in enumerate(images, 1):
            (folder / f'fram{i}.bin').write_bytes(data)
        digest = hashlib.sha256(images[0]).hexdigest()
        (folder / 'manifest.json').write_text(json.dumps({'size': 16384, 'crc32_nuttx': f'{EXPECTED:08x}', 'crc32_standard': f'{zlib.crc32(images[0]):08x}', 'sha256': digest, 'port': args.port, 'captures_equal': True}, indent=2) + '\n')
        print(f'PASS: two identical captures\nSHA256: {digest}\nSaved: {folder.resolve()}')
    except Exception as exc:
        print(f'FAIL: {exc}\nDiagnostic files: {folder.resolve()}')
        return 1
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
