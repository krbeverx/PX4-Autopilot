# PX4 Development and Qualification Workflow

Version 1.0 — 2026-12-14

## 1. Environment and responsibilities

This guide uses Windows 11, Ubuntu under WSL2, QGroundControl and a PX4/NuttX target. FMUv2 FRAM diagnostics are the worked example; select the appropriate board and commands for other projects.

| Environment | Prompt example | Responsibility |
|---|---|---|
| Windows PowerShell | `PS C:\>` | USB, host Python, serial utilities, archives |
| Ubuntu Bash | `user@host:~$` | Git, source editing, builds, ELF inspection |
| NuttX NSH | `nsh>` | Target identity, runtime diagnostics, hardware tests |
| QGroundControl | GUI | Firmware upload, MAVLink console, configuration |

Execute commands individually, without copying prompts or expected output. C++ source belongs in an editor, not a shell. Windows `C:\PX4-Firmware` corresponds to `/mnt/c/PX4-Firmware` in WSL.

## 2. Establish the host environment

**PowerShell**

```powershell
wsl --list --verbose
wsl --version
usbipd list
New-Item -ItemType Directory -Force C:\PX4-Firmware
Set-Location C:\PX4-Firmware
py -3 -m venv .venv
.\.venv\Scripts\python.exe -m pip install pyserial
.\.venv\Scripts\python.exe -m serial.tools.list_ports -v
```

For WSL USB access only, use `usbipd bind --busid <BUSID>` from elevated PowerShell if needed, then `usbipd attach --wsl --busid <BUSID>`. Substitute the actual bus ID. Detach with `usbipd detach --busid <BUSID>` before using Windows QGC or a Windows serial utility. Do not allow multiple applications to own the same serial port.

**Bash**

```bash
lsusb
ls -l /dev/ttyACM*
groups
arm-none-eabi-gcc --version
cmake --version
ninja --version
```

Install the toolchain appropriate to the selected PX4 release using its setup instructions. Record versions. USB access is not required for compilation.

## 3. Clone and establish a baseline

**Bash** (example fork and frozen tag)

```bash
mkdir -p ~/PX4
cd ~/PX4
git clone --recursive --branch v1.15.4-1.0.6 https://github.com/krbeverx/PX4-Autopilot.git PX4-Example
cd PX4-Example
git remote -v
git describe --tags --always --dirty
git rev-parse HEAD
git submodule status --recursive
git submodule status --recursive | grep -E '^[-+U]'
git status --short
```

The discrepancy check should produce no output (grep exit 1 means no matches). A tag checkout is detached; create a development branch before editing. Record all relevant submodule commits. Use `git submodule update --init --recursive` if necessary. Do not blindly update submodules to their latest branches.

## 4. Python environment

**Bash**

```bash
python3 -m venv .venv
source .venv/bin/activate
python -m pip install pip==24.0
python -m pip install -r Tools/setup/requirements.txt
which python3
python -m pip --version
```

The pip pin is a compatibility workaround for this legacy PX4 release, not a universal requirement. Keep each clone's environment separate. Record any dependency changes. Use `deactivate` before deleting an obsolete environment directory.


### Source Code Formatting and Whitespace Cleanup

**Environment: Ubuntu Bash**

Before building or committing source modifications, inspect the changes for formatting inconsistencies and trailing whitespace.

#### 1. Detect whitespace problems

```bash
git diff --check
```

No output indicates that Git detected no whitespace errors in the diff.

#### 2. Correct indentation within a specific function

The following example replaces exactly seven leading spaces with eight within the `mtd_restore()` function.

```bash
sed -i '/^static int mtd_restore(/,/^}/s/^ \{7\}\([^ ]\)/        \1/' src/systemcmds/mtd/mtd.cpp
```

Modify the function name, indentation count and source file as appropriate for other projects.

This command assumes the function's closing brace begins at column one.

#### 3. Remove trailing whitespace from specific lines

```bash
sed -i '/printf("WRITE_ENABLED=0\\n");/s/[[:blank:]]*$//' src/systemcmds/mtd/mtd.cpp
```

