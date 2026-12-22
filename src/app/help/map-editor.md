# Map editor

Map projects (`.mapproject`) are for levels and other large playfields. A map is built from
**tiles**, and each tile is a small block of characters (2x2, 4x4 or any size). Storing a level
as tiles takes far less memory than storing every character. Make one with
**File > New File… > Map**, or open **Help > Open Sample Project > ScreenDemo**, which scrolls
a level map.

## The layout

- **Left:** the tiles. **Add**, **Duplicate** and **Delete** a tile; set its size with
  **Tile size** and **Apply tile size**.
- **Middle:** the map, or the selected tile when you edit it.
- **Right:** the map list (**Add**, **Delete**), **Map size** with **Apply map size**, the mode
  and the colors.

## Two ways of editing

- **Edit map** paints the selected tile into the map. A right click on the map picks up the
  tile under the mouse.
- **Edit tile** paints characters into the selected tile itself, with the characters and colors
  on the left. Every place the tile is used in the map changes with it.

The drawing tools (draw, rectangles, fill, select, text, shift, clear, copy and paste) work as in
the [character screen editor](screen-editor.md). Cmd+Z and Shift+Cmd+Z undo and redo.

**Tile name** (under the tile buttons) names the selected tile; the status line shows it, and
the Kick Assembler export adds a label with its number (`world_tile_red_brick = 2`).

The map's **Mode** offers the same machines as the screen editor: C64 (hires, multicolor, ECM),
VIC-20 (8x8 and 8x16 characters), Plus/4 and C16 (TED), and the C128's VDC; see
[Colors and modes](screen-editor.md) for ECM.

## Characters

As with screens, a map uses the C64's upper case set until you choose another one:
**Import… > Charset from a charset project or raw file…**, or **Load ROM Charset…**.

## Export

**Export…** writes:

- **Kick Assembler source (map and tiles)**,
- **Raw map**: a byte per tile,
- **Raw tiles**: the characters of every tile,
- **Raw charset** (2048 bytes),
- **PNG image of the map**.

The save window has **Include the file in the project**, on to start with, for everything but
the PNG image; see [Projects and files](projects.md).

The project element's target file is written again on every save.
