# rog-fan-control: ROG Gaming Center fan boost for Linux (GL553VD)

A Linux recreation of the **Fan Boost** slider in ASUS ROG Gaming Center, built
by decompiling the 2019 Gaming Center build installed on this laptop (`AsusWin32API.dll`, `ROGGamingCenter.exe`).

## What Gaming Center actually does

| Action | Firmware call (ASUS ATK WMI) |
|---|---|
| Move fan slider (0–99 %) | `DEVS(0x00110015, round(percent × SystemFanLimit / 100))` |
| Slider at 100 % (MAX, ~5400 rpm) | `DEVS(0x00110015, 255)` |
| Read fan RPM | `DSTS(0x00110013)` → `(value & 0xFFFF) × 100` (reads 25500 at MAX, so the app shows **MAX** there, as Gaming Center does) |

The slider behaves like Gaming Center's: the mouse gives whole steps 0–98, and **Max only in the last
thumb-width of the track** (99 % can't be selected there either). The firmware value uses .NET-style
"round half to even", so 1 % sends 0, 5 % sends 2, 9 % sends 4, and so on.

`SystemFanLimit` comes from the Windows registry
(`HKLM\SOFTWARE\ASUS\ROG Gaming Center\ROG ATKStatus`), default **50**, clamped 10–100.
Gaming Center waits 500 ms after the slider stops before writing. This app does the same.

On Linux these calls go through the kernel's `asus-nb-wmi` debugfs interface
(`/sys/kernel/debug/asus-nb-wmi/`). If that's blocked (Secure Boot "lockdown"), the app switches to the
`acpi_call` module automatically, and the installer installs it for you.

A small background service (`rog-fan-control.service`) keeps your setting applied at boot, re-applies
it 15 s later and after every resume from sleep, and publishes the fan RPM for the window.

## Install

The installer pulls in anything missing (Python GTK 3 bindings, polkit, and acpi_call if needed)
on Ubuntu/Debian/Mint, Fedora, Arch/Manjaro and openSUSE.

```sh
tar xzf rog-fan-control.tar.gz && cd rog-fan-control
sudo ./install.sh
```

The installer runs a **probe** at the end. You want to see `slider_supported=1`.
Then open **ROG Fan Boost** from the app menu, or run `rog-fan-gui`.

The slider setting is saved in `/etc/rog-fan-control.conf`. Slider: arrow keys ±1, Page Up/Down ±10,
Home = Auto, End = Max.

If Secure Boot is on and acpi_call had to be built, Ubuntu asks for a MOK password during install:
reboot, choose **Enroll MOK**, enter that password, then run `sudo systemctl restart rog-fan-control`.

## Command line

```sh
sudo /usr/local/lib/rog-fan-control/rog-fan-helper probe     # firmware check
sudo /usr/local/lib/rog-fan-control/rog-fan-helper set 100   # MAX
sudo /usr/local/lib/rog-fan-control/rog-fan-helper set 0     # back to Auto
sudo /usr/local/lib/rog-fan-control/rog-fan-helper get
```

## Calibration

`limit=50` in `/etc/rog-fan-control.conf` matches Gaming Center on this laptop (its registry has no
`SystemFanLimit`, so it uses the default 50). It only affects the 1–99 % range.

## If probe fails

0. `systemctl status rog-fan-control` and `cat /run/rog-fan-control/status` show what the service sees.
1. `lsmod | grep asus` should show `asus_nb_wmi`. If not: `sudo modprobe asus-nb-wmi`.
2. `ls /sys/kernel/debug/asus-nb-wmi` should list `dev_id ctrl_param devs dsts`.
   If `/sys/kernel/debug` is empty: `sudo mount -t debugfs none /sys/kernel/debug`.
   Secure Boot "lockdown" can block debugfs. In that case install `acpi_call`
   (`sudo apt install acpi-call-dkms && sudo modprobe acpi_call`) and the helper will use it.
3. If you have to use acpi_call and get `AE_NOT_FOUND`, the method path differs. Find it with
   `sudo cat /sys/firmware/acpi/tables/DSDT > dsdt.dat && iasl -d dsdt.dat && grep -n "Method (WMNB" dsdt.dsl`
   and set it, e.g. `ROGFAN_ATKD='\_SB.ATKD.WMNB'`.
4. `slider_supported=0` means the BIOS doesn't advertise `0x00110015` under Linux.
   Try `sudo rog-fan-helper raw 255` anyway and listen: some ASUS BIOSes still accept it.

## Safety

The app writes only the same register with the same values Gaming Center uses.
It never turns the fans off or below the BIOS curve: 0 = the BIOS's own automatic control.
The polkit rule lets the logged-in desktop user change the fan without a password.
Change `allow_active` to `auth_admin_keep` in
`/usr/share/polkit-1/actions/org.rogfan.helper.policy` if you'd rather be asked.

Remove everything with `sudo ./uninstall.sh`.