#### 4. Remove trailing whitespace throughout a source file

```bash
sed -i 's/[[:blank:]]*$//' src/systemcmds/mtd/mtd.cpp
```

Use this broader command only when whole-file whitespace cleanup is acceptable.

#### 5. Preview whitespace cleanup without modifying the file

```bash
sed 's/[[:blank:]]*$//' src/systemcmds/mtd/mtd.cpp | diff -u src/systemcmds/mtd/mtd.cpp -
```

#### 6. Verify the resulting changes

```bash
git diff --check
```

```bash
git diff --stat
```

```bash
git diff -- src/systemcmds/mtd/mtd.cpp
```

```bash
git status --short
```

**Acceptance criteria:**

- No reported whitespace errors.
- Consistent source code indentation.
- No unintended functional changes.
- No unrelated source modifications.

**Caution:** The `sed -i` option modifies the source file directly. Always review the resulting Git diff before building or committing.


## 5. Development branch and source changes

**Bash**

```bash
git switch -c diagnostic/example
git status --short
git diff
git diff --check
```

Define the milestone, acceptance tests, hardware safety constraints and rollback plan before editing. Keep changes narrowly scoped. If modifying NuttX, commit and publish the submodule change to an accessible fork before committing its new gitlink in PX4. Review `.gitmodules` URLs. Stage explicit paths rather than `git add .` to avoid temporary files, credentials, raw dumps and logs.

## 6. Build and inspect

**Bash** (FMUv2 diagnostic target; substitute the actual target for other boards)

```bash
make px4_fmu-v2_framdiag 2>&1 | tee /tmp/px4-development-build.log
echo ${PIPESTATUS[0]}
```

Read PIPESTATUS immediately. Exit 0 is required. Record flash, SRAM and remaining capacity. For a clean release build, remove only the intended generated target directory (`rm -rf build/px4_fmu-v2_framdiag`) and rebuild.

```bash
strings build/px4_fmu-v2_framdiag/px4_fmu-v2_framdiag.elf | grep -E 'WRITE_ENABLED=0|FRAM DIAG: RAW ISOLATION ACTIVE'
arm-none-eabi-nm build/px4_fmu-v2_framdiag/px4_fmu-v2_framdiag.elf | grep -E ' (mtd_main|nshterm_main|sercon_main)$'
arm-none-eabi-nm build/px4_fmu-v2_framdiag/px4_fmu-v2_framdiag.elf | grep -E ' (mavlink_main|commander_main|pwm_out_main|px4io_main|cdcacm_autostart_main)$'
```

These checks are specific to the isolated diagnostic target: the final command should return no matches. They are not appropriate absence requirements for normal flight firmware. ELF inspection is supporting evidence, not proof of runtime safety.

```bash
cp build/px4_fmu-v2_framdiag/px4_fmu-v2_framdiag.px4 /mnt/c/PX4-Firmware/example-development.px4
sha256sum /mnt/c/PX4-Firmware/example-development.px4
```

## 7. Flash and connect

Disconnect actuators/propellers and unnecessary power sources. Preserve parameters and any required nonvolatile backups before changing firmware. Confirm board identity and flash capacity. In Windows QGroundControl, use the Firmware page and custom firmware file option to upload the correct `.px4` package. Follow the connection prompts. Do not interrupt flashing.

Normal PX4: use QGC MAVLink Console when supported. Isolated framdiag: close QGC after flashing and open the Windows serial port in PuTTY (115200, 8N1, no flow control; USB CDC baud is nominal). Determine COM port rather than assuming COM6. Close PuTTY before using Python serial tools.

## 8. Runtime qualification

**NSH — normal PX4 examples**

```text
ver all
param status
param show SYS_AUTOSTART
param show MAV_SYS_ID
mtd status
```

Commands depend on build configuration. `param save` writes persistent storage; do not execute it in a read-only qualification phase. Never assume a diagnostic firmware supports normal flight modules.

**NSH — custom isolated FRAM example**

