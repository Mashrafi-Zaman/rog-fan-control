#!/bin/sh
set -e
[ "$(id -u)" = 0 ] || { echo "run with sudo"; exit 1; }
/usr/local/lib/rog-fan-control/rog-fan-helper set 0 >/dev/null 2>&1 || true
systemctl disable --now rog-fan-control.service 2>/dev/null || true
rm -rf /usr/local/lib/rog-fan-control /usr/local/bin/rog-fan-gui \
  /usr/share/polkit-1/actions/org.rogfan.helper.policy \
  /usr/share/applications/rog-fan-control.desktop \
  /etc/systemd/system/rog-fan-control.service \
  /usr/lib/systemd/system-sleep/rog-fan-control /lib/systemd/system-sleep/rog-fan-control \
  /etc/rog-fan-control.conf /etc/modules-load.d/rog-fan-control.conf \
  /usr/share/pixmaps/rog-fan-control.png
systemctl daemon-reload
echo "Removed."
