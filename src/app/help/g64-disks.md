# G64 disks (GCR)

A **G64** image holds a 1541 disk the way the drive's read head sees it: the raw **GCR**
bit stream of every track (and half track), not just the 256-byte sectors a D64 keeps. That
is why copy-protected disks and disks with read errors are kept as G64s. VICE runs them with
true drive emulation, as a real 1541 would.

C64Wizard opens G64 images in the [media manager](media-manager.md) like any disk. Make an
empty one with **File > New File… > Disk image, 1541 GCR (.g64)**.

## What you see

C64Wizard reads every sector from the GCR: it finds the **sync** marks, the **header** of each
sector (track, sector, disk ID and a checksum) and its **data block** (256 bytes and a
checksum). The files are then listed and handled like on a D64.

- The **sector map** shows a red cell with a cross for every sector that could not be read.
  Hover it to see why: *sector header not found*, *header checksum error*, *data block not
  found*, *data checksum error*, *disk ID mismatch* or *invalid GCR code*.
- The **GCR Tracks** list shows every track the image holds: its **speed zone**, its length
  in bytes and how many sector headers were found. A standard 1541 track:

  | Tracks | Zone | Sectors | Bytes |
  |---|---|---|---|
  | 1-17 | 3 | 21 | 7692 |
  | 18-24 | 2 | 19 | 7142 |
  | 25-30 | 1 | 18 | 6666 |
  | 31-40 | 0 | 17 | 6250 |

  A track that differs (another speed zone or length, extra or foreign sector headers, data
  on a **half track** such as 5.5) is red, with the reason. These are the usual signs of copy
  protection.
- The **Format** line says *standard GCR, every sector reads*, or lists the problems.

## Editing and saving

Changes work as on a D64 and can be undone. Saving writes a **clean standard G64**, the way
VICE's c1541 writes one: standard gaps, speed zones and track lengths, every sector with
fresh checksums. Until you save, the map and the track list show the disk as it will be
written.

If the disk had anything a standard G64 does not keep (unreadable sectors, odd tracks, half
tracks), saving tells you what and asks first. Keep the original if you need the protection.

## Converting

- **Save as D64…** on a G64 writes its sectors to a D64. Sectors that could not be read keep
  their drive error codes (a 35-track D64 with an error table), and you are warned about what a
  D64 can't hold.
- **Save as G64…** on a D64 writes a standard G64.

**Run Disk** and **Run File** start VICE with the G64 itself.
