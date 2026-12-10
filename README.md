<div align="center">

<img src="linux/data/rog-fan-control.png" width="96" alt="ROG Fan Control icon">

# ROG Fan Control

**A free, open replacement for the ROG Gaming Center *Fan Boost* slider. Works on Windows and Linux.**

Built by reverse-engineering ROG Gaming Center on the ASUS ROG Strix **GL553VD**.
It sends the same firmware calls with the same values, so the fans behave exactly as they do in Gaming Center, without the 300 MB of bloat.

[![Release](https://img.shields.io/github/v/release/Mashrafi-Zaman/rog-fan-control?style=flat-square&color=e3002b)](https://github.com/Mashrafi-Zaman/rog-fan-control/releases/latest)
[![Downloads](https://img.shields.io/github/downloads/Mashrafi-Zaman/rog-fan-control/total?style=flat-square)](https://github.com/Mashrafi-Zaman/rog-fan-control/releases)
![Windows](https://img.shields.io/badge/Windows-10%20%7C%2011-0078D6?style=flat-square&logo=windows)
![Linux](https://img.shields.io/badge/Linux-GTK3-FCC624?style=flat-square&logo=linux&logoColor=black)
[![License: MIT](https://img.shields.io/badge/License-MIT-green?style=flat-square)](LICENSE)

[**⬇ Download**](https://github.com/Mashrafi-Zaman/rog-fan-control/releases/latest) · [Features](#features) · [Supported laptops](#supported-laptops) · [Install](#install) · [How it works](#how-it-works) · [FAQ](#troubleshooting)

<img src="docs/screenshot-linux.png" width="420" alt="ROG Fan Control on Linux">

</div>

---

## Why?

On 2017 ROG Strix laptops, ROG Gaming Center is the only tool that can raise the fan speed. Generic tools such as NBFC, SpeedFan, `asusctl` and `fancontrol` can't reach these fans. Gaming Center doesn't exist on Linux, and on Windows it's a heavy, elevated .NET app that is no longer maintained.

**ROG Fan Control** does the one thing people actually used Gaming Center for, the fan slider, in a ~50 KB native app on Windows and a small GTK app on Linux.

| | Auto (slider 0) | Max (slider 100) |
|---|---|---|
| GL553VD fan speed | up to ~4800 rpm (BIOS curve) | **~5400 rpm** |

## Features

- 🎚️ **Same slider as Gaming Center.** Same 0–100 % scale, same percent-to-firmware mapping (including .NET's round-half-to-even), a **MAX** zone in the last thumb-width of the track, and a 500 ms debounce.
- 🌀 **Live fan RPM.** Shows **MAX** when the firmware reports full speed, as Gaming Center does.
- 🔁 **Remembers your setting, like Gaming Center.** Closing the app keeps the fan where you left it. It's re-applied at sign-in, again 15 s later (the BIOS sometimes resets it), and after every resume from sleep, with no tray icon or startup app.
- 🪶 **Lightweight.**
  - Windows: one ~50 KB static Win32 exe, no .NET, no tray icon, nothing running in the background.
  - Linux: Python + GTK 3 and a tiny root helper.
- 🐧 **Works out of the box on Linux.** The installer handles apt, dnf, pacman and zypper, uses `asus-nb-wmi` debugfs, and falls back to `acpi_call` automatically under Secure Boot lockdown.
- 🔒 **Safe.** It writes only the register and values Gaming Center writes. 0 hands control back to the BIOS. The fans can never be slowed below the BIOS curve or stopped.
- ⌨️ **Keyboard friendly.**
  - ← / → : ±1 %
  - PgUp / PgDn : ±10 %
  - Home : Auto
  - End : Max

## Supported laptops

The app needs the ASUS ATK firmware device **`0x00110015`**, the *System Fan* slider that ROG Gaming Center's **Fan Boost** page uses. ASUS put it in the 2017 Kaby Lake ROG Strix line.

| Status | Models |
|---|---|
| ✅ **Tested** | **ROG Strix GL553VD** (i7-7700HQ, GTX 1050) on Windows 11 and Linux (CachyOS) |
| 🟢 **Same mainboard / BIOS family, expected to work** | FX553VD, GL553VE, FX553VE, ZX553VD, FX53VD / FX53VE (regional names of the GL553 / FX553 board) |
| 🟡 **Same generation and Gaming Center Fan Boost, likely to work** | GL753VD, GL753VE, FX753VD, FX753VE, ZX753VD (17″ GL753 / FX753 siblings) |
| 🟠 **Kaby Lake ROG with the Gaming Center fan-boost slider, may work** | GL702VM, GL702VMK, GL702VS, GL502VM, GL502VS, G752VS (Kaby Lake) |
| ❌ **Not supported** | 2018+ models (GL503, GL703, Scar/Hero) and any laptop that uses Armoury Crate's *fan modes* (thermal policy `0x00120075`). Use [`asusctl`](https://gitlab.com/asus-linux/asusctl) there. |

> [!TIP]
> **Check your laptop in 10 seconds (Linux):** after installing, run
> `sudo /usr/local/lib/rog-fan-control/rog-fan-helper probe` and look for `slider_supported=1`.
> On Windows, if the slider moves the fan in the app, you're supported.
>
> Got it working on a model not listed? Please [open an issue](https://github.com/Mashrafi-Zaman/rog-fan-control/issues) with your model and the `probe` output, and I'll add it to the table.

## Install

### 🪟 Windows 10 / 11

1. Download **`ROGFanControl-Setup-1.2.1.exe`** from [Releases](https://github.com/Mashrafi-Zaman/rog-fan-control/releases/latest) and run it.
2. Close or uninstall ROG Gaming Center, so the two apps don't fight over the fan.
3. Launch **ROG Fan Control** from the Start menu, set the slider and close it. The setting stays.

To keep the setting after a reboot or sleep, the installer adds a scheduled task named **ROG Fan Control**. At sign-in and on wake from sleep it runs `ROGFanControl.exe --apply` for about 15 seconds, re-applies your saved value and exits. It never shows a window, a tray icon or a Startup-apps entry. Uninstalling removes it.

On first run the app imports Gaming Center's `SystemFanOffset` setting from the registry.

You can also use the portable **`ROGFanControl.exe`**, which needs no install.

| Option | What it does |
|---|---|
| `--apply` | re-apply the saved setting and exit, with no window (what the scheduled task runs) |
| `--reset` | set the fan back to Auto and exit |

> Windows SmartScreen may warn because the exe isn't code-signed. Click **More info → Run anyway**, or build it yourself (see below).

### 🐧 Linux

Download **`rog-fan-control-linux-1.2.tar.gz`** from [Releases](https://github.com/Mashrafi-Zaman/rog-fan-control/releases/latest), then:

```sh
tar xzf rog-fan-control-linux-1.2.tar.gz
cd rog-fan-control
sudo ./install.sh
```

Open **ROG Fan Boost** from the app menu, or run `rog-fan-gui`.

- Works on Ubuntu, Debian, Mint, Pop!_OS, Fedora, Arch, CachyOS, Manjaro, EndeavourOS and openSUSE.
- The installer pulls in GTK 3 bindings, polkit and (if needed) `acpi_call`.
- It enables a `rog-fan-control` systemd service.
- It runs the firmware probe at the end.

**Command line:**

```sh
H=/usr/local/lib/rog-fan-control/rog-fan-helper
sudo $H probe      # firmware check
sudo $H set 100    # MAX
sudo $H set 60     # 60 %
sudo $H set 0      # back to BIOS auto
sudo $H get        # current state + rpm
```

**Uninstall:** `sudo ./uninstall.sh`. More detail is in [`linux/README.md`](linux/README.md).

## How it works

Gaming Center (`ROGGamingCenter.exe` → `AsusWin32API.dll`) talks to the ASUS ATK ACPI device. This project makes the same calls:

| Action | Firmware call |
|---|---|
| Slider 1–99 % | `DEVS(0x00110015, round_half_even(pct × SystemFanLimit / 100))`. `SystemFanLimit` is 50 by default. |
| Slider 100 % (Max) | `DEVS(0x00110015, 255)` |
| Slider 0 (Auto) | `DEVS(0x00110015, 0)`. The BIOS curve takes over. |
| Read fan speed | `DSTS(0x00110013) & 0xFFFF` × 100 rpm. A reading of 25500 means MAX. |

How each platform reaches the firmware:

- **Windows:** `DeviceIoControl(\\.\ATKACPI, 0x0022240C, …)` with the WMNB buffer `[method][argLen][args]`. `DEVS` = `0x53564544` and `DSTS` = `0x53545344`.
- **Linux:** the kernel's `asus-nb-wmi` debugfs files (`dev_id`, `ctrl_param`, `devs`, `dsts`). If those are locked down, it calls `\_SB.ATKD.WMNB` through `acpi_call`.

Gaming Center's slider is a custom `ROGGPUSliderBar`. Its value is `floor(x / (usable / 99))`, the last thumb-width snaps to 100, and 99 can't be reached with the mouse. Both apps copy this behavior pixel for pixel.

## Build from source

<details>
<summary><b>Windows</b> (cross-compile from Linux with MinGW-w64 + NSIS)</summary>

```sh
cd windows
x86_64-w64-mingw32-windres app.rc -O coff -o app.res.o
x86_64-w64-mingw32-gcc -O2 -municode -mwindows -static -s main.c app.res.o \
    -o ROGFanControl.exe -lgdi32 -luser32 -lshell32 -ladvapi32
makensis installer.nsi        # → ROGFanControl-Setup-1.2.1.exe
```
Native MSYS2/MinGW works the same way.
</details>

<details>
<summary><b>Linux</b></summary>

Nothing to compile. The app is Python 3 + PyGObject (GTK 3). Run `sudo ./install.sh` from the `linux/` folder.
</details>

## Repository layout

```
rog-fan-control/
├── windows/   main.c · app.rc · app.manifest · app.ico · installer.nsi · task.xml
├── linux/     rog-fan-gui · rog-fan-helper · install.sh · uninstall.sh · data/
└── docs/      screenshots
```

## Troubleshooting

<details>
<summary>The slider moves but the fan doesn't change</summary>

- Quit ROG Gaming Center or Armoury Crate. They re-write the same register.
- Give it a few seconds. The EC ramps the fan slowly.
- On Linux, check `systemctl status rog-fan-control` and `cat /run/rog-fan-control/status`.
</details>

<details>
<summary>Linux: <code>slider_supported=0</code> or "can't reach the ASUS firmware"</summary>

- `sudo modprobe asus-nb-wmi`, then check that `/sys/kernel/debug/asus-nb-wmi` exists.
- With Secure Boot lockdown, debugfs is blocked. The installer builds `acpi_call` instead, and on Ubuntu you may have to enroll the MOK key on reboot.
- Try `sudo rog-fan-helper raw 255` and listen. Some BIOSes accept the call without advertising it.

See [`linux/README.md`](linux/README.md#if-probe-fails) for the full list.
</details>

<details>
<summary>The fan doesn't reach the exact rpm I expected</summary>

Values from 1 to 99 % are scaled by `SystemFanLimit` (default 50), as in Gaming Center. Max always sends 255, which is the hardware maximum.
</details>

## Disclaimer

This is an unofficial project and isn't affiliated with or endorsed by ASUSTeK. "ASUS", "ROG" and "Republic of Gamers" are trademarks of ASUSTeK Computer Inc. No ASUS code or binaries are included. The project only reproduces the firmware calls, which it found by analysis. Use it at your own risk: it writes the same values the official software writes, but you are responsible for your hardware.

## License

[MIT](LICENSE) © 2026 Md. Mashrafi Zaman

<div align="center"><sub>If this saved your laptop from cooking, please give it a ⭐</sub></div>
