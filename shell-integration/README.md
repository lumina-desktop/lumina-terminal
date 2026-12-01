# Shell integration

These scripts let a shell tell Lumina Terminal which user and host it runs as and which directory it is in. The terminal uses this to color the host name, to mark root sessions and to remember the directory of each terminal.

The terminal also works without them:

- On the local machine it reads user and directory from the running process.
- For ssh it reads the target from the ssh command line and the user and host from the prompt text (`user@host ... $` or `#`).

The scripts make this exact, and they are the only way for the terminal to know the directory on a remote host.

## Files

| Shell | File | Loaded automatically on the local machine |
| --- | --- | --- |
| bash | `lumina-terminal.bash` | yes |
| zsh | `lumina-terminal.zsh` (through `zsh/.zshenv`) | yes |
| tcsh | `lumina-terminal.csh` | no, add `source /path/to/lumina-terminal.csh` to `~/.tcshrc` |
| sh | none | not possible, see below |

Automatic loading never changes a file in the home directory. bash is started with `--rcfile`, zsh with `ZDOTDIR`; both scripts read the normal start files of the user first.

## Remote hosts

Copy the script for the remote shell to the remote host and add one line to the start file of that shell, for example in `~/.bashrc`:

```
source ~/lumina-terminal.bash
```

## Git branch in the prompt

Bash only. When the variable `LUMINA_TERMINAL_GIT_PROMPT` is set, the bash script
adds ` (branch)` after the directory (`\W` or `\w`) of the prompt while the
directory is inside a git repository. Lumina Terminal sets the variable when its
option "Show the git branch in the prompt" is on. A prompt without `\W` or `\w`
is left as it is.

## Why there is no script for sh

The Bourne shell (`/bin/sh` on FreeBSD, `dash` on Linux) has no hook that runs before a prompt. The only place for the sequences would be the prompt text itself, and the line editor of sh counts them as visible characters, which breaks the editing of long command lines. A terminal running sh uses the process and prompt reading described above.

## Sequences

| Sequence | Meaning |
| --- | --- |
| `OSC 133 ; A` | the prompt starts here |
| `OSC 133 ; B` | the prompt ends here, the typed command follows |
| `OSC 133 ; C` | the command was entered, its output follows |
| `OSC 1337 ; RemoteHost=user@host` | user and host of the shell |
| `OSC 1337 ; CurrentDir=directory` | working directory of the shell |
| `OSC 7 ; file://host/directory` | also understood, sent by some shells on their own |

`OSC` is the escape character followed by `]`. Each sequence ends with the bell character.
