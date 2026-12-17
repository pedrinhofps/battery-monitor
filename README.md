<p align="center"><a href="README.md">English</a> · <a href="README.pt-BR.md">Português brasileiro</a></p>

<p align="center"><img src="packaging/battery-monitor.svg" width="80" alt="Battery Monitor"></p>
<h1 align="center">Battery Monitor</h1>
<p align="center"><strong>Your peripherals. Their batteries. One place.</strong><br>
Track wireless and Bluetooth peripherals on Linux from the desktop, a KDE Plasma panel or a Taurilanzi key.</p>

<p align="center">
<a href="https://github.com/pedrinhofps/battery-monitor/releases/tag/v1.2.0"><img src="docs/assets/version.svg" alt="Desktop 1.2.0"></a>
<a href="https://github.com/pedrinhofps/battery-monitor/releases/tag/taurilanzi-v1.0.0"><img src="docs/assets/plugin.svg" alt="Plugin 1.0.0"></a>
<a href="LICENSE"><img src="docs/assets/license.svg" alt="MIT"></a>
</p>

<p align="center">
<img src="docs/assets/screenshots/en-dark.png" alt="Dark theme with two wireless devices" width="65%">
<img src="docs/assets/screenshots/solid-wide-3.png" alt="Battery Dashboard" width="31%"><br>
<img src="docs/assets/screenshots/direct.png" alt="Plasma inline" width="172"> &nbsp; <img src="docs/assets/screenshots/compact.png" alt="Compact mode" width="58">
</p>

<p align="center"><em>Real interfaces with simulated readings. The plugin inspector is in Brazilian Portuguese.</em></p>

