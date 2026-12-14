# Appearance, color schemes and fonts

You can choose how C64Wizard looks in **Preferences › Appearance**. For quick switching, use **View › Color Scheme**. Changes show at once in every open editor. **OK** keeps them and **Cancel** puts back what you had.

## Appearance

The appearance decides whether the windows, panels and dialogs are light or dark.

- **Follow macOS** (the default): changes with System Settings › Appearance.
- **Light** or **Dark**: always that, whatever macOS uses.
- **As the color scheme is made for**: light for light schemes, dark for dark ones.

## Color schemes

The color scheme sets the colors of the source editor: the text, the gutter, the minimap, the markers for breakpoints, the debugger's line, errors and search hits, and the syntax colors for Kick Assembler and BASIC.

| Scheme | |
|---|---|
| Automatic | Light or Dark, as the appearance (the default) |
| Light | Dark text on white |
| Dark | Light text on near-black |
| C64 | The C64's blue screen, with the C64 font from the character ROM |
| Solarized Light, Solarized Dark | Solarized colors, made a little stronger so every role is easy to read |
| Monokai | A Monokai-style dark scheme |

Every built-in scheme passes a contrast check:

- text and comments need a contrast of at least 4.5:1 against the background, the current line and the marked lines;
- syntax colors and markers need at least 3:1.

The C64 scheme keeps the real blue background ($06). Its text is a brighter light blue than $0E, because the real light blue on blue is only about 2.3:1.

Colors that show the C64 itself stay true in every scheme: the 16 C64 colors in the graphics editors, sprites and bitmaps, and the blue directory listing in the media manager.

## Your own schemes

1. Select a scheme and click **Duplicate**. The copy is yours to change.
2. Pick a color in the list and click **Color…**. For text colors you can also turn on **Bold** or **Italic**.
3. The preview shows assembler and BASIC with a breakpoint, the debugger's line, an error, a search hit and the current line.
4. Under the preview, C64Wizard says whether every color is still easy to read, and if not, which ones fall short.

**Rename…** and **Delete** work on your own schemes. Delete moves the file to the Trash.

**Export…** saves any scheme as a JSON file to share. **Import…** adds one; a file that isn't a valid scheme is refused with the reason.

Your schemes are files in `~/Library/Application Support/C64Wizard/themes`, one `.json` file per scheme:

```json
{
  "format": "c64wizard-color-scheme",
  "version": 1,
  "name": "Night Shift",
  "appearance": "dark",
  "font": "",
  "colors": {
    "background": "#1e1e1e",
    "comment": { "color": "#7fa86a", "bold": false, "italic": true }
  }
}
```

Colors you leave out come from the built-in Light or Dark scheme, depending on `appearance`. `font` can be `"C64 (ROM)"` or the name of an installed font.

## Editor font

**Editor font** chooses the font of the source editor:

- **The color scheme's font** (the default) uses macOS's fixed-width font, or the C64 font for the C64 scheme.
- **C64 (from the character ROM)** uses the C64's own letters, made from the character ROM. It always uses whole C64 pixels, so it stays sharp: the size is rounded to 8, 16, 24… screen pixels per character.
- Any fixed-width font installed on your Mac.
