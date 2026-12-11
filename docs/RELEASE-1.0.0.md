# WSM-Desktop 1.0.0

The first release of WSM-Desktop, an independent edition of [WSM](https://github.com/mxhm11cr/WSM) by mxhm11cr, based on WSM 0.2.7. Version numbers are this edition's own and don't follow the original's.

Download and run **WSM-Desktop-Setup-1.0.0.exe**. It installs on a PC without WSM, or over an existing WSM: your macOS runtime, Mac apps and settings are kept. Save your Mac documents and shut macOS down in WSM's settings first. WSM and WSM-Desktop can't be installed side by side; running the original's installer later replaces this edition's program files in the same way.

The installer isn't code-signed, so Windows SmartScreen may warn about an unknown publisher. Compare the file with `SHA256SUMS-1.0.0.txt` before you run it:

```powershell
Get-FileHash .\WSM-Desktop-Setup-1.0.0.exe
```

## New

- **Full macOS desktop**: the Dock, menu bar, Finder and widgets in one window or full screen, as in a regular virtual machine. Choose it in **Settings > How to use macOS**; the original app windows are still there and remain the default.
- The mouse and keyboard move freely between the desktop and Windows. Ctrl is Command inside it, so Ctrl+C and Ctrl+V work as usual.
- More Mac screen sizes, including this PC's own.
- Updates come from this repository's releases.

## Improved

- Background analysis that kept every core busy for the first minute after each start stays off in the full desktop.
- Installers reach macOS about 1.3 times as fast (300 MB file, one PC).
- The window reporter inside macOS no longer grows by about 200 MB an hour.
- When Windows shuts down while macOS is still starting, WSM closes the virtual machine in order.

## Known limits

- Apps built only for Apple silicon don't run: the virtual Mac is an Intel one.
- The full desktop needs GPU acceleration. Its close button is off on purpose, because closing that window cuts the virtual Mac's power; ending it from Task Manager does too.
- macOS updates stay off in both modes.
- Tested on one Windows 11 x64 PC with macOS 26. Setting macOS up from nothing uses the original's unchanged steps and wasn't repeated for this release.

See [what differs from WSM](DESKTOP-EDITION.md) for details.

## Bundled components

`WsmManager.exe`, QEMU, reims-ctl, reims-util and the GPU kexts are the unmodified binaries of WSM 0.2.7. Their licenses, and the QEMU baseline revision and patches, are in the `licenses` folder of the installation and in [THIRD_PARTY_NOTICES.md](../THIRD_PARTY_NOTICES.md). macOS isn't included: setup downloads it from Apple.
