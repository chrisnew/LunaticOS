#!/bin/bash
# Three changes for a faster boot of the EeePC (plans/performance.md, task 7). Copy it
# there and run:
#
#   ./boot-tune.sh status        what is changed now (no root needed)
#   sudo ./boot-tune.sh apply    make the three changes
#   sudo ./boot-tune.sh undo     take them back
#
# 1. The logon screen no longer waits for the network: a copy of
#    systemd-user-sessions.service in /etc without network.target in After= (a drop-in
#    cannot remove one). At shutdown, user sessions are then no longer sure to end
#    before the network does, so an open ssh connection may hang there. The copy does
#    not follow updates of systemd's own file: "status" says when they differ.
# 2. systemd-binfmt.service is masked: here it only lets .pyc files be run directly.
# 3. GRUB waits 1 s instead of 5. Its menu is still shown (it leads to the older kernel).
#
# "apply" and "undo" can each be run twice. Nothing takes effect before the next boot;
# run "systemctl daemon-reload" to check the unit before that.
set -euo pipefail
PATH=/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin

unit=systemd-user-sessions.service
shipped=/usr/lib/systemd/system/$unit
copy=/etc/systemd/system/$unit
marker='# LunaticOS boot-tune: systemd'\''s own file, without network.target in After='
binfmt=systemd-binfmt.service
grub=/etc/default/grub
before=5
after=1

fail() { printf '%s\n' "$*" >&2; exit 1; }

# The shipped unit with network.target taken out of its After= lines.
without_network() {
    printf '%s\n' "$marker"
    sed -E '/^After=/ { s/([= ])network\.target( |$)/\1\2/; s/  +/ /g; s/ +$//; }' "$shipped"
}

ours() { [[ -f $copy && ! -L $copy ]] && [[ $(head -n 1 -- "$copy") == "$marker" ]]; }

# Anything that registers a binary format, except Python's .pyc files.
other_formats() {
    local directory file
    for directory in /etc/binfmt.d /run/binfmt.d /usr/local/lib/binfmt.d /usr/lib/binfmt.d; do
        for file in "$directory"/*.conf; do
            [[ -e $file ]] || continue
            [[ $file =~ ^/usr/lib/binfmt\.d/python3\.[0-9]+\.conf$ ]] || printf '%s\n' "$file"
        done
    done
}

status() {
    if ours; then
        printf '1. %s: changed (%s)\n' "$unit" "$copy"
        without_network | cmp -s - "$copy" || printf '   WARNING: systemd'\''s own file changed since; run undo, then apply\n'
    elif [[ -e $copy || -L $copy ]]; then
        printf '1. %s: %s is there and is not from this script\n' "$unit" "$copy"
    else
        printf '1. %s: as installed\n' "$unit"
    fi
    grep -h '^After=' -- "$( [[ -e $copy ]] && printf %s "$copy" || printf %s "$shipped" )" | sed 's/^/   /'
    printf '2. %s: %s\n' "$binfmt" "$(systemctl is-enabled "$binfmt" 2>/dev/null || true)"
    printf '3. %s: %s\n' "$grub" "$(grep '^GRUB_TIMEOUT=' "$grub" || printf 'no GRUB_TIMEOUT line')"
    if [[ -r /boot/grub/grub.cfg ]]; then
        printf '   /boot/grub/grub.cfg: %s\n' \
            "$(grep -oE '^ *set timeout(_style)?=[a-z0-9-]+' /boot/grub/grub.cfg | sed 's/^ *set //' | sort -u | tr '\n' ' ')"
    else
        printf '   /boot/grub/grub.cfg: readable by root only\n'
    fi
}

set_timeout() {  # FROM TO
    if grep -qx "GRUB_TIMEOUT=$1" "$grub"; then
        sed -i "s/^GRUB_TIMEOUT=$1\$/GRUB_TIMEOUT=$2/" "$grub"
    fi
    update-grub
}

# Everything that could stop "apply" is checked before anything changes.
apply() {
    [[ -f $shipped ]] || fail "no $shipped"
    if ! ours; then
        [[ ! -e $copy && ! -L $copy ]] || fail "$copy is there and is not from this script"
    fi
    grep -qE '^After=(.* )?network\.target( |$)' "$shipped" || fail "network.target is not in After= of $shipped"
    local formats
    formats=$(other_formats)
    [[ -z $formats ]] || fail "something else needs $binfmt: $formats"
    grep -qxE "GRUB_TIMEOUT=($before|$after)" "$grub" || fail "$grub has neither GRUB_TIMEOUT=$before nor =$after"

    local temporary
    temporary=$(mktemp "$copy.XXXXXX")
    without_network > "$temporary"
    chmod 644 "$temporary"
    mv -f -- "$temporary" "$copy"
    systemctl mask "$binfmt"
    set_timeout "$before" "$after"
}

undo() {
    if ours; then
        rm -f -- "$copy"
    elif [[ -e $copy || -L $copy ]]; then
        fail "$copy is there and is not from this script: left as it is"
    fi
    systemctl unmask "$binfmt"
    set_timeout "$after" "$before"
}

case ${1:-} in
status) status ;;
apply|undo)
    [[ $EUID -eq 0 ]] || fail "$1 needs root: sudo $0 $1"
    "$1"
    status ;;
*) sed -n '2,/^set -e/p' "$0" | sed '$d; s/^# \{0,1\}//'; exit 2 ;;
esac
