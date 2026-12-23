# WSM-Desktop 1.3.0

Download and run **WSM-Desktop-Setup-1.3.0.exe** over your WSM or WSM-Desktop installation: your macOS, Mac apps and settings are kept. Save your Mac documents and shut macOS down in WSM's settings first. Earlier versions of WSM-Desktop also offer this update in their settings.

The installer isn't code-signed, so Windows SmartScreen may warn about an unknown publisher. Compare the file with `SHA256SUMS-1.3.0.txt` before you run it.

This version brings in the work of [WSM 0.2.9](RELEASE-0.2.9.md).

## Setup

- Setup gets past the language picker of macOS Recovery, where it stopped at 42 %.
- When macOS falls back into Recovery during the installation (58 to 63 %), setup starts it again on the same disk without another download.
- When Smart App Control, a Group Policy or Microsoft Defender blocks one of WSM's programs, setup says which.
- A runtime whose `vm.toml` is missing no longer stops setup at 2 %. Its files are kept in a folder of their own.
- A drive with exFAT or FAT32 is refused before anything is downloaded.

## App windows and keyboard

- Windows can be resized from every edge and corner, and dragged by the top of their title bar.
- The menu bar shown above an app window is as wide as the window, and its menus are no longer cut off.
- Windows input methods such as Microsoft Pinyin reach macOS, and punctuation keys are right on layouts such as Turkish Q.

## Also new

- One main log, `logs\wsm.log`, with this PC's details and every setup stage, warning and error. Each log keeps its previous run.
- With macOS 27 built next to macOS 26, **Settings > macOS** switches between them and copies the apps of macOS 26 into 27.
- Smaller Mac screen sizes, from 1280 × 720.
- WSM starts when another program uses port 17421.
- WSM's window and setup in Turkish, the 13th language.

## Different from WSM 0.2.9

- Its **Mac mode** isn't included: this edition has its own full desktop (**Settings > Display**). If Mac mode was on, macOS starts as the full desktop in a window.
- Corners of app windows drawn by the graphics card stay circular.

## Known limits

- Tested on one Windows 11 x64 PC with macOS 26. A new installation of macOS and everything about macOS 27 were not tried with this version.
- macOS may occasionally start again instead of powering off when it is shut down. WSM then powers it off itself.

The known limits of [1.2.0](RELEASE-1.2.0.md#known-limits) still apply. QEMU, reims-ctl, reims-util and the GPU kexts are still the unmodified binaries of WSM 0.2.7, the same files as in 1.1.0. Their sources and patches are named in `licenses\qemu-patches` of the installation.

To go back, run the installer of [1.2.0](https://github.com/thirawat27/WSM-Desktop/releases/tag/v1.2.0) over this version.
