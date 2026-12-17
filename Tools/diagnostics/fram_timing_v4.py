"""DiagFRAM06C1B-2B SRAM-only autonomous watchdog qualification utility V2."""
import argparse
import hashlib
import json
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


IDENTITY = (
    'HW arch: PX4_FMU_V2', 'HW type: V2',
    'PX4 git-hash: ba59d91d1dd684c7498ba9a76ac533e21a46655e',
    'PX4 version: 1.15.4 0 (17761280)',
    'PX4 git-branch: diagnostic/fram-restore-authorization',
    'Vendor version: 1.0.6 0 (16778752)', 'OS: NuttX',
    'OS version: Release 12.12.0 (202113279)',
    'OS git-hash: 1828e4173e0a0d8a93046e0c4147464b8310b7f3',
    'Build variant: framdiag', 'MCU: STM32F42x, rev. Y',
)

class Timing:
    def __init__(self, c, data):
        self.c, self.data = c, data
        self.token = None
        self.previous = None
        self.session_baseline = None

    def status(self, state, count=0, reason=None):
        r = self.c.command('mtd restore status')
        fields(r, RESTORE_STATE=state, BLOCKS_RECEIVED=count,
               BLOCKS_REQUIRED=512, SESSION_ACTIVE=int(state != 'IDLE'),
               CRC32=f'{CRC:08x}' if state == 'VALIDATED' else '00000000',
               IDLE_TIMEOUT_MS=30000, MAX_LIFETIME_MS=300000, WRITE_ENABLED=0)
        values = []
        for key in ('SESSION_AGE_MS', 'SESSION_IDLE_MS'):
            m = re.findall(r'^' + key + r'=(\d+)$', r, re.M)
            require(len(m) == 1, f'Missing or duplicate {key}')
            values.append(int(m[0]))
        age, idle = values
        require(0 <= idle <= age, 'Invalid timing relationship')
        if state == 'IDLE':
            require(age == idle == 0, 'Idle timestamps not cleared')
        fields(r, WATCHDOG_RUNNING=1, WATCHDOG_HEALTHY=1,
               WATCHDOG_HEALTH_REASON='NONE', WATCHDOG_MUTEX_FAULT=0,
               WATCHDOG_SCHEDULE_FAULT=0, WATCHDOG_TIMING_FAULT=0,
               WATCHDOG_INTERVAL_MS=250, WATCHDOG_STALE_MS=2000,
               WATCHDOG_SEEN_CALLBACK=1, WATCHDOG_SEEN_CHECK=1,
               WATCHDOG_MUTEX_ERRORS=0, WATCHDOG_SCHEDULE_ERRORS=0,
               HEALTH_INVALIDATIONS=0, INFRASTRUCTURE_INVALIDATIONS=0)
        keys = ('WATCHDOG_CALLBACKS', 'WATCHDOG_CHECKS', 'WATCHDOG_LOCK_MISSES',
                'WATCHDOG_EXPIRATIONS', 'COMMAND_EXPIRATIONS',
                'WATCHDOG_HEARTBEAT_AGE_MS', 'WATCHDOG_CHECK_AGE_MS')
        snapshot = {}
        for key in keys:
            matches = re.findall(r'^' + key + r'=(\d+)$', r, re.M)
            require(len(matches) == 1, f'Missing or duplicate {key}')
            snapshot[key] = int(matches[0])
        require(snapshot['WATCHDOG_CALLBACKS'] >= snapshot['WATCHDOG_CHECKS'] > 0,
                'Invalid watchdog check counts')
        for key in keys[-2:]:
            require(snapshot[key] < 2000, f'Stale {key}')
        if self.previous is not None:
            for key in keys[:-2]:
                require(snapshot[key] >= self.previous[key], f'Counter regressed: {key}')
        require('RESTORE_EXPIRED:' not in r, 'Command-driven expiration detected')
        if self.session_baseline is not None:
            base = self.session_baseline
            require(snapshot['COMMAND_EXPIRATIONS'] == base['COMMAND_EXPIRATIONS'],
                    'Command expiration counter changed')
            require(snapshot['WATCHDOG_EXPIRATIONS'] == base['WATCHDOG_EXPIRATIONS'] + int(reason is not None),
                    'Unexpected autonomous expiration delta')
            if reason:
                fields(r, LAST_EXPIRATION_REASON=reason)
                require(snapshot['WATCHDOG_CHECKS'] > base['WATCHDOG_CHECKS'], 'Watchdog did not progress')
        self.previous = snapshot
        return age, idle

    def begin(self):
        self.status('IDLE')
        self.session_baseline = self.previous.copy()
        self.token = secrets.token_hex(16)
        self.start = time.monotonic()
        r = self.c.command(f'mtd restore begin {self.token}')
        require('RESTORE_BEGIN' in r.splitlines(), 'Missing begin marker')
        fields(r, BLOCK_SIZE=32, BLOCK_COUNT=512, CAPACITY=SIZE, WRITE_ENABLED=0)
        self.status('RECEIVING')

    def wait(self, seconds):
        deadline = self.start + seconds
        remaining = deadline - time.monotonic()
        require(remaining > -1,
                f'Host missed scheduled time {seconds}s')

        time.sleep(max(0, remaining))

        elapsed = time.monotonic() - self.start
        lateness = elapsed - seconds

        self.c.log.write(
            f'HOST_TIMING: target={seconds:.3f}s '
            f'elapsed={elapsed:.3f}s '
            f'lateness={lateness:.3f}s\n'
        )
        self.c.log.flush()

        require(lateness < 1.0,
                f'Host wakeup late: {lateness:.3f}s')

    def block(self, i):
        r = self.c.command(f'mtd restore block {self.token} {i:04d} {self.data[i*BLOCK:(i+1)*BLOCK].hex()}')
        fields(r, RESTORE_ACK=f'{i:04d}')
        require('RESTORE_EXPIRED:' not in r, 'Block expired')

    def expired(self, reason):
        self.status('IDLE', reason=reason)
        r = self.c.command(f'mtd restore validate {self.token}', allow_error=True)
        require('RESTORE_REJECTED: Invalid session token' in r.splitlines(), 'Expired token accepted')
        fields(r, RESTORE_STATE='IDLE', WRITE_ENABLED=0)
        self.token = None
        self.session_baseline = None

    def a5(self):
        self.begin(); self.wait(15)
        age, idle = self.status('RECEIVING')
        require(13000 <= idle <= 18000, 'Unexpected pre-block idle time')
        self.block(0)
        age2, idle2 = self.status('RECEIVING', 1)
        require(age2 >= age and idle2 < 2000, 'Block did not refresh inactivity')
        self.wait(35)
        age, idle = self.status('RECEIVING', 1)
        require(33000 <= age <= 38000 and 17000 <= idle <= 23000, 'Refresh timing mismatch')
        self.wait(49); self.expired('Session inactivity timeout')

    def a6(self):
        self.begin(); self.wait(15)
        wrong = secrets.token_hex(16)
        require(wrong != self.token, 'Token collision')
        r = self.c.command(f'mtd restore block {wrong} 0000 ' + '00'*32, allow_error=True)
        require('RESTORE_REJECTED: Invalid session token' in r.splitlines(), 'Unauthorized block not rejected')
        fields(r, RESTORE_STATE='RECEIVING', WRITE_ENABLED=0)
        age, idle = self.status('RECEIVING')
        require(13000 <= idle <= 18000 and age-idle < 1000, 'Unauthorized command refreshed timer')
        self.wait(34); self.expired('Session inactivity timeout')

    def a7(self):
        self.begin()
        for t in (10, 20, 25):
            self.wait(t); age, idle = self.status('RECEIVING')
            require(abs(age-t*1000)<3000 and age-idle<1000, 'Status refreshed timer')
        self.wait(34); self.expired('Session inactivity timeout')

    def a8(self):
        self.begin()

        for i, t in enumerate(range(10, 290, 10)):
            self.wait(t)
            self.block(i)

            age, idle = self.status('RECEIVING', i+1)

            require(abs(age-t*1000) < 3000 and idle < 2000,
                    'Lifetime/activity timing mismatch')

            print(f'A8: {t}/300 seconds', flush=True)

        # Confirm the session remains active near its limit.
        # This status query must not refresh inactivity.
        self.wait(290)

        age, idle = self.status('RECEIVING', 28)

        require(abs(age-290000) < 3000,
                'Pre-expiration lifetime mismatch')

        require(8000 <= idle <= 12000,
                'Pre-expiration inactivity mismatch')

        print('A8: 290s active-session check PASS', flush=True)

        # Maximum lifetime must expire before inactivity.
        self.wait(304)
        self.expired('Maximum session lifetime exceeded')

    def a9(self):
        self.begin()
        for i in range(COUNT):
            self.block(i)
        r = self.c.command(f'mtd restore validate {self.token}')
        require('RESTORE_VALIDATED' in r.splitlines(), 'Validation failed')
        fields(r, CAPACITY=SIZE, CRC32=f'{CRC:08x}', WRITE_ENABLED=0)
        _, idle = self.status('VALIDATED', COUNT)
        require(idle<2000, 'Validation did not refresh timer')
        time.sleep(34); self.expired('Session inactivity timeout')

    def cleanup(self):
        if self.token:
            self.c.synchronize()
            r = self.c.command('mtd restore status')
            if 'RESTORE_STATE=IDLE' not in r.splitlines():
                abort_owned(self.c, self.token)
            self.session_baseline = None
            self.status('IDLE'); self.token = None