```text
ver all
mtd status
mtd restore status
mtd stats
mtd verify
mtd stats
ls /dev
ls /fs
```

Verify expected commit, board, variant, raw isolation, geometry and absence of registered FTL/BCH partitions. `mtd verify` is read-only in our custom firmware. `mtd stats` reports requests, not independently verified physical bus transfers. These custom commands are not standard PX4 features. For the SRAM-only release, require WRITE_ENABLED=0 and zero write/erase counters. Capture before/after counters and compare raw backup hashes. Test normal cases, invalid inputs, competing ownership, cold restart and recovery. Keep logs containing tokens or raw memory private.

**PowerShell — custom host utility examples**

```powershell
Set-Location C:\PX4-Firmware
.\.venv\Scripts\python.exe .\fram_stage_v8.py --help
.\.venv\Scripts\python.exe .\fram_backup_v2.py COM6 --output .\FRAM-Verification
Get-FileHash .\fram_stage_v8.py -Algorithm SHA256
```

Use the actual COM port and host utility matching the target release. V8 checks exact firmware identity and may reject detached-HEAD builds. Do not reuse the staging utility for a different protocol without review. Store verified raw backups on separate physical media.

## 9. Commit, tag and qualify release

**Bash**

```bash
git diff --check
git diff --cached --check
git diff --cached --stat
git status --short
```

Stage intended files explicitly and commit. Create an unused annotated version tag compatible with PX4 version parsing. Example syntax (replace version with an unused approved value):

```bash
git tag -a v1.15.4-1.0.7 -m "Describe qualified milestone"
```

Build again from the exact tagged commit; inspect and archive it. Repeat hardware acceptance tests on the tagged artifact before publication. A failed release candidate must not be silently substituted under a published tag. Never force-move a frozen tag.

```bash
git push -u origin diagnostic/example
git push origin v1.15.4-1.0.7
git ls-remote origin refs/heads/diagnostic/example 'refs/tags/v1.15.4-1.0.7*'
```

The annotated tag object differs from its dereferenced commit (`^{}`). Verify the dereferenced commit matches the qualified source.

## 10. Independent build and archive

Clone the published tag recursively into a new directory. Verify commits, submodules and clean tracked source. Create a separate Python environment and repeat the build and ELF inspection. Archive under a distinct independent filename. Successful compilation establishes build reproducibility, not byte-for-byte equivalence or hardware qualification. Do not flash the independent build unless explicitly required.

**Bash — archive example**

```bash
cd /mnt/c/PX4-Firmware
sha256sum example-development.px4 > example-firmware.sha256
sha256sum -c example-firmware.sha256
```

For actual releases include both qualified and independent firmware in the manifest. Preserve build logs, host utility and its checksum, test records, backup manifests and release notes. Verify known reference hashes, not just newly generated manifests. Do not publish private FRAM dumps or session logs.

## 11. Release record and freeze

Document purpose, scope, source and submodule hashes, tag, target, build environment, memory usage, artifact hashes, test results, unresolved issues, rollback and next milestone. Commit documentation separately after the firmware tag. Keep Markdown files nonexecutable and check whitespace.

```bash
chmod 644 Tools/diagnostics/releases/example.md
git add Tools/diagnostics/releases/example.md
git diff --cached --check
git diff --cached --summary
```

Publish the documentation commit and verify that the frozen tag is unchanged. Retain independent verification directories unchanged. Record limitations rather than treating a passing build as flight qualification.

## 12. Release gates

- [ ] Baseline and rollback identified
- [ ] Development changes reviewed and built
- [ ] Development hardware tests passed
- [ ] Exact source committed and tagged
- [ ] Clean tagged build and ELF inspection passed
- [ ] Tagged artifact hardware tests passed
- [ ] Branch/tag published and verified
- [ ] Independent recursive build and inspection passed
- [ ] Archives and checksums verified
- [ ] Release documentation published; tag unchanged

This workflow is based on the FMUv2 diagnostic project. Other targets require their own hardware acceptance criteria, safety assessment and operational qualification.
