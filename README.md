<p align="center">
  <img src="cover.jpg" alt="nostro figlio">
</p>

# LCD2USB - AI CODED

Native LCD2USB support for AmigaOS 3.x and the Poseidon USB stack (68k).

LCD2USB-Amiga controls HD44780-compatible character displays equipped with an LCD2USB USB interface. Use it as a command-line utility, or as a lightweight background display manager that periodically executes ordinary AmigaDOS commands and displays their output.

## Requirements

### Amiga

- AmigaOS 3.1 or compatible 68k environment.
- Poseidon USB stack and a functioning host controller driver. The application requests `poseidon.library` version 4 or newer; Poseidon 6.2 is the tested baseline.
- One LCD2USB-compatible USB interface with vendor ID `0403` and product ID `C630`, connected to a compatible character LCD.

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

## Displaying command output with EXEC

`EXEC` is the general-purpose integration mechanism. Any suitable AmigaDOS utility or script that prints a short line to standard output can supply display content. 

```amigados
LCD2USB EXEC 16x2 1 1 "Version"
LCD2USB EXEC 16x2 2 1 "Avail FAST"
LCD2USB EXEC 20x4 1 1 "Date"
```

## Automatic updates with CONFIG

`CONFIG` runs one LCD2USB process for an entire configuration file. It holds a single application binding and uses an independent refresh deadline for each `EXEC` field. 

Create or edit `S:LCD2USB.conf` in a plain-text editor:

```text
SIZE 16x2
GIVEUP 60
TEXT 1 1 "AmigaOS"
EXEC 2 1 1000 "Date"
```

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

## Configuration reference

| Directive | Meaning | Range / default |
| --- | --- | --- |
| `SIZE geometry` | Physical display dimensions | Required, once; before TEXT/EXEC |
| `GIVEUP seconds` | Initial connection retry deadline | Optional, once; 0–86400; default 60 |
| `BRIGHTNESS value` | Set backlight once when CONFIG starts | Optional, once; 0–255 |
| `CONTRAST value` | Set contrast once when CONFIG starts | Optional, once; 0–255 |
| `TEXT row col "literal"` | Static text field | One-based coordinates |
| `EXEC row col interval_ms "command"` | Periodically execute a command and render its first line | 100–86400000 ms (100 ms to 24 hours) |

## Background operation and startup

First test the configuration in a foreground Shell. Stop it with Ctrl+C while it is waiting, then verify that `LCD2USB ECHO` succeeds again.

To run in the background:

```amigados
Stack 16384
Run >NIL: C:LCD2USB CONFIG S:LCD2USB.conf
```

To start automatically at boot, add those two lines to `S:User-Startup` after any Poseidon startup commands. `Run` allows Workbench startup to continue while LCD2USB waits for its display.

To stop a background instance, use `Status` to identify its CLI process number and send it a Ctrl+C break signal. For example, **only if** LCD2USB is process 5:

```amigados
Status
Break 5 C
```

Replace `5` with the actual LCD2USB process number.

## Startup retry and GIVEUP

POC4 AUTOCONNECT addresses delayed USB enumeration during cold boot, particularly with USB hubs. CONFIG makes an immediate connection attempt, then retries clean failures approximately every two seconds using a native timer wait.

| Setting | Behavior |
| --- | --- |
| `GIVEUP 10` | Stop retrying after 10 seconds |
| `GIVEUP 60` | Stop retrying after one minute |
| `GIVEUP 0` | Wait indefinitely, until a successful connection, cancellation or fatal error |
| omitted | Same as `GIVEUP 60` |

Retryable conditions include missing `poseidon.library`, no matching LCD2USB device and a refused application binding. Each clean failed attempt releases temporary resources. Ambiguous device selection, resource allocation failure or unconfirmed cleanup are fatal. The driver never forces another application or class to release a binding.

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

## Credits and references

LCD2USB was created by Till Harbaum. This project is an independent implementation of its published host protocol for AmigaOS, not a full port of LCD4Linux or LCDproc. 

- [Original LCD2USB project](https://github.com/harbaum/LCD2USB)
- [Poseidon API declarations](https://morphos-team.net/sdk/includes/clib/poseidon_protos.html)

## License

No license has been specified for this independent Amiga implementation in the supplied source package. Consult the repository maintainer before redistribution or reuse; the original LCD2USB firmware and external SDKs retain their respective licenses.
