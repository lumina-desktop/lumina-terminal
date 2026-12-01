# Lumina Terminal shell integration for tcsh.
#
# The shell tells the terminal the user, the host and the directory.
# Refer to lumina-terminal.bash for the list of sequences.
#
# tcsh cannot load an additional file at the start. As a result, Lumina Terminal
# cannot load this file automatically. Add this line to ~/.tcshrc (or ~/.cshrc).
# Do this on this machine and on each machine that you connect to with ssh:
#   source /path/to/lumina-terminal.csh

# This script is only for interactive shells.
if ( $?prompt ) then
  # tcsh calls "precmd" before each prompt.
  alias precmd 'printf "\033]1337;RemoteHost=%s@%s\007\033]1337;CurrentDir=%s\007\033]133;A\007" "$user" "$HOST" "$cwd"'
  # tcsh calls "postcmd" after the user enters a command and before the command starts.
  alias postcmd 'printf "\033]133;C\007"'
endif
