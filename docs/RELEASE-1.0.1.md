# WSM-Desktop 1.0.1

Download and run **WSM-Desktop-Setup-1.0.1.exe** over your WSM or WSM-Desktop installation: your macOS runtime, Mac apps and settings are kept. Save your Mac documents and shut macOS down in WSM's settings first. WSM-Desktop 1.0.0 also offers this update in its settings.

## Fixed

- macOS now gets the time zone of Windows when it connects. It stayed on US Pacific time before, so its clock was hours off in other countries. A zone you choose in macOS stays until Windows' own zone changes.

Everything else is as in [1.0.0](RELEASE-1.0.0.md), including its known limits. The installer isn't code-signed, so Windows SmartScreen may warn about an unknown publisher; `SHA256SUMS-1.0.1.txt` has the checksums.

`WsmManager.exe`, QEMU, reims-ctl, reims-util and the GPU kexts are still the unmodified binaries of WSM 0.2.7.
