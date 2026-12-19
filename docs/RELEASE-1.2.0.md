# WSM-Desktop 1.2.0

Download and run **WSM-Desktop-Setup-1.2.0.exe** over your WSM or WSM-Desktop installation: your macOS, Mac apps and settings are kept. Save your Mac documents and shut macOS down in WSM's settings first. Earlier versions of WSM-Desktop also offer this update in their settings.

The installer isn't code-signed, so Windows SmartScreen may warn about an unknown publisher. Compare the file with `SHA256SUMS-1.2.0.txt` before you run it.

## From WSM 0.2.8

The programs now include the work of [WSM 0.2.8](RELEASE-0.2.8.md), among it:

- WSM's window and setup in 12 languages.
- A macOS runtime made before can be opened.
- Windows follow the order macOS gives them, menus are cut to their panel, and touchpads scroll sideways.
- Fixes for stuck setups and crashes at the start, and safer saving and renaming of files on the Windows drives.

Its new QEMU, GPU drivers and the macOS 27 improvements that need them are **not** included: this package still has the ones of WSM 0.2.7.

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

The known limits of [1.1.0](RELEASE-1.1.0.md#known-limits) still apply. QEMU, reims-ctl, reims-util and the GPU kexts are still the unmodified binaries of WSM 0.2.7, the same files as in 1.1.0. Their sources and patches are named in `licenses\qemu-patches` of the installation.
