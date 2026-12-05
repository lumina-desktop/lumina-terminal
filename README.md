# The Lumina Terminal

Lumina Terminal is the terminal emulator of the Lumina desktop. It uses libvterm for the terminal emulation and Qt6 Widgets for the windows. It operates on Linux and FreeBSD.

The license is the 3-clause BSD license. Refer to the `LICENSE` file.

![](./images/terminal.png)
## Functions

- Tabs, split views in two directions, and more than one window. You can move a tab into its own window or into a different window.
- Session restore. At the next start, the program opens the windows, tabs, split views and directories of the last session again.
  - If a program was in operation in a terminal (for example `ssh`, `top` or `vim`), the program types its command on the command line. The program does not run the command.
  - If a saved directory does not exist at the start (for example, a removable drive is not attached), the shell starts in the home directory. The program types `cd <directory>` on the command line and keeps the directory in the session file.
- Identity colors:
  - In a root prompt, the user name and the `#` character are red. A red frame shows a root terminal.
  - The name of a remote host gets a color from its name. The same host always gets the same color.
  - The git branch of the current directory can show in the tab text and in the bash prompt, with a color from the branch name.
- Saved ssh targets in the right click menu.
- Find in the scrollback (Ctrl+Shift+F).
- History files (optional). For each terminal, the program writes a raw output log and a list of the commands in `~/.lterm/`. A dialog searches these files.
- A settings window for the font, the scrollback size, the colors, transparency, the ssh targets and the history files.
- One process for each user. A second start of the program opens a new window in the process that is in operation.

## Requirements

| Item | Version |
| --- | --- |
| C++ compiler | C++17 |
| CMake | 3.16 or later |
| Qt6 | Core, Gui, Widgets (Test for the tests) |
| libvterm | 0.3.3 (found with `pkg-config vterm`) |
| LibLumina | 6.0 or later |
| libutil | FreeBSD only, for `forkpty` |

## Build

The examples use LibLumina in `$HOME/lumina-dev`. Change the paths to agree with your system.

```
cmake -S <source directory> -B ~/build/lumina-terminal -DCMAKE_PREFIX_PATH=$HOME/lumina-dev
cmake --build ~/build/lumina-terminal -j
```

To start the program from the build directory:

```
~/build/lumina-terminal/lumina-terminal
```

When the program starts from the build directory, it uses the shell integration scripts of the source tree.

## Tests

The tests use QtTest and CTest. To run the tests without a display:

```
QT_QPA_PLATFORM=offscreen ctest --test-dir ~/build/lumina-terminal
```

To build without the tests, add `-DBUILD_TESTING=OFF` to the first `cmake` command.

## Install

The install prefix is set when you configure the build. The program keeps the path of the shell integration scripts from this prefix. Thus, you must set the prefix in the first `cmake` command, not only at install time.

```
cmake -S <source directory> -B ~/build/lumina-terminal-install \
      -DCMAKE_PREFIX_PATH=$HOME/lumina-dev \
      -DCMAKE_INSTALL_PREFIX=/usr/local \
      -DCMAKE_BUILD_TYPE=RelWithDebInfo \
      -DBUILD_TESTING=OFF
cmake --build ~/build/lumina-terminal-install -j
sudo cmake --install ~/build/lumina-terminal-install
```

The install puts these files below the prefix:

| File | Location |
| --- | --- |
| Program | `bin/lumina-terminal` |
| Desktop file | `share/applications/lumina-terminal.desktop` |
| Shell integration scripts | `share/lumina-desktop/lumina-terminal/` |
| Manual page | `lumina-terminal(1)` |

CMake writes the list of installed files to `install_manifest.txt` in the build directory. To remove the program, delete the files in this list.

## Usage

```
lumina-terminal [-new-instance]
```

`-new-instance` starts a separate process. Without this option, the program sends the request to the process that is in operation.

### Keyboard shortcuts

| Key | Action |
| --- | --- |
| Ctrl+Shift+T | New tab |
| Ctrl+Shift+N | New window |
| Shift+Left, Shift+Right | Previous tab, next tab |
| Ctrl+Alt+Left, Ctrl+Alt+Right | Move the tab |
| Ctrl+(, Ctrl+) | Split side by side, split one above the other |
| Ctrl+Shift+Left/Right/Up/Down | Go to the terminal on that side of a split view |
| Ctrl+Shift+W | Close the terminal |
| Ctrl+Shift+H | Move the tab into a new window |
| Ctrl+Shift+C, Ctrl+Shift+V | Copy, paste |
| Shift+Insert, middle mouse button | Paste the mouse selection |
| Ctrl+Shift+F | Find |
| Shift+PageUp, Shift+PageDown, Shift+Up, Shift+Down | Scroll |
| Ctrl++, Ctrl+-, Ctrl+Alt+0 | Larger, smaller, normal font size |
| Ctrl+Wheel up / down | Larger, smaller font size |
| Ctrl+Shift+K | Clear the scrollback and reset the terminal |
| F11 | Full screen |
| Ctrl+Shift+, | Settings |
| Ctrl+Shift+Q | Quit. The program keeps all windows for the next start. |

The right mouse button opens a menu with all actions and the saved ssh targets. To select text while a program uses the mouse, hold Shift.

To move a tab into a new window, drag the tab out of the tab row. To move a tab into a different window, drop the tab on that window, or use "Move Tab to Window" in the right click menu.

## Files

| File | Content |
| --- | --- |
| `~/.config/lumina-desktop/lumina-terminal.conf` | Settings |
| `~/.config/lumina-desktop/lumina-terminal-session.json` | The saved session |
| `~/.lterm/` | History files, when this function is on. The program does not delete these files. |

An installed program and a program in a build directory use the same files.

## Shell integration

The shell integration scripts tell the terminal the host, the user, the directory and the start of each prompt. For a local bash, the program loads the script automatically. Scripts for zsh and tcsh are also available. Refer to `shell-integration/README.md`.

Without shell integration, the program reads the local processes and the prompt text. This gives less information, for example on a remote host.

## Known limits

- Wayland does not let a program set or read the position of its windows. Session restore does not restore window positions.
- The program does not restore the scrollback text. It does not start the programs that were in operation again. It only types their commands.
- For a pipeline (for example `dmesg | less`), session restore types only the first command of the pipeline.
- Session restore does not type a command that contains a control character, for example a new line in an argument.
- The program has no translation files at this time.
- The keyboard shortcuts are not configurable at this time.
