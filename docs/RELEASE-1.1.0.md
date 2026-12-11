# WSM-Desktop 1.1.0

Download and run **WSM-Desktop-Setup-1.1.0.exe** over your WSM or WSM-Desktop installation: your macOS, Mac apps and settings are kept. Save your Mac documents and shut macOS down in WSM's settings first. WSM-Desktop 1.0.0 and 1.0.1 also offer this update in their settings.

The installer isn't code-signed, so Windows SmartScreen may warn about an unknown publisher. Compare the file with `SHA256SUMS-1.1.0.txt` before you run it.

## New

- **Cameras of Windows in Mac apps**, without a driver. 1080p at 29 pictures a second on the test PC.
- **Network page**: shows why macOS is offline and repairs it.
- **New look**: floating glass panels, icons and a new logo.
- **Microphone of Windows in Mac apps**, switched on in **Devices**. Recordings were silent before.
- **Copy files and pictures** between Windows and macOS, not only text.
- **Open a port of macOS** to this PC or your network, in **Network**.
- Setup downloads from Apple over eight connections at once.
- Network drives with a letter appear in macOS with the other Windows drives.

## App windows

- **The graphics card cuts the app windows out of the Mac screen now**, not the processor. On the test PC an animation runs at about 60 pictures a second, and WSM itself uses about a tenth of one core. This needs Windows 11 and GPU acceleration; otherwise the old way is used.
- **No more pictures of other apps left behind in a window.** A window now only shows what is known to be its own. In three test runs with other apps opening, closing and changing places, about 3,200 pictures each, none had a part or the shadow of another app. Tried the same way, also without one: Safari, Chrome, Finder, Notes, Calendar, Photos, Music, Maps, Terminal, TextEdit, Calculator, System Settings and GitHub Desktop. The old way passed with six of them.
- macOS now tells WSM which window a sheet, menu or bubble belongs to; WSM guessed it from their size before. Chrome's "Restore pages?" no longer has a taskbar button of its own.
- One pointer instead of two: Windows shows it in the shape macOS asks for, and the Mac one no longer trails behind.
- Each window keeps its own place. Moving one window no longer moves where the app's others go.
- A window that is too large for the monitor is made to fit when it opens.
- Resizing a window that is behind another one resizes the right window.

## More reliable

- After switching from the full desktop to app windows, WSM learned of new Mac windows only every four seconds, until macOS was started again. It is now told at once.
- Copying in some Windows programs no longer fails while WSM looks at the clipboard.
- A USB drive that Windows or WSM runs from can't be given to macOS.
- Connected devices come back after macOS restarts or the device is plugged in again.
- The internet works at once after a pause, and the clock is set.
- Windows drives are connected before macOS' clean-up, which can take two minutes.
- The WSM window stays responsive while macOS shuts down or a file dialog is open.
- Web sites can no longer send commands to WSM through the browser.

## Known limits

- App windows show the Mac screen 25 to 45 ms late. WSM needs that time to learn whether another window opened over them.
- Where another Mac window lies over a window, and up to 80 points around it (its shadow), the window below keeps its older picture until it is uncovered.
- macOS lets the colours of Mac windows further back shine through sidebars and some backgrounds. **Reduce transparency** in macOS turns that off ([Troubleshooting](TROUBLESHOOTING.md#app-windows)).
- Network drives were tested with a simulated server that stops answering, not with a real NAS. Handing over USB devices through UsbDk wasn't tested.
- Tested on one Windows 11 x64 PC with macOS 26.

## Bundled components

QEMU, reims-ctl, reims-util and the GPU kexts are still the unmodified binaries of WSM 0.2.7. Their licenses are in the `licenses` folder of the installation and in [THIRD_PARTY_NOTICES.md](../THIRD_PARTY_NOTICES.md). macOS isn't included: setup downloads it from Apple.
