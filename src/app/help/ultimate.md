# Running on a real C64: the Ultimate

C64Wizard can send your programs to a real C64 through the web remote (REST API) of an
**Ultimate 64**, a **Commodore 64 Ultimate** or a **1541 Ultimate-II+** with firmware 3.11 or
newer. Besides Build & Run, it can read and change the C64's memory, watch your variables,
show sprites, characters and bitmaps as you draw them, and run [hardware tests](hardware-tests.md).

## Setting it up

[Connecting to the Commodore 64 Ultimate](ultimate-connect.md) walks through it step by step:
putting the Ultimate on your network, turning on its remote control, and entering its address
and password in **Preferences › Ultimate**, then **Test Connection**.

The other settings:

| Setting | |
|---|---|
| Disk builds | Mount the disk and run its first program, or only mount it; on drive A or B |
| Timeout | How long to wait for the Ultimate before giving up (default 5 s) |
| Rate limit | Memory writes are spaced to at most this many a second (default 20) |
| Watch refresh | How often Watches and Memory read the C64 when their auto refresh is on |
| Watch log | An optional CSV file that every watch reading is added to |

## Build & Run on Ultimate

**Build › Build & Run on Ultimate** (Shift+Cmd+R, or the toolbar button) builds the project and
then:

- a **PRG** is sent and started (`run_prg`);
- a **disk** (D64, G64, D71, G71, D81) is mounted on drive A or B, then its first program is
  run, or only mounted, as Preferences says;
- a **cartridge** (CRT) is started.

The Output panel shows the size, the load address, how long it took and the result.
**Build › Reset Ultimate** resets the C64.

- **Tapes** (TAP, T64) can't be played: the REST API has no Datasette. Use a PRG or disk target.
- Only **C64** projects run on it. For other machines, the C64 DTV and the SuperCPU the action
  is off, and its tooltip says why.
- In the **Media Manager**, **Run on Ultimate** runs the selected PRG, or the whole disk.

## The Ultimate dock

**View › Ultimate** opens a dock with **Test Connection**, **Run File…** (PRG, disk, CRT or
SID), **Reset**, **Reboot**, **Pause**, **Resume**, and a field to **Type** text on the C64:
it goes into the KERNAL keyboard buffer, 10 keys at a time, followed by Return.

## Memory and watches

- In the **Memory** dock, choose **Ultimate** as the target. **Refresh** reads 512 bytes from
  the address; **Auto** reads them again and again. Type in the hex view to change memory.
- In **Watches**, turn on **Poll Ultimate** to read your watches from the running C64. The
  reads are batched into as few requests as possible. With a watch log set, each reading
  becomes a line of the CSV file.

## Live editing

The sprite, charset and bitmap editors have a **Live on Ultimate** bar at the top:

- Turn on **Live on Ultimate** and set the address the data goes to (a bitmap also has the
  address of its screen). Each change, undo and redo included, sends only the bytes that changed,
  a moment after you stop drawing.
- **Upload All** sends everything now.
- **Show on Screen** sets up the VIC-II to show it: sprites 0–7 in a row, the 256 characters
  at the top of the screen, or the bitmap in bitmap mode.

## Safety

- The first write into the C64's memory in a session asks you first.
- C64Wizard never changes the Ultimate's settings and never writes to its flash or storage.
  Runs use `run_prg`, `run_crt` and `sidplay` with the file in the request; disks are mounted
  without being saved on the Ultimate.
- The password is only used if you type it in Preferences.
- The status bar shows the Ultimate in use; errors say whether it couldn't be reached, refused
  the password (403), didn't know the request (404: older firmware) or didn't answer in time.

## Troubleshooting

- **Can't reach it**: check the IP address, that the computer and the Ultimate are on the same
  network, and that the Ultimate's remote control service is on. More in
  [Connecting to the Commodore 64 Ultimate](ultimate-connect.md).
- **403**: the network password is wrong or missing.
- **404 or 501**: the firmware is older than 3.11, or this device doesn't offer that request.
