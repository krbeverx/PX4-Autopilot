"""DiagFRAM06C1B-1 SRAM-only staging utility (V7 development)."""
import argparse
import hashlib
import re
import secrets
import time
import zlib
from datetime import datetime, timezone
from pathlib import Path
import serial

SIZE = 16384
BLOCK = 32
COUNT = SIZE // BLOCK
SHA = '40830c750ccf79ab95cbe8c6cd2f58583a4d045d9cfc62edcb776c895ce0de9a'
CRC = 0x1f40fa9e

def crc_nuttx(data):
    return (zlib.crc32(data, 0xffffffff) ^ 0xffffffff) & 0xffffffff

def require(condition, message):
    if not condition:
        raise RuntimeError(message)

def fields(response, **expected):
    lines = response.splitlines()
    for key, value in expected.items():
        matches = [line.strip() for line in lines if line.strip().startswith(key + '=')]
        require(matches == [f'{key}={value}'], f'Unexpected {key}: {matches}')

def counters(response):
    result = tuple(int(x) for x in re.findall(r'^\s*(?:Calls|Blocks|Single calls|Multi calls|Maximum blocks|Bytes):\s*(\d+)\s*$', response, re.M))
    require(len(result) == 11, f'Unexpected statistics: {result}')
    require(not any(result[i] for i in (2,3,4,5,6,9,10)), 'Write or erase counters nonzero')
    return result

def extract_response(raw, cmd):
    # Normalize CR, CRLF and repeated CR; tolerate whitespace around echo/prompt.
    text = re.sub(r'\x1b\[[0-?]*[ -/]*[@-~]', '', raw.decode('ascii', errors='replace'))
    text = re.sub(r'\r+\n|\r+', '\n', text)
    lines = text.split('\n')
    for i, line in enumerate(lines[:-1]):
        echo = re.sub(r'^(?:nsh>\s*)+', '', line.strip()).strip()
        if echo == cmd:
            if lines[-1].strip() == 'nsh>':
                return '\n'.join(lines[i+1:-1])
    return None

class Console:
    def __init__(self, port, log):
        self.port, self.log = port, log
    def synchronize(self):
        # Drain pending output until quiet, with a bounded deadline.
        deadline = time.monotonic() + 5
        quiet = time.monotonic() + 0.4
        while time.monotonic() < deadline:
            chunk = self.port.read(self.port.in_waiting or 1)
            if chunk:
                self.log.write('SYNC RX: ' + repr(chunk) + '\n')
                quiet = time.monotonic() + 0.4
            elif time.monotonic() >= quiet:
                self.log.flush()
                return
        raise RuntimeError('Console did not become quiet')

    def command(self, cmd, timeout=10, allow_error=False):
        require(bool(cmd), 'Empty commands are not supported')
        self.log.write(f'\n>>> {cmd}\n'); self.log.flush()
        self.port.write((cmd + '\r').encode('ascii'))
        self.port.flush()
        deadline = time.monotonic() + timeout
        buf = bytearray()
        complete = False
        response = ''
        while time.monotonic() < deadline:
            chunk = self.port.read(self.port.in_waiting or 1)
            if chunk:
                buf.extend(chunk)
                self.log.write('RX: ' + repr(chunk) + '\n')
                response = extract_response(bytes(buf), cmd)
                if response is not None:
                    complete = True
                    break
        self.log.write(re.sub(r'\x1b\[[0-?]*[ -/]*[@-~]', '', buf.decode('ascii', errors='replace')).replace('\r\n', '\n') + '\n'); self.log.flush()
        require(complete, f'Command echo or completion prompt timeout: {cmd}')
        if not allow_error:
            require(not re.search(r'RESTORE_ERROR|RESTORE_REJECTED|command not found|PX4_ERR|\bERROR\b|Command prohibited', response, re.I), response)
        return response

