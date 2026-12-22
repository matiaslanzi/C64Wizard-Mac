# Keyboard shortcuts

These are the default shortcuts. You can change them, or give one to a menu command that has
none: see "Changing a shortcut" at the end of this page.

On a Mac keyboard the F-keys may need the **fn** key, unless *Use F1, F2, etc. keys as
standard function keys* is on in System Settings > Keyboard.

## Files and projects

| Shortcut | Command |
|---|---|
| Shift+Cmd+N | New Project… |
| Cmd+N | New File… |
| Shift+Cmd+O | Open Project… |
| Cmd+O | Open File… |
| Cmd+S | Save |
| Option+Cmd+S | Save All |
| Shift+Cmd+S | Save Project As… |
| Cmd+W | Close Tab |
| Shift+Cmd+W | Close Project |
| Cmd+M | Minimize the window |
| Cmd+, | Preferences |
| Cmd+Q | Quit |

## Editing

| Shortcut | Command |
|---|---|
| Cmd+Z | Undo (in code, graphics and disk images) |
| Shift+Cmd+Z | Redo |
| Cmd+X | Cut |
| Cmd+C | Copy (in the graphics editors: the item or selection) |
| Cmd+V | Paste |
| Cmd+/ | Toggle comment (REM in BASIC, // in assembler) |
| Cmd+D | Duplicate line |
| Cmd+] / Cmd+[ | Indent / outdent (also Tab / Shift+Tab on selected lines) |
| Ctrl+I or Shift+Cmd+I | Re-indent (assembler) |
| Option+Cmd+R | Renumber Lines… (BASIC) |
| Option+click | Open a web address in the browser, a memory address in the Commodore Navigator memory map, or an opcode in its opcode table |

## Find and replace

| Shortcut | Command |
|---|---|
| Cmd+F | Find in the current file (the selection is the query) |
| Cmd+G / Shift+Cmd+G | Next / previous match (Return / Shift+Return in the find bar) |
| Cmd+E | Use the selection for Find |
| Option+Cmd+F | Replace |
| Shift+Cmd+F | Find in Project |
| Option+Shift+Cmd+F | Replace in Project |
| Esc | Close the find bar |
| Cmd+L | Go to line (source editor; a BASIC line number in .bas files), address or offset (byte editor) |

## Build and run

| Shortcut | Command |
|---|---|
| Cmd+B | Build |
| Cmd+R | Build and Run in VICE |
| Shift+Cmd+R | Build & Run on Ultimate |

## Debugging

| Shortcut | Command |
|---|---|
| F5 | Start Debugging / Continue |
| Shift+F5 | Stop Debugging |
| F10 | Step Over |
| F11 | Step Into (macOS uses F11 for Show Desktop unless you change it) |
| Shift+F11 | Step Out |
| Cmd+F10 | Run to Cursor |
| F9 | Toggle Breakpoint |

## Help

| Shortcut | Command |
|---|---|
| F1 or Cmd+? | Help for the editor or panel you are in |
| Cmd+F | Search help (in the help window) |
| Cmd+[ and Cmd+] | Back and forward (in the help window) |
| Escape or Cmd+W | Close the help window |

## Changing a shortcut

1. Open **C64Wizard › Preferences…** (Cmd+,) and choose the **Keybindings** tab. It lists every
   menu command. The search field finds one by name or by shortcut.
2. Click a command, then click **Shortcut** and press the new keys.
3. Click **OK**. The shortcut works at once in every open window.

- If another command had those keys, it loses them, and a line under the list says which one.
- A shortcut needs Cmd or Ctrl, unless it is a function key: other keys are for typing.
- Shortcuts that macOS uses itself, such as Cmd+H (Hide) and Cmd+Space (Spotlight), are refused.
- **Remove** leaves a command without a shortcut. **Use Default** puts its own one back, and
  **Reset All** does that for every command. Changed shortcuts are in bold.
- The gray ones (Undo, Redo, Cut, Copy, Paste, Preferences and Quit) are the same in every Mac
  app and can't be changed. Keys that work only inside an editor or the help window aren't
  listed.
