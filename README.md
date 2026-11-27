# LCD2USB - AI CODED

Native LCD2USB support for AmigaOS 3.x and the Poseidon USB stack (68k).

LCD2USB-Amiga controls HD44780-compatible character displays equipped with an LCD2USB USB interface. Use it as a command-line utility, or as a lightweight background display manager that periodically executes ordinary AmigaDOS commands and displays their output.

No widgets, plugins, libusb, ixemul, amiport, LCD4Linux, LCDproc or custom Poseidon class are required. The USB interface is accessed directly through `poseidon.library`.

**Current source revision:** 0.4 / POC4 AUTOCONNECT. The POC3 CONFIG baseline is hardware-validated; the POC4 startup retry extension is host-tested and awaits explicit target validation.

## Contents

- [Requirements](#requirements)
- [Build from source](#build-from-source)
- [Installation and quick start](#installation-and-quick-start)
- [Command reference](#command-reference)
- [Displaying command output with EXEC](#displaying-command-output-with-exec)
- [Automatic updates with CONFIG](#automatic-updates-with-config)
- [Configuration reference](#configuration-reference)
- [Background operation and startup](#background-operation-and-startup)
- [Startup retry and GIVEUP](#startup-retry-and-giveup)
- [Testing and troubleshooting](#testing-and-troubleshooting)
- [Hardware validation](#hardware-validation)
- [Implementation notes](#implementation-notes)
- [Credits and references](#credits-and-references)

## Requirements

### Amiga

- AmigaOS 3.1 or compatible 68k environment.
- Poseidon USB stack and a functioning host controller driver. The application requests `poseidon.library` version 4 or newer; Poseidon 6.2 is the tested baseline.
- One LCD2USB-compatible USB interface with vendor ID `0403` and product ID `C630`, connected to a compatible character LCD.
- A working `RAM:` volume for temporary command output and `C:`/`S:` for the suggested installation.

The executable is built for the Motorola 68000 instruction set. PiStorm is not a build requirement. Real hardware validation has been performed on an Amiga 600 with PiStorm/Emu68, Poseidon 6.2 and `dwc2usb.device`; other CPU and USB controller configurations have not been verified.

### Display compatibility

| Geometry | CLI / configuration value |
| --- | --- |
| 16 columns, 2 rows | `16x2` |
| 20 columns, 2 rows | `20x2` |
| 40 columns, 2 rows | `40x2` |
| 16 columns, 4 rows | `16x4` |
| 20 columns, 4 rows | `20x4` |
| 40 columns, 4 rows | `40x4` |

These geometries are implemented in the driver; not all have been tested on physical displays. A 40x4 display requires two LCD controllers, with rows 1–2 on the first and rows 3–4 on the second. The geometry must be specified manually; firmware controller detection does not determine the LCD dimensions.

**Important:** an HD44780 display with an I²C backpack, a USB-to-serial adapter or a generic USB-I²C adapter is not an LCD2USB interface. Matching the display geometry alone is not sufficient. Even a matching VID/PID does not guarantee protocol compatibility for third-party hardware.

## Build from source

The supplied `BUILD.sh` is intended for a Linux/Debian cross-development environment. Obtain the repository sources (including `src/`, `tests/` and `BUILD.sh`) and open a terminal in the repository root.

Requirements:

- `m68k-amigaos-gcc` (the existing GCC 6.5.0b Amiga toolchain was used for earlier validated builds; see [amiga-gcc](https://github.com/bebbo/amiga-gcc)).
- Amiga NDK headers and target libraries, including `libamiga` and the native C runtime.
- Poseidon SDK headers: `proto/poseidon.h`, `libraries/poseidon.h`, `inline/poseidon.h`, `clib/poseidon_protos.h`.
- A host C compiler (`cc`) for the optional regression tests.

```sh
chmod +x BUILD.sh
NDK_INC=/opt/amiga/m68k-amigaos/ndk-include \
POSEIDON_INC=/path/to/poseidon-sdk/include \
./BUILD.sh all
```

Replace `/path/to/poseidon-sdk/include` with the actual SDK include directory. It must contain the `proto`, `libraries`, `inline` and `clib` subdirectories. If the SDK and NDK are already installed at the script defaults, `./BUILD.sh all` is sufficient.

| Build command | Action |
| --- | --- |
| `./BUILD.sh all` | Run host tests, then cross-compile the Amiga executable |
| `./BUILD.sh host` | Run host regression tests only; no Amiga SDK required |
| `./BUILD.sh amiga` | Cross-compile only |
| `./BUILD.sh` | Same as `amiga` |
| `./BUILD.sh clean` | Remove generated executables from `dist/` |

Environment overrides:

| Variable | Default |
| --- | --- |
| `AMIGA_CC` (alias `M68K_CC`) | `m68k-amigaos-gcc` |
| `HOST_CC` | `cc` |
| `NDK_INC` | `/opt/amiga/m68k-amigaos/ndk-include` |
| `POSEIDON_INC` (alias `POSEIDON_SDK`) | `/root/rtlsdr/poseidon-sdk/include` |

Native build flags include `-std=gnu99 -O2 -m68000 -noixemul -DIPTR=ULONG`; the executable links with `-lamiga`. The SDK path in the default script is specific to the original development setup, not a required directory layout.

The Amiga executable is generated at:

```text
dist/LCD2USB
```

Transfer that file in binary mode to your Amiga. The source package does not bundle the cross-compiler, NDK, Poseidon SDK or LCD firmware.

## Installation and quick start

1. Install and configure Poseidon for your USB controller, if not already installed.
2. Connect the LCD2USB display. In Trident, verify that the device is detected as `0403:C630`.
3. Transfer `dist/LCD2USB`, `LCD2USB.conf` and `TEST.conf` to the Amiga. Assuming the files are in the current directory, install them with:

   ```amigados
   Copy LCD2USB C:LCD2USB
   Protect C:LCD2USB +e
   Copy LCD2USB.conf S:LCD2USB.conf
   ```

4. Open an Amiga Shell and run:

   ```amigados
   Stack 16384
   LCD2USB INFO
   LCD2USB ECHO
   LCD2USB DEMO 16x2
   ```

   Replace `16x2` with your actual geometry. `INFO` reports the firmware version and controller/key bitmaps. `ECHO` should report `[ECHO] 100/100 PASS`; `DEMO` should display `AmigaOS 3.1` and `Poseidon USB OK!`. Inspect the display itself, since successful USB transfers alone do not prove correct LCD output.

5. Try ordinary text and a standard AmigaDOS command:

   ```amigados
   LCD2USB CLEAR
   LCD2USB WRITE 16x2 1 1 "Hello Amiga!"
   LCD2USB EXEC 16x2 2 1 "Echo Native Poseidon"
   ```

Keep the LCD connected during execution. Do not manually release its application binding in Trident while the program is running. No additional `.class` file is needed.

## Command reference

Commands are uppercase. Geometry values use a lowercase `x`. Row and column coordinates start at **1**. Quote text, external commands and file paths containing spaces.

| Syntax | Description |
| --- | --- |
| `LCD2USB` | Same as `INFO` |
| `LCD2USB HELP` | Print command usage (`?` also accepted) |
| `LCD2USB INFO` | Read firmware version, detected controller mask and key bitmap |
| `LCD2USB ECHO` | Verify 100 USB echo transactions without altering the display |
| `LCD2USB DEMO [geometry]` | Run ECHO, read device information, clear and display sample text; defaults to `16x2` |
| `LCD2USB CLEAR` | Clear the LCD and normalize display/entry mode |
| `LCD2USB WRITE geometry row column "text"` | Write literal text at a given position |
| `LCD2USB EXEC geometry row column "command"` | Display the first line of a command's standard output |
| `LCD2USB BRIGHTNESS value` | Set backlight level, integer 0–255 |
| `LCD2USB CONTRAST value` | Set contrast, integer 0–255 |
| `LCD2USB KEYS` | Read the optional hardware button bitmap; hardware validation pending |
| `LCD2USB CHECK file` | Validate a configuration without opening USB or executing commands |
| `LCD2USB CONFIG file` | Run the persistent display manager |

`WRITE` does not erase existing characters after the new text. It rejects strings that exceed the remaining row width. Use `CLEAR` first, supply trailing spaces, or use `EXEC` if automatic padding is desired. `WRITE` sends raw LCD character codes; there is no Unicode conversion.

### Backlight and contrast

```amigados
LCD2USB BRIGHTNESS 128
LCD2USB BRIGHTNESS 255
LCD2USB CONTRAST 128
```

The original LCD2USB firmware stores these settings in EEPROM. Avoid rapid fades, repeated polling writes and unnecessary setting changes. The driver does not change either setting during `INFO`, `ECHO` or `DEMO`.

### Return codes

| Code | Meaning |
| --- | --- |
| `0` | Success, valid configuration, or normal cancellation of an idle CONFIG wait |
| `10` | Invalid arguments/configuration, command capture failure, USB/cleanup error or startup give-up |

Ctrl+C during an active transfer may return 10. An external command's nonzero exit status is treated as a capture failure rather than propagated directly.

## Displaying command output with EXEC

`EXEC` is the general-purpose integration mechanism. Any suitable AmigaDOS utility or script that prints a short line to standard output can supply display content. No special widget or plugin API is required.

```amigados
LCD2USB EXEC 16x2 2 1 "Echo EXEC OK"
LCD2USB EXEC 16x2 2 1 "C:tempsoc"
LCD2USB EXEC 16x2 2 6 "Echo 42"
LCD2USB EXEC 20x4 4 1 "Date"
```

`tempsoc` is an example of an external SoC temperature utility; it is not included. `Echo` and `Date` are standard AmigaDOS commands. The date output may be truncated depending on the available columns.

The command is passed as one argument to `SystemTagList()`. No backticks are needed. Execution is synchronous with `NIL:` input and standard output captured in a temporary private directory on `RAM:`.

- Only the first output line is displayed; CR or LF ends the line.
- Control characters are replaced with spaces; no ANSI or character-set conversion is performed.
- Output is truncated to the available width and padded with spaces to erase leftover characters.
- Text before the starting column is preserved.
- Nonzero child return, empty/blank first line or capture failure leaves existing text unchanged.
- One-shot `EXEC` completes the external command before acquiring its USB binding, so the command may execute even if no display is attached.

Use trusted, short, finite, noninteractive commands that return 0 on success and write modest amounts to standard output. There is no execution timeout or output-file size limit. Programs that write directly to a console, redirect their own output or launch background writers are not suitable. Forced termination may leave `RAM:LCD2USB-exec-*` temporary directories.

## Automatic updates with CONFIG

`CONFIG` runs one LCD2USB process for an entire configuration file. It holds a single application binding and uses an independent refresh deadline for each `EXEC` field. External commands run sequentially; separate LCD2USB instances are not spawned for each directive.

Create or edit `S:LCD2USB.conf` in a plain-text editor:

```text
# LCD2USB 16x2 example using only standard AmigaDOS commands
SIZE 16x2
GIVEUP 60
TEXT 1 1 "AmigaOS"
EXEC 2 1 1000 "Date"
```

Check the configuration before running it:

```amigados
Stack 16384
LCD2USB CHECK S:LCD2USB.conf
LCD2USB CONFIG S:LCD2USB.conf
```

`CHECK` does not need a connected display. It checks syntax and field boundaries, not whether the referenced commands actually exist or will complete successfully.

On startup, CONFIG clears the display, applies any configured contrast and brightness settings once, writes static text and runs each EXEC field immediately. The scheduler then waits for the next deadline using `timer.device`. A field is sent to the display only when its normalized output changes; only the changed span is written. Missed refresh intervals are skipped, not queued.

### Example: PiStorm temperature

```text
SIZE 16x2
GIVEUP 60
TEXT 1 1 "Amiga 600"
TEXT 2 1 "SoC:"
EXEC 2 6 2000 "C:tempsoc"
```

If the external command prints `48.2 C`, the intended layout is:

```text
+----------------+
|Amiga 600       |
|SoC: 48.2 C     |
+----------------+
```

### Example: 20x4 display

```text
SIZE 20x4
GIVEUP 60
TEXT 1 1 "AMIGA SYSTEM MONITOR"
TEXT 2 1 "SoC:"
EXEC 2 6 2000 "C:tempsoc"
TEXT 3 1 "Clock:"
EXEC 3 8 1000 "C:myclock"
TEXT 4 1 "RAM:"
EXEC 4 6 5000 "C:mymem"
```

`C:myclock` and `C:mymem` are illustrative names for user-provided commands that print one short line. They are not shipped with this project. Replace them with your own commands before running the example.

For a dependency-free scheduler test, use the supplied `TEST.conf`, which uses `Date` and `Echo` with independent refresh intervals.

## Configuration reference

| Directive | Meaning | Range / default |
| --- | --- | --- |
| `SIZE geometry` | Physical display dimensions | Required, once; before TEXT/EXEC |
| `GIVEUP seconds` | Initial connection retry deadline | Optional, once; 0–86400; default 60 |
| `BRIGHTNESS value` | Set backlight once when CONFIG starts | Optional, once; 0–255 |
| `CONTRAST value` | Set contrast once when CONFIG starts | Optional, once; 0–255 |
| `TEXT row col "literal"` | Static text field | One-based coordinates |
| `EXEC row col interval_ms "command"` | Periodically execute a command and render its first line | 100–86400000 ms (100 ms to 24 hours) |

Syntax rules:

- At least one TEXT or EXEC field is required; maximum 32 fields in total.
- Directives are case-sensitive; use uppercase names and lowercase `x` in geometries.
- Blank lines and whole-line comments starting with `#` or `;` are accepted. Inline comments are not supported.
- Save as plain text with LF or CRLF line endings, without a UTF-8 BOM.
- The final argument of TEXT or EXEC must be enclosed in double quotes. Inner quotes and AmigaDOS star escapes are passed literally to the external command. Values are limited to 511 bytes; static TEXT must also fit within its field and contain no control characters.
- Each field owns the space between its starting column and the next field on the same row, or the end of the row. Field declarations need not be sorted by coordinates. Duplicate starting positions and overflowing static text are rejected.
- EXEC output is padded/truncated to its own field, so it cannot overwrite the next field. If an EXEC fails, its last successful content is retained (initially blank).
- Omit BRIGHTNESS and CONTRAST to preserve the existing hardware settings.

A short command is recommended even when using a long refresh interval. One slow or blocked command delays every other field; the scheduler cannot interrupt a running synchronous command on its own.

## Background operation and startup

First test the configuration in a foreground Shell. Stop it with Ctrl+C while it is waiting, then verify that `LCD2USB ECHO` succeeds again.

To run in the background:

```amigados
Stack 16384
Run >NIL: C:LCD2USB CONFIG S:LCD2USB.conf
```

To start automatically at boot, add those two lines to `S:User-Startup` after any Poseidon startup commands. `Run` allows Workbench startup to continue while LCD2USB waits for its display. Ensure any external utilities used in the configuration are installed and available at that point in the boot process; absolute AmigaDOS paths are preferable.

For debugging, run in the foreground or temporarily log background output to a file instead of discarding it:

```amigados
Run >RAM:LCD2USB.log C:LCD2USB CONFIG S:LCD2USB.conf
```

To stop a background instance, use `Status` to identify its CLI process number and send it a Ctrl+C break signal. For example, **only if** LCD2USB is process 5:

```amigados
Status
Break 5 C
```

Replace `5` with the actual LCD2USB process number. Wait for termination before starting another instance or running a one-shot command on the same display. The last displayed text remains after a normal stop. If an external command is still running, shutdown may have to wait for it to return.

## Startup retry and GIVEUP

POC4 AUTOCONNECT addresses delayed USB enumeration during cold boot, particularly with USB hubs. CONFIG makes an immediate connection attempt, then retries clean failures approximately every two seconds using a native timer wait.

| Setting | Behavior |
| --- | --- |
| `GIVEUP 10` | Stop retrying after about 10 seconds |
| `GIVEUP 60` | Stop retrying after about one minute |
| `GIVEUP 0` | Wait indefinitely, until a successful connection, cancellation or fatal error |
| omitted | Same as `GIVEUP 60` |

Retryable conditions include missing `poseidon.library`, no matching LCD2USB device and a refused application binding. Each clean failed attempt releases temporary resources. Ambiguous device selection, resource allocation failure or unconfirmed cleanup are fatal. The driver never forces another application or class to release a binding.

The timeout controls retry scheduling, not the maximum duration of a native USB/library call already in progress. It does not apply to external EXEC commands. Once the binding succeeds, CONFIG runs normally without a GIVEUP time limit.

**Startup auto-connect is not active hot-plug recovery.** POC4 does not automatically reconnect after a running CONFIG instance loses its binding. Keep the display attached until the application has stopped normally.

## Testing and troubleshooting

### Basic USB and display regression

```amigados
Stack 16384
LCD2USB INFO
LCD2USB ECHO
LCD2USB ECHO
LCD2USB DEMO 16x2
LCD2USB WRITE 16x2 1 1 "USB test"
LCD2USB EXEC 16x2 2 1 "Echo 12345678901234567890"
LCD2USB EXEC 16x2 2 1 "Echo 42"
LCD2USB ECHO
```

Verify both ECHO runs, the visual output, truncation to 16 characters and removal of residual characters after the short output. Adjust the geometry for your hardware.

### CONFIG and startup retry regression

| Test | Expected result |
| --- | --- |
| `LCD2USB CHECK TEST.conf` | Valid configuration; no USB traffic or command execution |
| `LCD2USB CONFIG TEST.conf` | Both fields appear; commands run on independent schedules |
| Ctrl+C during idle CONFIG | Normal stop and confirmed cleanup; subsequent ECHO passes |
| Display absent **before** launch, `GIVEUP 10` | `[CONNECT] GIVEUP expired`; return 10 |
| Display absent before launch, `GIVEUP 60`, attach during wait | Binding acquired; normal updates begin |
| Display absent before launch, `GIVEUP 0`, Ctrl+C while waiting | Startup cancelled; return 0 |
| Display present before launch | Immediate connection and normal CONFIG operation |
| Startup from User-Startup | Display initializes when Poseidon and the device are available |

Perform each test separately and stop CONFIG before unplugging the display. Reconnection between separate invocations has already been demonstrated; unplugging during active USB access is not a supported test in this revision.

### Common problems

| Symptom | What to check |
| --- | --- |
| `[BUILD] Missing compiler` | Put the cross-compiler on PATH or set `AMIGA_CC` |
| `[BUILD] Missing header` | Set `NDK_INC` / `POSEIDON_INC` to the correct include roots |
| `poseidon.library unavailable` | Check Poseidon installation/startup; CONFIG can wait for it |
| `0403:C630 not found` | Check cable, hub power, Trident enumeration and VID/PID |
| `multiple devices or EP0 allocation failed` | Connect only one matching LCD2USB device; check host resources |
| `binding failed/released` | Stop any other owner of this display normally; inspect Trident |
| `[CLEANUP] UNCONFIRMED` | Treat as a failure; inspect Trident before retrying, do not force release during operation |
| ECHO passes, LCD blank | Check contrast, physical connections, controller mask and LCD geometry |
| Incorrect row placement | Verify geometry and HD44780 wiring; 40x4 requires two controllers |
| Text not captured | Try `EXEC ... "Echo TEST"`; verify external command stdout and exit code |
| CONFIG does not start at boot | Run CHECK, inspect a startup log, increase GIVEUP if necessary and verify Poseidon startup order |
| CONFIG stops updating | Check whether an external command is blocked or returning an error |
| Ctrl+C has no immediate effect | An external command or synchronous native call may still be running |

The controller mask reported by INFO is a bitmap: `0x0001` = first controller, `0x0002` = second controller, `0x0003` = both, `0x0000` = none detected. Normal single-controller geometries require the first controller.

## Hardware validation

The following results distinguish confirmed hardware behavior from host tests and pending work.

| Milestone / feature | Status |
| --- | --- |
| POC1 BUILDFIX1: native 68k build, detection, firmware, 100 ECHO transfers, normal binding release/reacquisition, LCD initialization, both rows, CLEAR, brightness and contrast | Hardware-validated |
| POC2 EXEC | Hardware-validated by overall confirmation |
| Physical disconnect/reconnect between separate invocations | Hardware-validated |
| POC3 CONFIG: persistent display manager, scheduler, differential updates | Hardware-validated by overall confirmation |
| POC3 CONFIG running alongside LPD8KEY through a shared USB hub | Hardware-validated coexistence; no observed interference |
| POC4: GIVEUP parser, retry-deadline arithmetic and host regression tests | Host-tested |
| POC4: native build, cold boot and initial auto-connect | Target validation pending |
| Physical button operation, all other display geometries and stock 68000 operation | Not independently hardware-validated |
| Active hot unplug/manual unbind, automatic reconnection after active loss | Not supported/validated |

Host regression test suites cover request encoding, little-endian response decoding, geometry, bounds, batching, error propagation, EXEC text formatting, configuration parsing, field boundaries, scheduler arithmetic, cache differences and retry delay calculations. Host tests cannot validate AmigaOS timer I/O, native shell execution or the Poseidon binding lifecycle.

## Implementation notes

- One native AmigaDOS process, one persistent USB binding during CONFIG, one active timer request.
- Direct Poseidon vendor control transfers through endpoint zero; no custom USB class and no libusb layer.
- LCD2USB request packing handles up to four LCD command/data bytes per transfer, with explicit little-endian decoding of two-byte device responses on the big-endian 68k.
- `timer.device` and `ReadEClock()` drive independent refresh deadlines without busy polling while idle.
- `SystemTagList()` executes commands synchronously; temporary output is captured on `RAM:`.
- Cached field contents avoid unnecessary display writes. Unchanged output produces no LCD transfers for that field.
- Normal exit releases owned resources. The release hook signals the running CONFIG task, but concurrent USB removal and cleanup still require lifetime hardening. Do not actively unplug or manually unbind during operation.

Source layout:

```text
BUILD.sh           Host tests and Amiga cross-build
LCD2USB.conf       Example temperature configuration
TEST.conf          Example using standard AmigaDOS commands
src/main.c         CLI and native Poseidon backend
src/lcdcore.c      LCD2USB wire protocol and display addressing
src/exec_capture.c Native AmigaDOS command execution/capture
src/exec_text.c    Output normalization, clipping and padding
src/config.c       Configuration parser and scheduling/cache helpers
src/config_run.c   Native startup retry and CONFIG scheduler
tests/             Portable host regression tests
```

## Credits and references

LCD2USB was created by Till Harbaum. This project is an independent implementation of its published host protocol for AmigaOS, not a full port of LCD4Linux or LCDproc. It neither modifies the LCD2USB firmware nor incorporates a custom Poseidon class.

- [Original LCD2USB project](https://github.com/harbaum/LCD2USB)
- [Original LCD2USB host example](https://github.com/harbaum/LCD2USB/blob/master/testapp/lcd2usb.c)
- [Original LCD2USB firmware](https://github.com/harbaum/LCD2USB/blob/master/firmware/main.c)
- [Poseidon API declarations](https://morphos-team.net/sdk/includes/clib/poseidon_protos.html)
- [AmigaOS SystemTagList autodoc](https://d0.se/autodocs/dos.library/SystemTagList)
- [Amiga GCC cross-toolchain](https://github.com/bebbo/amiga-gcc)

## License

No license has been specified for this independent Amiga implementation in the supplied source package. Consult the repository maintainer before redistribution or reuse; the original LCD2USB firmware and external SDKs retain their respective licenses.
