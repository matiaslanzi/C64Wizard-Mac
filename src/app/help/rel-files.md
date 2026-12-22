# REL files (relative files)

A **REL** file is the C64's database file: **records** of a fixed length (1 to 254 bytes)
that a program can read and write in any order. The drive keeps **side sectors**, an index of
the file's data blocks, so it can jump straight to any record. C64Wizard writes REL files on
D64, D71 and D81 disks, laid out as the drive's own DOS does.

## Making one

In the [media manager](media-manager.md), click **New REL File…** and give the name, the
**record length** and how many records to start with. The dialog shows how many blocks that
takes. The new records are empty: a $FF followed by zeros, as the drive makes them.

## The record editor

Select a REL file and click **Records…**:

- The list shows every record: its number (the drive counts from 1), the first bytes in hex
  and in PETSCII.
- The selected record opens below in the byte editor's view. Typing overwrites, so a record
  keeps its length. Type hex in the hex column, or characters in the text column.
- **Append Records…** adds empty records at the end.
- **Import…** replaces the records with a binary file of fixed-size records (the last one is
  padded with zeros). **Export…** writes the records one after another to a file,
  and can include that file in the project.
- **OK** writes the file back (one undo step); **Cancel** changes nothing.

**Edit Bytes…** opens all the records as one block in the [byte editor](byte-editor.md);
**Delete** frees the data blocks and the side sectors. **Validate…** checks that the side
sectors list every data block of the file and rebuilds the BAM with them.

## How a REL file is stored

- The **directory entry** holds the file type (REL), the first data block, the first side
  sector and the record length.
- The **data blocks** hold the records one after another; a record may cross into the next
  block.
- A **side sector** lists up to 120 data blocks, and the track and sector of all six side
  sectors of its group. A 1541 or 1571 file has at most 6 side sectors (720 data blocks).
- On a **1581** the directory entry points to a **super side sector** that lists up to 126
  groups of six side sectors.

## Using REL files from BASIC

```
open 15,8,15
open 2,8,2,"scores,l,"+chr$(32)          : rem new file, records of 32 bytes
print#15,"p"+chr$(96+2)+chr$(5)+chr$(0)+chr$(1)   : rem record 5, first byte
print#2,"hello"                          : rem write it
print#15,"p"+chr$(96+2)+chr$(5)+chr$(0)+chr$(1)
input#2,a$                               : rem read it back
close 2:close 15
```

The P command takes the channel (plus 96), the record number (low, high byte) and the
position in the record. Positioning past the end gives *50 RECORD NOT PRESENT*; writing there
makes the drive add the records up to it.

The **RelDemo** sample (**Help > Open Sample Project > RelDemo**) writes and reads a REL file
from BASIC, and reads one made in the media manager.