**[Download desktop and Plasma](https://github.com/pedrinhofps/battery-monitor/releases/tag/v1.2.0)** · **[Download plugin](https://github.com/pedrinhofps/battery-monitor/releases/tag/taurilanzi-v1.0.0)** · [Device list](docs/DEVICE_COMPATIBILITY.md) · [Changes](CHANGELOG.md)

## Desktop and notifications

See which devices need a charge, set a low-battery alert for each one and keep monitoring after the window closes. A missing reading stays distinct from 0%. When a receiver times out, you can retain its last reading and see when it went stale.

<img src="docs/assets/screenshots/en-light.png" alt="Light theme" width="53%"> <img src="docs/assets/screenshots/en-group.png" alt="AirPods with separate left, right and case levels" width="45%">

## Device compatibility

| Device or source | Evidence | What to expect |
|---|---|---|
| MCHOSE V9 Pro 2 | Physical | Wireless level and sleep verified. Charging remains unverified. |
| ATK Ghost Extreme+ | Physical · experimental | USB and 2.4 GHz. Wireless timeouts can span several polls. |
| BlueZ · UPower · Linux | Simulated | Requires a numeric level exposed by a running service or driver. |
| AirPods Pro 3 | Simulated · experimental | One Linux level, or separate components with connected BlueZ and optional podsd. |
| ATK/VXE, HyperX, Arctis, Corsair, HID++, Keychron, Lemokey, OpenRazer | Selected profiles · experimental | Simulated coverage only. Exact IDs, revisions, drivers and optional services matter. |

Charging is hidden for the two physically tested models. Native access to `373b:1216` is blocked. Check the [compatibility matrix](docs/DEVICE_COMPATIBILITY.md) and [protocol references](docs/COMPATIBILITY_REVIEW.md).

## Installation

On a compatible Arch-based x86-64 system, download the two packages and SHA256SUMS from [v1.2.0](https://github.com/pedrinhofps/battery-monitor/releases/tag/v1.2.0). Run these commands in the download directory. Stop if verification fails.

```sh
sha256sum -c SHA256SUMS
sudo pacman -U ./battery-monitor-1.2.0-1-x86_64.pkg.tar.zst ./battery-monitor-plasma-1.2.0-1-x86_64.pkg.tar.zst
```

The second package is optional. Upgrade both together if you use Plasma. The base package adds login startup and three scoped udev rules. Tested on CachyOS with Qt 6.12.1. The AppImage is withheld pending redistribution work. [Updates, removal and troubleshooting](docs/DISTRIBUTION.md)

## Getting started

1. Open Battery Monitor as your regular user. Start monitoring if the service is offline.
2. In **Settings → Customize devices**, rename or reorder devices and choose icons. Press Enter to save a name or color.
3. Choose alerts under **Notifications**. Closing the window normally leaves the service running. Stopping it affects all clients.

## KDE Plasma 6

In panel edit mode, choose **Add Widgets → Battery Monitor**. Right-click to select devices, order, spacing and inline or compact display. Click the compact icon to see the full list. The widget follows desktop icon choices and needs the session service.

<img src="docs/assets/screenshots/popup.png" alt="Expanded Plasma popup" width="414">

## Taurilanzi plugin

Check the ZIP checksum, then import the whole ZIP through the compatible Taurilanzi fork’s manual installer. **Device Battery** shows one selection. **Battery Dashboard** fits up to three on a Wide Key. A group keeps left, right and case readings separate.

<img src="docs/assets/screenshots/solid-device.png" alt="Device Battery" width="21%"> <img src="docs/assets/screenshots/components.png" alt="Battery Dashboard · AirPods" width="49%">

D200 and D200X are manifest targets. Physical LCD output and profile persistence remain unverified for 1.0.0. [Installation and customization guide](plugins/taurilanzi/README.md)

<details>
<summary>Property Inspector, icon settings and color picker</summary>

<img src="docs/assets/screenshots/inspector-w.png" alt="Wide Key" width="32%"> <img src="docs/assets/screenshots/inspector-a.png" alt="Icon settings" width="32%"> <img src="docs/assets/screenshots/picker.png" alt="Color picker" width="32%">

</details>

## Icon collections

| Outline | Solid |
|:---:|:---:|
| <img src="docs/assets/screenshots/wide-3.png" alt="Outline" width="390"> | <img src="docs/assets/screenshots/solid-wide-3.png" alt="Solid" width="390"> |

Switch between thin outlines and eight filled shapes. Adjust tint, opacity and size for each device. Switching back to Outline restores your imported image.

<details>
<summary>Desktop customization</summary>

<img src="docs/assets/screenshots/en-preferences.png" alt="Customize devices" width="640">

</details>

## Performance and architecture

A Qt-free C++20 core schedules selected native devices every 10 seconds with up to four workers. One session service shares readings over D-Bus. The plugin reuses that feed and skips identical frames.

| Measurement | CPU | PSS | RSS |
|---|---:|---:|---:|
| Service 1.1.0 · two receivers, window closed, 60 s | 0.300% | 4,007 KiB | 18,712 KiB |
| Plugin 1.0.0 · simulated idle Wide × 3, 300 s | 0.00025% | 10,968 KiB | 47,916 KiB |

PSS apportions shared pages. RSS counts them in full. The service missed its 0.1% CPU target. Plasma retained memory across repeated widget cycles, with part of the growth also seen in a blank control. These samples do not measure energy use. M17.5 passed 114/114 automated checks across five profiles.

[Measurements](docs/PERFORMANCE.md) · [Architecture](docs/ARCHITECTURE.md) · [D-Bus API](docs/DBUS.md)

## Build from source

Use C++20, CMake 3.22+, Ninja, pkg-config, HIDAPI hidraw 0.15, Qt 6 Core, D-Bus, Quick, Quick Controls 2, SVG and Linguist Tools. For the core alone add `-DBUILD_DBUS_SERVICE=OFF -DBUILD_DESKTOP=OFF`.

```sh
cmake -S . -B build/release -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/release
ctest --test-dir build/release --output-on-failure
```

For a hardware-free preview run `./tools/run-demo.sh generic --language en`. For live monitoring run `./build/release/battery-monitor-service` and `./build/release/battery-monitor` in separate terminals.

## Contributing and reporting issues

[Open an issue](https://github.com/pedrinhofps/battery-monitor/issues/new/choose) · [Contributing](CONTRIBUTING.md) · [Security](SECURITY.md)

Remove credentials, serial numbers, Bluetooth addresses and personal paths before sharing evidence.

## License and acknowledgements

Original work is available under the [MIT](LICENSE). Thanks to the mchosectl and atk-control contributors for their protocol research. [Attributions and library terms](THIRD_PARTY_NOTICES.md)
