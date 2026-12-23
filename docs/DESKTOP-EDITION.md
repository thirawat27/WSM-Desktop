# WSM-Desktop: what differs from WSM

WSM-Desktop is an independent edition of [WSM](https://github.com/mxhm11cr/WSM) by mxhm11cr, based on 0.2.9 and under the same Apache-2.0 license. It isn't made or supported by the original project: don't report its problems there.

## Two ways to use macOS

Both run the same complete macOS. The full desktop shows all of it; app windows show only the apps and hide the rest.

Choose in **Settings > Display > How macOS is shown**. macOS restarts when the mode changes; apps and files stay.

| | Original: app windows | Full desktop (in a window, or full screen) |
|---|---|---|
| What you see | Each Mac app in its own Windows window | All of macOS: Dock, menu bar, Finder, desktop, widgets |
| Picture | Cropped per app and streamed | Drawn by the GPU device in its own window |
| Screen size | Settings > Mac screen | Follows the window |
| macOS services WSM switches off | Off, as in WSM | On, except usage analytics, background analysis (Apple Intelligence, suggestions, recognising faces and objects in photos) and macOS updates |
| Memory | Your setting | 5 GB (the default) becomes 8 GB on PCs with 24 GB or more; undone when you go back |
| Pause when idle | As in WSM | Never |

**Mac desktop** in the library window and **Open Mac desktop** in the tray menu open the desktop, or bring it to the front. The mouse and keyboard move freely between it and Windows. **Ctrl** is Command, so Ctrl+C and Ctrl+V work as usual. The full desktop needs GPU acceleration.

The desktop window's close button is off on purpose: closing that window cuts the virtual Mac's power. Shut macOS down from its Apple menu, or with **Shut down** in WSM's settings.

Spotlight starts indexing files the second time macOS starts in the full desktop.

macOS updates stay off in both modes: an update replaces the system under WSM's boot loader and GPU driver and can leave it unable to start.

Switching back to app windows applies WSM's own macOS settings again, so changes made to the Dock, hot corners or wallpaper in the full desktop are not kept.

## New in the next version

| Area | Change |
|---|---|
| Picture of app windows | Cut out by the graphics card, with nothing of other apps in it ([Performance](PERFORMANCE.md)) |
| App windows | macOS itself tells which window a sheet, menu or bubble belongs to. Bubbles no longer get a taskbar button, and each window keeps its own place |
| Cameras | Windows cameras work in Mac apps without a driver ([Devices](DEVICES.md)) |
| Microphone | Mac apps can record from the microphone of Windows ([Devices](DEVICES.md#microphone-and-speakers)) |
| Devices | Connected devices come back after a restart |
| Clipboard | Files and pictures as well as text, in both directions |
| Network | A page that checks and repairs the connection, ports of macOS opened to Windows, network drives in Finder ([Network](NETWORK.md)) |
| Setup | Several connections at once for Apple's downloads |
| WSM window | New design, icons and logo |
| Safety | Web sites can't control WSM through the browser |
| From WSM 0.2.9 | Setup gets past Recovery's language picker, starts again when macOS falls back into Recovery, and says when Windows blocks WSM; switching between macOS 27 and 26; one main log; Turkish; windows resized from every edge; Windows input methods and punctuation on other keyboard layouts ([all changes](RELEASE-0.2.9.md)) |
| From WSM 0.2.8 | Interface in 12 languages, opening a macOS runtime made before, sideways scrolling, menus without a see-through edge, Windows follow the order macOS gives them, macOS is shut down before a failing GPU driver uses up the memory ([all changes](RELEASE-0.2.8.md)) |

## Other changes

- Installers are fetched by macOS from WSM's share of the Windows drives, which is faster than the encrypted copy. That copy remains the fallback, and is used when the share is off.
- When Windows shuts down while macOS is still starting, WSM now closes the virtual machine in order. Before, Windows ended it, as in a crash.
- The window reporter inside macOS no longer grows by about 200 MB an hour ([#219](https://github.com/mxhm11cr/WSM/issues/219) in the original).
- macOS gets the time zone of Windows when it connects, instead of staying on US Pacific time. A zone you choose in macOS stays until Windows' own zone changes.
- More Mac screen sizes, including this PC's own.
- Updates come from this repository's releases, so the original's installer doesn't replace this edition.

## Not taken from WSM 0.2.9

- **Mac mode**: this edition has its own full desktop, described above. A PC where Mac mode was on starts with the full desktop in a window.
- In app windows drawn by the GPU, corners stay circular instead of following macOS's continuous curve.

## Still not possible

- Apps built only for Apple silicon: the virtual Mac is an Intel one.
- `.exe`, `.apk` and `.ipa` files.

## Installing over WSM

The installer updates an existing WSM in place and keeps its macOS runtime, apps and settings. The two can't be installed side by side.

Building, releases and merging from the original: [Development](DEVELOPMENT.md).
