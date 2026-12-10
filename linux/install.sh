#!/bin/sh
# Install rog-fan-control. Run from this folder: sudo ./install.sh
set -e
[ "$(id -u)" = 0 ] || { echo "Run with sudo: sudo ./install.sh"; exit 1; }
cd "$(dirname "$0")"
HELPER=/usr/local/lib/rog-fan-control/rog-fan-helper

pkg_install() {   # pkg_install <apt pkgs> | <dnf pkgs> | <pacman pkgs> | <zypper pkgs>
  if command -v apt-get >/dev/null; then apt-get install -y $1 || { apt-get update && apt-get install -y $1; }
  elif command -v dnf >/dev/null; then dnf install -y $2
  elif command -v pacman >/dev/null; then pacman -S --needed --noconfirm $3
  elif command -v zypper >/dev/null; then zypper --non-interactive install $4
  else return 1; fi
}

echo "==> Checking GUI dependencies (Python 3 + GTK 3 + polkit)"
if ! /usr/bin/python3 -c 'import gi; gi.require_version("Gtk","3.0"); from gi.repository import Gtk' 2>/dev/null; then
  pkg_install "python3-gi gir1.2-gtk-3.0" "python3-gobject gtk3" "python-gobject gtk3" \
              "python3-gobject-Gdk typelib-1_0-Gtk-3_0" \
    || echo "   (could not install automatically; install python3-gi and GTK 3 yourself)"
fi
if ! command -v pkexec >/dev/null; then
  pkg_install "pkexec" "polkit" "polkit" "polkit" || pkg_install "policykit-1" "" "" "" \
    || echo "   (could not install polkit/pkexec automatically)"
fi

echo "==> Installing files"
install -Dm755 rog-fan-helper $HELPER
install -Dm755 rog-fan-gui /usr/local/bin/rog-fan-gui
install -Dm644 data/rog-fan-control.png /usr/share/pixmaps/rog-fan-control.png
install -Dm644 data/org.rogfan.helper.policy /usr/share/polkit-1/actions/org.rogfan.helper.policy
install -Dm644 data/rog-fan-control.desktop /usr/share/applications/rog-fan-control.desktop
install -Dm644 data/rog-fan-control.service /etc/systemd/system/rog-fan-control.service
SLEEPDIR=/usr/lib/systemd/system-sleep; [ -d /lib/systemd/system-sleep ] && [ ! -d $SLEEPDIR ] && SLEEPDIR=/lib/systemd/system-sleep
install -Dm755 data/rog-fan-sleep $SLEEPDIR/rog-fan-control
[ -f /etc/rog-fan-control.conf ] || printf 'limit=50\npercent=0\n' > /etc/rog-fan-control.conf
chmod 644 /etc/rog-fan-control.conf

echo "==> Preparing the firmware interface"
modprobe asus-nb-wmi 2>/dev/null || true
mountpoint -q /sys/kernel/debug || mount -t debugfs none /sys/kernel/debug 2>/dev/null || true
MODS="asus-nb-wmi"
if ! $HELPER probe >/dev/null 2>&1; then
  echo "   debugfs route not usable here (often Secure Boot lockdown); trying acpi_call"
  modprobe acpi_call 2>/dev/null || {
    pkg_install "acpi-call-dkms" "acpi_call" "acpi_call-dkms" "acpi_call-kmp-default" || true
    modprobe acpi_call 2>/dev/null || true
  }
  MODS="$MODS acpi_call"
fi
printf '%s\n' $MODS > /etc/modules-load.d/rog-fan-control.conf

systemctl daemon-reload
systemctl enable rog-fan-control.service >/dev/null 2>&1
systemctl restart rog-fan-control.service

echo
if $HELPER probe; then
  echo
  echo "Done. Open 'ROG Fan Boost' from your app menu, or run: rog-fan-gui"
else
  echo
  echo "Installed, but the firmware check failed - see README, section 'If probe fails'."
  if [ -d /sys/firmware/efi ] && mokutil --sb-state 2>/dev/null | grep -q enabled; then
    echo "Secure Boot is on: if acpi_call was just built, reboot and enroll the MOK key when asked,"
    echo "then run: sudo systemctl restart rog-fan-control"
  fi
fi
