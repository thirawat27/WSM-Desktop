# WSM-Desktop, next version

Not released yet.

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

- macOS now tells WSM which window a sheet, menu or bubble belongs to; WSM guessed it from their size before. Chrome's "Restore pages?" no longer has a taskbar button of its own.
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

- When another app's window opens over a Mac window, its picture can stay behind in the covered window until that one comes to the front. Being worked on.
- A Mac window covered by another one inside macOS has no new picture until it comes to the front.
- Network drives were tested with a simulated server that stops answering, not with a real NAS. Handing over USB devices through UsbDk wasn't tested.
- Tested on one Windows 11 x64 PC with macOS 26.
