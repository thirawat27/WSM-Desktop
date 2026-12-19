# WSM-Desktop 1.1.1

Download and run **WSM-Desktop-Setup-1.1.1.exe** over your WSM or WSM-Desktop installation: your macOS, Mac apps and settings are kept. Save your Mac documents and shut macOS down in WSM's settings first. Earlier versions of WSM-Desktop also offer this update in their settings.

The installer isn't code-signed, so Windows SmartScreen may warn about an unknown publisher. Compare the file with `SHA256SUMS-1.1.1.txt` before you run it.

## Lighter

WSM's background service needs less of the processor. Measured beside a real macOS 26, the old and the new one in turn ([all numbers](PERFORMANCE.md#what-was-tried-to-make-wsm-lighter)):

- The full desktop in one window: about 70 % less.
- App windows from the graphics card: about 35 % less, at the same 60 pictures a second.
- App windows without GPU acceleration: about 45 % less.

macOS itself, which does most of the work, needs as much as before.

## Fixed

- WSM no longer ends when macOS sends a damaged list of its windows. Only the damaged entry is left out.
- WSM no longer ends when the files of macOS can't be read for a moment. It tries again and writes the reason to `logs\runtime.log`.
- Each Mac window left its icons behind when it closed. After some 1,600 windows Windows would have given WSM no more.

## Known limits

- A Mac window that lies beyond the right edge of the Mac screen isn't brought back, so only a strip of it shows.
- Tested on one Windows 11 x64 PC with macOS 26.

Everything else is as in [1.1.0](RELEASE-1.1.0.md), including its known limits. QEMU, reims-ctl, reims-util and the GPU kexts are still the unmodified binaries of WSM 0.2.7.
