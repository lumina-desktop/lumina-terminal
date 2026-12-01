# Lumina Terminal starts zsh with ZDOTDIR set to this directory.
# As a result, zsh reads this file first. This file does these steps:
# 1. It sets ZDOTDIR to its initial value.
# 2. It reads the .zshenv of the user.
# 3. It loads the shell integration.
# Zsh reads all the other start files (for example .zshrc) from the directory
# of the user, as it usually does.

__lumina_terminal_directory="${${(%):-%x}:A:h}"

if [[ -n "${LUMINA_TERMINAL_USER_ZDOTDIR+set}" ]]; then
  export ZDOTDIR="$LUMINA_TERMINAL_USER_ZDOTDIR"
  unset LUMINA_TERMINAL_USER_ZDOTDIR
else
  unset ZDOTDIR
fi

if [[ -r "${ZDOTDIR:-$HOME}/.zshenv" ]]; then
  source "${ZDOTDIR:-$HOME}/.zshenv"
fi

source "$__lumina_terminal_directory/../lumina-terminal.zsh"
unset __lumina_terminal_directory
