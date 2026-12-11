# Guide

How to use macOS in WSM-Desktop: the whole system, or its apps in Windows windows. For problems, see [Troubleshooting](TROUBLESHOOTING.md).

## Set up macOS

1. Open WSM and select **Get started**. The next page shows the download, the space needed and your drive.
2. Choose where macOS goes. An SSD makes setup and every later start much faster. **Use an installer I already have** takes a `macOS-…-offline-installer.img` that WSM downloaded before, on this PC or another one.
3. Select **Install**. Setup takes about 40 to 60 minutes on an SSD. You can use the PC meanwhile; keep it on and online.

If setup is interrupted, open WSM again. It continues with what is already done.

## Use the whole of macOS

1. Select **Mac desktop** at the bottom of the WSM window. macOS restarts the first time, because the mode changes.
2. Work in it as on a Mac: Dock, Spotlight, Finder, System Settings, Terminal.
3. For full screen, choose **Full desktop, full screen** in **Settings > Display > How macOS is shown**.

**Example: set up a development Mac.** Open the Mac desktop, start Terminal from Spotlight and run `xcode-select --install`. What you install stays, also when you go back to app windows.

The mouse and keyboard move freely between macOS and Windows. Shut macOS down from its Apple menu; the window's close button is off, because closing it would cut the power. The full desktop needs GPU acceleration. [More about both ways](DESKTOP-EDITION.md#two-ways-to-use-macos).

## Install a Mac app

Drop a `.dmg`, `.pkg` or `.app` on the WSM window, or double-click the file in File Explorer.

**Example: install Firefox.** Download the Mac version of Firefox in your Windows browser. Drop `Firefox.dmg` on the WSM window. When it's done, Firefox is in the library and in the Start menu.

Apps that come with macOS are under **System Apps**. Add one to your library to give it a shortcut of its own.

## Work with app windows

| To | Do this |
|---|---|
| Resize | Drag an edge, as with any Windows window |
| Use the app's menus | Move the pointer to the top of its window |
| Go full screen | Green button, F11 or Alt+Enter; Esc goes back |
| Copy and paste | Ctrl+C and Ctrl+V, in both directions: text, pictures and files |
| Open a file | Drop it on the app's window |
| Make everything bigger or smaller | **Settings > General > Mac app size** |

Ctrl is Command in Mac apps, so the shortcuts you know keep working. A new window that is larger than your screen at the current app size is made to fit once; a size you choose later is kept.

## Use the full Mac desktop

**Settings > Display > How macOS is shown** has three choices:

- **Original: app windows**
- **Full desktop in a window**
- **Full desktop, full screen**

macOS restarts when you change between app windows and the full desktop. Apps and files stay. The full desktop needs GPU acceleration.

Shut the desktop down from its Apple menu or with **Shut down** in WSM. Its close button is off on purpose: closing that window would cut the virtual Mac's power.

## Share files with Windows

**Copy and paste.** Copy files in File Explorer and paste them in Finder, or the other way round. Into macOS up to 100 MB at a time, into Windows up to 500 MB. For more, use your drives in Finder.

Your Windows drives are in Finder under **Windows**. Desktop, Documents and Downloads are in the sidebar.

Drives mapped from a NAS or another PC are there too, under their letter, while their server can be reached. A network folder without a letter isn't: map it in File Explorer first (**This PC > Map network drive**).

**Example: edit a Windows document in Pages.** Choose **File > Open** in Pages, pick **Windows Documents**, and open the file. Saving changes the file in Windows.

Programs on your drives don't start from there: copy a Mac app into macOS first. Turn sharing off in **Settings > General > Windows drives in macOS**.

## Give macOS more power

**Settings > macOS > Memory and processor.** The change applies the next time macOS starts.

| Use | Memory in the PC | Memory for macOS | Cores |
|---|---|---|---|
| Single apps | 8 GB | 4 GB | 4 |
| Xcode | 16 GB | 8 GB | 6 |
| iOS Simulator, full desktop | 24 GB | 8 to 12 GB | 6 or more |

Leave Windows at least 4 GB.

## Get memory back

- **Pause** in the bar freezes macOS. The next app resumes it in a few seconds.
- **Settings > macOS > Free memory when idle** shuts macOS down 10 minutes after the last Mac app closes.
- **Shut down** ends macOS now. Save your Mac documents first.

## macOS password

Mac apps sometimes ask for an administrator password. Find it, or change it, in **Settings > macOS > macOS password**.

## Update

**Settings > Updates** looks for new versions of WSM-Desktop once a day. macOS itself isn't updated: that can leave the virtual Mac unable to start.

## Uninstall

Save your Mac documents, then use **Settings > Apps > Installed apps** in Windows. The uninstaller asks whether to delete macOS too. Choose **No** to keep it for a later installation in the same folder. WSM installs no service, driver or scheduled task.
