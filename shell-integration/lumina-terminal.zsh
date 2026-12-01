# Lumina Terminal shell integration for zsh.
#
# The shell tells the terminal the user, the host and the directory.
# Refer to lumina-terminal.bash for the list of sequences.
#
# On this machine, Lumina Terminal loads this file automatically.
# On a different machine (a machine that you connect to with ssh), copy the file
# to that machine. Then add this line to ~/.zshrc:
#   source /path/to/lumina-terminal.zsh

# This script is only for interactive shells. A shell loads it only one time.
[[ -o interactive ]] || return 0
[[ -n "$__lumina_terminal_loaded" ]] && return 0
__lumina_terminal_loaded=1

# Zsh calls this function before each prompt.
__lumina_terminal_precmd() {
  print -Pn '\e]1337;RemoteHost=%n@%M\a'
  printf '\033]1337;CurrentDir=%s\007' "$PWD"
  print -n '\e]133;A\a'
  # Other tools can replace PS1 at any time. If the end mark is not in PS1, the function adds it again.
  if [[ "$PS1" != *'133;B'* ]]; then
    PS1="${PS1}%{"$'\e]133;B\a'"%}"
  fi
}

# Zsh calls this function after the user enters a command and before the command starts.
__lumina_terminal_preexec() {
  print -n '\e]133;C\a'
}

autoload -Uz add-zsh-hook
add-zsh-hook precmd __lumina_terminal_precmd
add-zsh-hook preexec __lumina_terminal_preexec
