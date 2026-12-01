# Lumina Terminal shell integration for bash.
#
# The shell tells the terminal the user, the host and the directory.
# The terminal uses this data for these functions:
# - It gives a color to the host name.
# - It puts a mark on root sessions.
# - It records the directory.
# The shell sends these sequences:
#   OSC 133 ; A        The prompt starts here.
#   OSC 1337 ; RemoteHost=user@host
#   OSC 1337 ; CurrentDir=directory
#   OSC 133 ; B        The prompt ends here. The command comes after it.
#   OSC 133 ; C        The user entered the command. The output of the command comes after it.
#
# On this machine, Lumina Terminal loads this file automatically.
# On a different machine (a machine that you connect to with ssh), copy the file
# to that machine. Then add this line to ~/.bashrc:
#   source /path/to/lumina-terminal.bash

# Lumina Terminal starts bash as "bash --rcfile <this file>".
# Then bash does not read the normal start files. This script reads them here first.
if [ -n "$LUMINA_TERMINAL_LOAD_USER_FILES" ]; then
  unset LUMINA_TERMINAL_LOAD_USER_FILES
  if [ -r /etc/bash.bashrc ]; then . /etc/bash.bashrc; fi
  if [ -r "$HOME/.bashrc" ]; then . "$HOME/.bashrc"; fi
fi

# This script is only for interactive shells. A shell loads it only one time.
case "$-" in
  *i*) ;;
  *) return 0 ;;
esac
if [ -n "$__lumina_terminal_loaded" ]; then return 0; fi
__lumina_terminal_loaded=1

# If the current directory is in a git repository, this function prints " (branch)".
# If the repository has no current branch, the function prints " (commit)".
# If the current directory is not in a git repository, the function prints nothing.
__lumina_terminal_branch() {
  local branch
  branch=$(git symbolic-ref --quiet --short HEAD 2>/dev/null) \
    || branch=$(git rev-parse --short HEAD 2>/dev/null) \
    || return 0
  printf ' (%s)' "$branch"
}

# Bash calls this function before each prompt. Other tools can replace PS1 at any time.
# If the marks are not in PS1, the function adds them again.
__lumina_terminal_prompt() {
  # The prompt shows the git branch after the directory: "[user@host dir (branch)]$".
  # The terminal asks for this with the setting "git branch in the prompt".
  # The function puts the call after the first \W or \w of PS1.
  # If PS1 has no \W and no \w, the function does not change the prompt.
  if [ -n "$LUMINA_TERMINAL_GIT_PROMPT" ]; then
    case "$PS1" in
      *'__lumina_terminal_branch'*) ;;
      *'\W'*) PS1="${PS1/\\W/\\W\$(__lumina_terminal_branch)}" ;;
      *'\w'*) PS1="${PS1/\\w/\\w\$(__lumina_terminal_branch)}" ;;
    esac
  fi
  case "$PS1" in
    *'133;A'*) ;;
    *) PS1='\[\033]133;A\007\033]1337;RemoteHost=\u@\H\007\033]1337;CurrentDir=${PWD}\007\]'"$PS1"'\[\033]133;B\007\]' ;;
  esac
}

# PROMPT_COMMAND is a list in newer bash versions. It is plain text in older bash versions.
case "$(declare -p PROMPT_COMMAND 2>/dev/null)" in
  "declare -a"*) PROMPT_COMMAND+=("__lumina_terminal_prompt") ;;
  *) PROMPT_COMMAND="${PROMPT_COMMAND:+$PROMPT_COMMAND
}__lumina_terminal_prompt" ;;
esac

# Bash prints PS0 after the user enters a command and before the command starts.
case "$PS0" in
  *'133;C'*) ;;
  *) PS0='\033]133;C\007'"$PS0" ;;
esac