def abort_owned(c, token):
    r = c.command(f'mtd restore abort {token}')
    require('RESTORE_ABORTED' in r.splitlines(), 'Missing abort marker')
    fields(r, RESTORE_STATE='IDLE', WRITE_ENABLED=0)
    fields(c.command('mtd restore status'), RESTORE_STATE='IDLE', BLOCKS_RECEIVED=0, BLOCKS_REQUIRED=512, CRC32='00000000', SESSION_ACTIVE=0, WRITE_ENABLED=0)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--port', default='COM6')
    p.add_argument('--image', type=Path, required=True)
    p.add_argument('--negative-crc', action='store_true', help='Test G: corrupt one bit in host memory and require CRC rejection')
    p.add_argument('--abort-after-validation', action='store_true', help='Clear owned session after successful validation')
    p.add_argument('--probe', action='store_true', help='20 read-only statistics transactions; no staging')
    p.add_argument('--log-dir', type=Path, default=Path('FRAM-staging'))
    a = p.parse_args()
    require(not (a.probe and a.negative_crc), 'Choose probe or negative CRC, not both')
    require(not (a.abort_after_validation and (a.probe or a.negative_crc)), 'Abort-after-validation requires positive staging')
    token = secrets.token_hex(16)
    data = a.image.read_bytes()
    require(len(data) == SIZE, 'Incorrect image size')
    require(hashlib.sha256(data).hexdigest() == SHA, 'Reference SHA256 mismatch')
    require(crc_nuttx(data) == CRC, 'Reference NuttX CRC mismatch')
    transfer_crc = CRC
    if a.negative_crc:
        modified = bytearray(data)
        modified[8192] ^= 1
        data = bytes(modified)
        transfer_crc = crc_nuttx(data)
        require(transfer_crc != CRC, 'Negative image CRC did not change')
        print(f'Negative image CRC={transfer_crc:08x}; original file unchanged')
    folder = a.log_dir / datetime.now(timezone.utc).strftime('%Y%m%dT%H%M%S_%fZ')
    folder.mkdir(parents=True, exist_ok=False)
    print(f'Reference image verified. Log: {folder}')
    with (folder / 'stage.log').open('w', encoding='utf-8') as log, serial.Serial(a.port, 115200, timeout=0.1, write_timeout=5) as port:
        c = Console(port, log)
        started = False
        try:
            c.synchronize()
            version = c.command('ver all')

            expected_identity = (
                'HW arch: PX4_FMU_V2',
                'HW type: V2',
                'PX4 git-hash: ef2f30815b36fc9eb85cc0cc2e685e482b33c631',
                'PX4 version: 1.15.4 0 (17761280)',
                'PX4 git-branch: diagnostic/fram-restore-guarded',
                'Vendor version: 1.0.5 0 (16778496)',
                'OS: NuttX',
                'OS version: Release 12.12.0 (202113279)',
                'OS git-hash: 1828e4173e0a0d8a93046e0c4147464b8310b7f3',
                'Build variant: framdiag',
                'Build datetime: Dec 13 2026 15:24:50',
            )

            version_lines = {
                line.strip() for line in version.splitlines()
            }

            for identity in expected_identity:
                require(
                    identity in version_lines,
                    f'Unexpected development firmware identity: {identity}'
                )

            status = c.command('mtd status')
            for pattern in (r'Raw isolation:\s+ACTIVE', r'No\. partitions:\s+0', r'Config result:\s+0', r'Raw capacity:\s+16384 bytes', r'blocksize:\s+32', r'erasesize:\s+32', r'neraseblocks:\s+512'):
                require(re.search(pattern, status), f'MTD check failed: {pattern}')
            initial = c.command('mtd restore status')
            fields(initial, RESTORE_STATE='IDLE', BLOCKS_RECEIVED=0, BLOCKS_REQUIRED=512, CRC32='00000000', SESSION_ACTIVE=0, WRITE_ENABLED=0)
            before = counters(c.command('mtd stats'))
            if a.probe:
                for i in range(20):
                    require(counters(c.command('mtd stats')) == before, 'Statistics changed')
                    print(f'Probe {i+1}/20 PASS')
                log.write('PROBE PASS\n')
                return
            started = True  # Begin may succeed even if its response is lost.
            start = time.monotonic()
            r = c.command(f'mtd restore begin {token}')
            require('RESTORE_BEGIN' in r.splitlines(), 'Missing begin marker')
            fields(r, BLOCK_SIZE=32, BLOCK_COUNT=512, CAPACITY=SIZE, WRITE_ENABLED=0)
            fields(c.command('mtd restore status'), RESTORE_STATE='RECEIVING', BLOCKS_RECEIVED=0, BLOCKS_REQUIRED=512, CRC32='00000000', SESSION_ACTIVE=1, WRITE_ENABLED=0)
            for i in range(COUNT):
                r = c.command(f'mtd restore block {token} {i:04d} {data[i*BLOCK:(i+1)*BLOCK].hex()}')
                fields(r, RESTORE_ACK=f'{i:04d}')
                if (i+1) % 64 == 0:
                    print(f'Acknowledged {i+1}/{COUNT}')
            fields(c.command('mtd restore status'), RESTORE_STATE='RECEIVING', BLOCKS_RECEIVED=512, BLOCKS_REQUIRED=512, CRC32='00000000', SESSION_ACTIVE=1, WRITE_ENABLED=0)
            if a.negative_crc:
                r = c.command(f'mtd restore validate {token}', allow_error=True)
                print(r)
                fields(r, RECEIVED_CRC32=f'{transfer_crc:08x}', RESTORE_STATE='IDLE', WRITE_ENABLED=0)
                require(re.search(r'^RESTORE_ERROR:.*CRC', r, re.M | re.I), 'Missing CRC rejection')
                require('RESTORE_VALIDATED' not in r, 'Incorrect image accepted')
                fields(c.command('mtd restore status'), RESTORE_STATE='IDLE', BLOCKS_RECEIVED=0, BLOCKS_REQUIRED=512, CRC32='00000000', SESSION_ACTIVE=0, WRITE_ENABLED=0)
                require(counters(c.command('mtd stats')) == before, 'FRAM counters changed during negative test')
                summary = f'PASS: 512 ACKs, incorrect CRC32={transfer_crc:08x} rejected, counters unchanged; SRAM reset to IDLE.'
                log.write(summary+'\n'); print(summary)
                return
            r = c.command(f'mtd restore validate {token}')
            require('RESTORE_VALIDATED' in r.splitlines(), 'Missing validation marker')
            fields(r, CAPACITY=SIZE, CRC32=f'{CRC:08x}', WRITE_ENABLED=0)
            fields(c.command('mtd restore status'), RESTORE_STATE='VALIDATED', BLOCKS_RECEIVED=512, BLOCKS_REQUIRED=512, CRC32=f'{CRC:08x}', SESSION_ACTIVE=1, WRITE_ENABLED=0)
            after = counters(c.command('mtd stats'))
            require(before == after, 'FRAM counters changed during staging')
            summary = f'PASS: 512 ACKs, CRC32={CRC:08x}, counters unchanged, elapsed={time.monotonic()-start:.2f}s; SRAM validated.'
            if not a.abort_after_validation:
                summary += ' Session remains VALIDATED.'
            if a.abort_after_validation:
                abort_owned(c, token)
                require(counters(c.command('mtd stats')) == before, 'FRAM counters changed during abort')
                summary += ' Authorized abort confirmed; final state IDLE.'
            log.write(summary+'\n'); print(summary)
        except (Exception, KeyboardInterrupt) as exc:
            log.write(f'FAIL: {exc}\n'); log.flush()
            if started:
                try:
                    c.synchronize()
                    current = c.command('mtd restore status')
                    if 'RESTORE_STATE=IDLE' in current.splitlines():
                        fields(current, RESTORE_STATE='IDLE', BLOCKS_RECEIVED=0, BLOCKS_REQUIRED=512, CRC32='00000000', SESSION_ACTIVE=0, WRITE_ENABLED=0)
                        print('Session already IDLE.')
                    else:
                        abort_owned(c, token)
                        print('Owned session abort confirmed.')
                except Exception as abort_error:
                    print(f'Abort NOT confirmed: {abort_error}. Reconnect and inspect status or cold restart.')
            raise

if __name__ == '__main__':
    main()