def verify(c):
    before = counters(c.command('mtd stats'))
    r = c.command('mtd verify')
    for pattern in (r'^RESULT: PASS$', r'^\s*Single CRC32:\s*0x1f40fa9e\s*$',
                    r'^\s*Multi CRC32:\s*0x1f40fa9e\s*$', r'^\s*Mismatches:\s*0\s*$'):
        require(re.search(pattern, r, re.M), f'FRAM verification failed: {pattern}')
    after = counters(c.command('mtd stats'))
    require(tuple(b-a for a,b in zip(before,after)) == (576,1024,0,0,0,0,0,576,32768,0,0), 'Unexpected verification counter delta')
    return after


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('port', nargs='?', default='COM6')
    p.add_argument('--image', type=Path, required=True)
    mode = p.add_mutually_exclusive_group()
    mode.add_argument('--probe', action='store_true')
    mode.add_argument('--validated-only', action='store_true')
    mode.add_argument('--remaining-only', action='store_true')
    p.add_argument('--log-dir', type=Path, default=Path('FRAM-timing-v4'))

    a = p.parse_args()
    data = a.image.read_bytes()
    require(len(data)==SIZE and hashlib.sha256(data).hexdigest()==SHA and crc_nuttx(data)==CRC, 'Reference image mismatch')
    folder = a.log_dir / datetime.now(timezone.utc).strftime('%Y%m%dT%H%M%S_%fZ')
    folder.mkdir(parents=True, exist_ok=False)
    summary = {
        'result': 'FAIL',
        'tests': {},
        'mode': (
            'probe' if a.probe else
            'validated-only' if a.validated_only else
            'remaining-only' if a.remaining_only else
            'qualification'
        ),
        'reference_sha256': SHA,
        'cold_restart': 'NOT TESTED'
    }
    print(f'Log directory: {folder}', flush=True)
    try:
        with (folder/'timing.log').open('w', encoding='utf-8') as log, serial.Serial(a.port,115200,timeout=0.1,write_timeout=5) as port:
            c = Console(port,log); t = Timing(c,data)
            try:
                c.synchronize()
                version = c.command('ver all')
                for line in IDENTITY:
                    require(line in version.splitlines(), f'Firmware identity mismatch: {line}')
                r = c.command('mtd status')
                for pattern in (r'Raw isolation:\s+ACTIVE',r'No\. partitions:\s+0',r'Config result:\s+0',r'Raw capacity:\s+16384 bytes',r'blocksize:\s+32',r'erasesize:\s+32',r'neraseblocks:\s+512'):
                    require(re.search(pattern,r), f'Isolation check failed: {pattern}')
                t.status('IDLE')
                baseline = verify(c)
                summary['tests']['T0']='PASS'
                if a.probe:
                    for i in range(20):
                        t.status('IDLE')
                        require(counters(c.command('mtd stats'))==baseline,'Probe counters changed')
                        print(f'Probe {i+1}/20 PASS',flush=True)
                    summary['tests']['probe']='PASS'
                else:
                    selected_tests = (
                        ('a9',) if a.validated_only else
                        ('a8', 'a9') if a.remaining_only else
                        ('a5', 'a6', 'a7', 'a8', 'a9')
                    )

                    for name in selected_tests:
                        print(f'Starting {name.upper()}',flush=True)
                        summary['tests'][name.upper()]='FAIL'
                        start=time.monotonic()
                        getattr(t,name)()
                        require(counters(c.command('mtd stats'))==baseline,'FRAM counters changed during timing test')
                        summary['tests'][name.upper()]='PASS'
                        print(f'{name.upper()} PASS ({time.monotonic()-start:.2f}s)',flush=True)
                    t.status('IDLE')
                    summary['final_counters']=verify(c)
                    summary['tests']['final_CRC_and_counters']='PASS'
                    summary['final_watchdog'] = t.previous
                summary['result']='PASS'
            except (Exception,KeyboardInterrupt) as exc:
                log.write(f'FAIL: {exc}\n'); log.flush()
                try:
                    t.cleanup()
                except Exception as cleanup_error:
                    summary['cleanup_error']=str(cleanup_error)
                    print('Cleanup NOT confirmed; inspect console or cold restart.',flush=True)
                raise
    except (Exception,KeyboardInterrupt) as exc:
        summary['error']=str(exc)
        raise
    finally:
        (folder/'summary.json').write_text(json.dumps(summary,indent=2)+'\n',encoding='utf-8')
        print(f"{summary['result']}: {folder}",flush=True)

if __name__ == '__main__':
    main()
