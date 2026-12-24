#!/usr/bin/env bash
set -euo pipefail
cd -- "$(dirname -- "${BASH_SOURCE[0]}")"
if pgrep -u "$(id -u)" -x E2Mix >/dev/null 2>&1; then
    echo "Quit E2Mix from its tray menu before updating." >&2
    exit 1
fi
bash build-linux.sh
package="$PWD/build-linux/e2mix_0.29.0_$(dpkg --print-architecture).deb"
test -f "$package"
sudo apt install "$package"
echo "Installed. Start E2Mix from the applications menu; future logins start it in the tray."
