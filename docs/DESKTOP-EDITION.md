# WSM-Desktop: what differs from WSM

WSM-Desktop is an independent edition of [WSM](https://github.com/mxhm11cr/WSM) by mxhm11cr, based on 0.2.7 and under the same Apache-2.0 license. It isn't made or supported by the original project: report problems with this edition here, not there.

## Two ways to use macOS

Choose in **Settings > How to use macOS**. macOS restarts when the mode changes; apps and files stay.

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

## Other changes

- Installers are fetched by macOS from WSM's share of the Windows drives, which is faster than the encrypted copy. That copy remains the fallback, and is used when the share is off.
- When Windows shuts down while macOS is still starting, WSM now closes the virtual machine in order. Before, Windows ended it, as in a crash.
- The window reporter inside macOS no longer grows by about 200 MB an hour ([#219](https://github.com/mxhm11cr/WSM/issues/219) in the original).
- macOS gets the time zone of Windows when it connects, instead of staying on US Pacific time. A zone you choose in macOS stays until Windows' own zone changes.
- More Mac screen sizes, including this PC's own.
- Updates come from this repository's releases, so the original's installer doesn't replace this edition.

## Still not possible

- Apps built only for Apple silicon: the virtual Mac is an Intel one.
- `.exe`, `.apk` and `.ipa` files.

## Installing over WSM

The installer updates an existing WSM in place and keeps its macOS runtime, apps and settings. The two can't be installed side by side.

## Following the original project

```
git fetch upstream
git merge upstream/main
```

Most of this edition is in `src/wsm-runtime/include/wsm/desktop_mode.hpp`, the `--desktop` part of `src/wsm-guest/agent/wsm-trim.sh`, and the code that uses them, to keep such merges small. After a merge, check that `kLatestPath` in `updater.cpp` still names this repository, and that `version.hpp` still has this edition's version.

## Making a release

`packaging/build-release.ps1 -BinDir <built programs> -RuntimeRoot <an installed WSM>` stages the files in `dist`, and Inno Setup 6 makes the installer from them with `packaging/wsm-setup.iss`. The updater looks for `WSM-Desktop-Setup-<version>.exe` in the newest release.
