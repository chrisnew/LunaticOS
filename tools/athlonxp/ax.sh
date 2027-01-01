#!/bin/bash
# Run a command on the Athlon XP (the 32-bit test machine), and show it with its
# output on that machine's first console (tty1) too, for whoever sits there.
#
#   tools/athlonxp/ax.sh COMMAND           run COMMAND there, in a shell
#   tools/athlonxp/ax.sh -                 the same with the command from standard input
#   tools/athlonxp/ax.sh --here COMMAND    run COMMAND on this computer, shown there too
#   tools/athlonxp/ax.sh --follow LOG      show this computer's file LOG there as it grows
#                                          (until the script is stopped)
#   tools/athlonxp/ax.sh --say TEXT        only write TEXT there
#
# The exit status is COMMAND's. Nothing secret belongs in a command: it is on a
# screen. AX_HOST names another machine (default athlonxp); its user needs sudo
# without a password.
set -uo pipefail
host=${AX_HOST:-athlonxp}
connect=(ssh -o BatchMode=yes -o ControlMaster=auto -o "ControlPath=${XDG_RUNTIME_DIR:-/tmp}/ax-%C" -o ControlPersist=600)
# A console that is stopped (Scroll Lock) must not stop the command: what does not
# go out within the time is left out.
mirror='sudo sh -c "timeout \$0 cat >/dev/tty1; cat >/dev/null"'
console() { "${connect[@]}" "$host" "$mirror 7200"; }
case ${1:-} in
    --here)
        { printf '\n\e[1;33m[%s] $ %s\e[0m\n' "$(hostname)" "$2"; bash -c "$2" </dev/null 2>&1; } | tee >(console)
        exit "${PIPESTATUS[0]}" ;;
    --follow) tail -n 3 -F "${2:?a file}" 2>/dev/null | grep --line-buffered -o '^.\{1,150\}' | console ;;
    --say) printf '\e[1;36m%s\e[0m\n' "$2" | console ;;
    ''|-h|--help) sed -n '2,/^set -/p' "$0" | sed '$d; s/^# \{0,1\}//'; exit 2 ;;
    *)
        command=$1
        [[ $command != - ]] || command=$(cat)
        # The command as one word; its status comes back through the pipe.
        "${connect[@]}" "$host" bash -s <<EOF
set -o pipefail
command=\$(echo $(base64 -w0 <<<"$command") | base64 -d)
{ printf '\n\e[1;32m\$ %s\e[0m\n' "\$command" | sudo sh -c 'timeout 5 cat >/dev/tty1'; } 2>/dev/null
bash -c "\$command" </dev/null 2>&1 | tee >($mirror 7200)
exit \${PIPESTATUS[0]}
EOF
        ;;
esac
