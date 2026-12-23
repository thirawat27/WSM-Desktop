<p align="center"><img src="assets/branding/wsm-icon.png" width="128" alt="WSM-Desktop icon"></p>
<h1 align="center">WSM-Desktop</h1>
<p align="center"><strong>The whole of macOS, running on Windows.</strong></p>
<p align="center"><img src="assets/branding/release-badge.svg" alt="Release 1.3.0"> <img src="assets/branding/platform-badge.svg" alt="Windows x64 and Windows on ARM64"> <img src="assets/branding/runtime-badge.svg" alt="macOS Tahoe"></p>
<p align="center"><a href="README.th.md">ภาษาไทย</a> · <a href="https://github.com/thirawat27/WSM-Desktop/releases/latest">Download</a> · <a href="docs/GUIDE.md">Guide</a> · <a href="docs/TROUBLESHOOTING.md">Troubleshooting</a></p>

WSM-Desktop runs the complete macOS on your PC, not just its apps: the desktop, Dock, menu bar, Finder, System Settings and Terminal, with files and settings that stay. It is a real macOS in a virtual machine, drawn by your graphics card.

Use it in one of two ways, and switch in **Settings > Display**:

- **Full desktop**: the whole system in one window or full screen, as on a Mac.
- **App windows**: the same macOS, with each app in a Windows window of its own, with a taskbar button and a Start menu entry.

It is an independent edition of [WSM by mxhm11cr](https://github.com/mxhm11cr/WSM), based on 0.2.9. [What differs](docs/DESKTOP-EDITION.md).

> [!NOTE]
> WSM-Desktop is still in development. Keep copies of documents you can't lose. Apple's licence allows macOS on Apple computers only: read it before you use WSM.

## What you can do

| You want to | Do this |
|---|---|
| Install a Mac app | Drop its `.dmg`, `.pkg` or `.app` on the WSM window, or double-click it in File Explorer |
| Open a Mac app | Click it in WSM, or find it in the Start menu |
| See the whole Mac | Click **Mac desktop** in the bar at the bottom |
| Open a Windows file in a Mac app | Look under **Windows** in Finder; your Desktop, Documents and Downloads are in the sidebar |
| Use the PC's camera in a Mac app | **Devices > Connect**, next to the camera |
| Give a USB device to macOS | **Devices > Connect**; most devices need [UsbDk](docs/DEVICES.md#usb-devices) |
| Find out why a Mac app is offline | **Network**, then **Repair connection** |
| Give Windows its memory back | **Pause** in the bar, or **Settings > macOS > Free memory when idle** |

The [guide](docs/GUIDE.md) has step-by-step examples.

## What you need

| | Minimum | Comfortable |
|---|---|---|
| Windows | 10 (21H2) or 11, Intel or AMD | 11 |
| Memory | 6 GB | 16 GB; 24 GB for the full desktop |
| Free space | About 60 GB during setup, 20 GB after | 100 GB on an SSD |
| Graphics | Any; without Vulkan 1.3, macOS runs unaccelerated | A GPU with a Vulkan 1.3 driver |

Turn on virtualization in the BIOS/UEFI and **Windows Hypervisor Platform** in *Turn Windows features on or off*. Windows 11 on ARM64 works too, but emulates the processor in software and is several times slower.

## Install

1. Download `WSM-Desktop-Setup-<version>.exe` from [Releases](https://github.com/thirawat27/WSM-Desktop/releases/latest) and run it. It isn't code-signed, so SmartScreen may ask: compare the file with the published checksum first.
   ```powershell
   Get-FileHash .\WSM-Desktop-Setup-1.3.0.exe -Algorithm SHA256
   ```
2. Open WSM and follow the three steps. WSM downloads macOS from Apple; allow 40 to 60 minutes on an SSD.
3. Drop a Mac app on the window.

Already have WSM or WSM-Desktop? Run the installer over it. macOS, your apps and your settings stay. Nothing of macOS is included in the download.

## Documentation

| | |
|---|---|
| [Guide](docs/GUIDE.md) | Daily use, settings, examples |
| [Devices](docs/DEVICES.md) | Cameras, USB devices, iPhone and iPad |
| [Network](docs/NETWORK.md) | Internet, Windows drives, reaching servers on the PC, downloads |
| [Troubleshooting](docs/TROUBLESHOOTING.md) | What to do when something doesn't work |
| [API](docs/API.md) | Control WSM from scripts |
| [Performance](docs/PERFORMANCE.md) | Measurements, and how to make it faster |
| [Development](docs/DEVELOPMENT.md) | Source layout, building, tests, releases |
| [Edition differences](docs/DESKTOP-EDITION.md) | Compared with the original WSM |
| Release notes | [1.3.0](docs/RELEASE-1.3.0.md), [1.2.0](docs/RELEASE-1.2.0.md), [1.1.0](docs/RELEASE-1.1.0.md), [1.0.1](docs/RELEASE-1.0.1.md), [1.0.0](docs/RELEASE-1.0.0.md), [WSM 0.2.9](docs/RELEASE-0.2.9.md), [WSM 0.2.8](docs/RELEASE-0.2.8.md), [WSM 0.2.7](docs/RELEASE-0.2.7.md) |

## See it running

Videos and pictures from the original project. The apps look the same here; the WSM window itself has changed since.

[iOS Simulator](docs/media/ios.mp4) · [Xcode](docs/media/xcode.mp4) · [GarageBand](docs/media/garage.mp4) · [Safari](assets/videos/safari.mp4)

![GarageBand in its own window on the Windows desktop](docs/media/s3.png)

## What doesn't work

- Apps built only for Apple silicon: the virtual Mac has an Intel processor.
- AirDrop and iPhone Mirroring. iMessage and other services tied to real Apple hardware may refuse to sign in.
- `.exe`, `.apk` and `.ipa` files.
- macOS updates: they are off, because an update can leave the virtual Mac unable to start.

## Licence and credits

WSM is the work of [mxhm11cr](https://github.com/mxhm11cr/WSM) and its contributors. WSM-Desktop changes it under the same [Apache-2.0](LICENSE) licence; see [NOTICE](NOTICE). Components of others keep their own licences: [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md). It builds on QEMU, reims-vgpu, OpenCore and EDK2.

Not affiliated with Apple or Microsoft. macOS and Finder are trademarks of Apple Inc., Windows of Microsoft Corporation.
