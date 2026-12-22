# Connecting to the Commodore 64 Ultimate

C64Wizard talks to the Ultimate over your network, through the Ultimate's web remote
(its REST API). Set the connection up once, and then **Build & Run on Ultimate** sends your
program to the real C64. This page shows how; [Running on a real C64](ultimate.md) covers
everything you can do once it is connected.

## What you need

- A **Commodore 64 Ultimate**, an **Ultimate 64** or a **1541 Ultimate-II+** (the cartridge, in
  a C64) with **firmware 3.11 or newer**. The REST API arrived in 3.11, the network password
  in 3.12. Newer firmware (3.15 and later) adds more to it, so update if you can.
- A network connection for it: an **Ethernet** cable, or **Wi-Fi** where the device has a
  Wi-Fi module (2.4 GHz only).
- Your Mac on **the same network** (the same router, not a guest network).

## Step 1: connect the Ultimate to your network

1. Plug in the Ethernet cable, or set up the Wi-Fi (see the Ultimate's own documentation).
2. Open the Ultimate's menu:
   - on a Commodore 64 Ultimate or an Ultimate 64, press the **multi button** (the power
     button) briefly;
   - on a 1541 Ultimate-II+, press the **middle button** on the back of the cartridge.
3. The first screen of the menu lists the storage devices, then the network interfaces.
   Once the network interface is connected, its line shows the **IP address**, for example
   `192.168.1.64`. Write it down. (If you can't see it there, your router's list of
   connected devices shows it too.)

## Step 2: turn on remote control

1. In the Ultimate's menu, press **F2** to open its configuration.
2. Open the network settings. Make sure the web remote control service (the HTTP API) is
   **on**: firmware that has a setting for it keeps it there.
3. Optional, but a good idea on a shared network: set a **Network Password**. The Ultimate
   then refuses any request without it.
4. Save the configuration and leave the menu.

## Step 3: tell C64Wizard where it is

1. Open **C64Wizard › Preferences** (Cmd+,) and choose the **Ultimate** tab. The optional
   Ultimate page of the Setup Wizard has the same fields. **How to Connect…** there opens this
   page.
2. In **Address**, type the IP address, for example `192.168.1.64`. C64Wizard uses `http://`
   and port 80 unless you write them, for example `http://192.168.1.64:8080`. **Find** tries
   `ultimate.local` and the other usual names; it never scans your network.
3. If you set a network password, type it in **Network password**. C64Wizard keeps it in the
   macOS Keychain, never in its settings file (the line under the field says where it is).
4. Click **Test Connection**. When it works, the line next to the button shows the device and
   its firmware, for example `C64 Ultimate "Kitchen" (firmware 3.14)`, and the status bar
   shows the Ultimate in use.
5. Click **OK**.

## Step 4: run a program

Open a C64 project and choose **Build › Build & Run on Ultimate** (Shift+Cmd+R, or the
toolbar button). C64Wizard builds it, sends it, and the program starts on the C64. The Output
panel shows the size, the load address and how long it took. **Build › Reset Ultimate**
resets the C64.

- A PRG is sent and started; a disk image is mounted on drive A or B and its first program
  run (or only mounted, as Preferences › Ultimate says); a CRT cartridge is started.
- The first time C64Wizard writes into the C64's memory in a session, it asks you first.

## Troubleshooting

- **No answer, or "couldn't reach"**: check the IP address in the Ultimate's menu; it can
  change when the router restarts (give the Ultimate a fixed address in your router to stop
  that). Check that the Ultimate is on and its network line shows an address.
- **The remote control service is off**: turn it on in the network settings (step 2).
- **403, or "password refused"**: the network password in Preferences is missing or wrong.
  Type it again, exactly as on the Ultimate.
- **404 or 501**: the firmware is older than 3.11, or doesn't offer that request. Update it.
- **Mac firewall, VPN or another network**: a VPN, a guest Wi-Fi or a separate network
  (subnet or VLAN) can keep the Mac from reaching the Ultimate. Turn the VPN off, or put both
  on the same network. The macOS firewall doesn't block connections C64Wizard makes itself.
- **`ultimate.local` doesn't work**: not every network resolves the name. Use the IP address.
- **Slow or timing out**: Wi-Fi can be slow; raise **Timeout** in Preferences › Ultimate, or
  use Ethernet.
- **Tapes don't run**: the REST API has no Datasette. Build to a PRG or disk target instead.
- **Typed text doesn't arrive**: **Type** in the Ultimate dock fills the C64's keyboard
  buffer, so it only works while the program on the C64 reads the keyboard (at the READY
  prompt, for example).
- **The action is off**: Build & Run on Ultimate is for C64 projects only; its tooltip says
  why when it is off.

## What next

Once it is connected, [Running on a real C64](ultimate.md) explains:

- **Live editing**: sprites, characters and bitmaps show on the C64 as you draw them.
- **Memory and watches**: read and change the C64's memory, and watch your variables while
  the program runs.
- **The Ultimate dock**: run files, reset, pause, and type on the C64.
- [Hardware tests](hardware-tests.md): check memory and the screen on the real machine.
