#!/bin/bash
# Install the updater beside an existing LunaticOS setup.
set -euo pipefail
root=$(cd -- "$(dirname -- "$0")/.." && pwd)
url=${1:?update catalog HTTPS URL}
key=$(realpath -e "${2:?catalog public key file}")
channel=${3:-pilot}
[[ $EUID -ne 0 && $channel =~ ^(pilot|stable)$ ]]
python3 - "$root" "$url" <<'PY'
import sys
sys.path.insert(0, sys.argv[1] + '/update')
from client import allowed
if not allowed(sys.argv[2]):
    raise SystemExit('Use HTTPS or a loopback HTTP catalog.')
PY
config="${XDG_CONFIG_HOME:-$HOME/.config}/win4wine"
applications="${XDG_DATA_HOME:-$HOME/.local/share}/applications"
test -s "$config/session.json"
ui="$root/.local/bridge/lunatic-update-ui.exe"
if [[ ! -f $ui ]]; then
    bash "$root/update/build-window.sh" "$ui"
fi
install -Dm755 "$ui" "$HOME/.local/libexec/lunatic-update/lunatic-update-ui.exe"
install -Dm755 "$root/update/client.py" "$HOME/.local/libexec/lunatic-update/client.py"
install -Dm644 "$root/update/window.py" "$HOME/.local/libexec/lunatic-update/window.py"
install -Dm644 "$key" "$config/update-key.pem"
python3 - "$config" "$root" "$url" "$channel" <<'PY'
import json
from pathlib import Path
import sys
directory, bootstrap, url, channel = sys.argv[1:]
path = Path(directory)
(path / 'update.json').write_text(json.dumps(dict(bootstrap=bootstrap, url=url, channel=channel,
                                                    key=str(path / 'update-key.pem')), indent=2) + '\n')
PY
install -d "$applications"
cat > "$applications/lunatic-update.desktop" <<DESKTOP
[Desktop Entry]
Type=Application
Name=Lunatic Update
Exec=python3 "$HOME/.local/libexec/lunatic-update/window.py"
Icon=system-software-update
Categories=System;
DESKTOP
temp=$(mktemp)
trap 'unlink "$temp"' EXIT
cat > "$temp" <<'WRAPPER'
#!/bin/sh
set -eu
checkout=$(python3 -c 'import json, os; from pathlib import Path; p=Path(os.environ.get("XDG_CONFIG_HOME") or Path.home()/".config"); print(json.loads((p/"win4wine/update.json").read_text())["bootstrap"])')
exec python3 "$HOME/.local/libexec/lunatic-update/client.py" launch "$checkout"
WRAPPER
sudo install -Dm755 "$temp" /usr/local/bin/lunatic-update-session
sudo install -Dm644 "$root/update/xp-shell-update.desktop" /usr/share/xsessions/xp-shell-update.desktop
