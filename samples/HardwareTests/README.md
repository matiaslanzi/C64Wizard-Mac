# HardwareTests

A program and the automated tests that check it on a real C64 (an Ultimate 64, C64 Ultimate or
1541 Ultimate-II+) or in VICE. The tests are in `HardwareTests.hwtest.json`.

1. **Help > Open Sample Project > HardwareTests**.
2. **View > Hardware Tests**. The dock lists `HardwareTests.hwtest.json`.
3. Choose **in VICE** (or **on the Ultimate**, once it is set up in Preferences > Ultimate) and
   click **Run Tests**. The project is built first, then each test runs in turn:
   - *starts and says it is ready*: runs `build/main.prg`, waits until the top line reads
     HARDWARE TESTS READY and checks `marker` ($42) and the counters;
   - *counts a typed key*: types A into the keyboard buffer and waits for KEY A;
   - *answers a command written into its memory*: writes 1 to `command` and waits for
     `result` to become $2A (6 x 7).
4. The results show in the dock and the Output panel; `build/HardwareTests-junit.xml` holds
   them as JUnit XML for a CI server.

From a terminal (after a build):

```bash
c64w-build --hwtest HardwareTests.hwtest.json --target vice
```

The labels (`marker`, `keys`, `command`, `result`) come from Kick Assembler's `build/main.vs`.
See Help > Hardware Tests for every step a test file can use.
