# Hardware tests

A hardware test runs your program on a C64, the Ultimate or VICE, and checks its memory and
screen. Tests live in `*.hwtest.json` files in the project. Open **Help › Open Sample Project ›
HardwareTests** for an example.

## Running them

**View › Hardware Tests** opens the dock. It lists the project folder's test files; **Open…**
picks another. Choose **on the Ultimate** or **in VICE**, tick **Build first** to build the
project before the tests, and click **Run Tests**. **Stop** stops after the current step.

Each test shows passed or failed, its time and, when it fails, why ("found 01", "not there
after 3000 ms: the screen shows …"). A JUnit XML report is written to
`build/<name>-junit.xml` next to the test file, for CI.

In VICE, the tests start their own emulator with the binary monitor (in warp mode) and close
it afterwards.

## The test file

```json
{
  "name": "HardwareTests sample",
  "symbols": "build/main.vs",
  "tests": [
    { "name": "starts and says it is ready",
      "steps": [
        { "run": "build/main.prg" },
        { "waitScreen": "HARDWARE TESTS READY", "row": 0, "timeout": 8000 },
        { "expectMemory": "marker", "bytes": "42" }
      ] }
  ]
}
```

`symbols` (optional) is Kick Assembler's `.vs` file: with it, addresses can be labels, with
`+` and `-` offsets. Paths are relative to the test file. `screen` (optional) says where the
text screen is (`$0400` by default).

| Step | What it does |
|---|---|
| `{ "run": "build/main.prg" }` | Runs a PRG, a disk image (mounted, then its first program) or a CRT |
| `{ "mount": "data.d64" }` | Only mounts a disk |
| `{ "reset": true }` | Resets the C64 |
| `{ "wait": 500 }` | Waits that many milliseconds |
| `{ "type": "LIST\n" }` | Types into the keyboard buffer (`\n` is Return) |
| `{ "write": "$d020", "bytes": "00" }` | Writes bytes |
| `{ "expectMemory": "$d020", "bytes": "0e ??" }` | The bytes must be there now (`??` is any byte) |
| `{ "waitMemory": "result", "bytes": "2a", "timeout": 3000 }` | Waits until they are |
| `{ "expectScreen": "HELLO", "row": 0 }` | The text is on the screen now (on that row, or anywhere) |
| `{ "waitScreen": "HELLO", "timeout": 5000 }` | Waits until it is |

Addresses are `$c000`, `0xc000`, decimal or a label. Screen text is compared without regard to
case. A test stops at its first failing step; the next test goes on from where the C64 is.

## From the command line

`c64w-build` (in `build/bin`) runs a test file without the app:

```bash
c64w-build --hwtest HardwareTests.hwtest.json --target vice
```

```bash
c64w-build --hwtest HardwareTests.hwtest.json --target ultimate --host 192.168.1.64 --junit out.xml
```

Without `--host`, it uses the Ultimate set in Preferences. The password comes from the
`C64W_ULTIMATE_PASSWORD` environment variable, else from the Keychain. `--vice` names the
emulator (default: the one in Preferences), `--no-warp` runs VICE at normal speed. It exits
with 0 when every test passed, 1 when one failed and 2 when the file or the options are wrong.
