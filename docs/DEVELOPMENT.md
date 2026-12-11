# Development

## Build

You need Visual Studio 2022 or later with **Desktop development with C++**, CMake 3.25 or later, and the `Microsoft.Web.WebView2` package at the version in [`ci.yml`](../.github/workflows/ci.yml), extracted to `third_party/webview2`.

```powershell
cmake -S . -B build/native -G "Visual Studio 17 2022" -A x64
cmake --build build/native --config Release --parallel
ctest --test-dir build/native -C Release --output-on-failure
```

Without the WebView2 package, everything but `WsmManager` builds. To build one program, add `--target wsmd`.

## Where things are

| Folder | What it is |
|---|---|
| `src/wsm-manager` | The WSM window: `index.html`, `setup.html`, `styles.css`, `icons.css`, plain JavaScript, no build step |
| `src/wsm-runtime` | `wsmd`, the background service: macOS, apps, network, devices, setup, API |
| `src/wsm-compositor` | Mac windows as Windows windows |
| `src/wsm-usb` | `wsm-usb.dll`: Windows cameras as USB cameras for QEMU |
| `src/wsm-guest` | Scripts that run inside macOS |
| `src/wsm-core` | Checks of the PC, connection to QEMU |
| `src/wsm-services`, `src/wsm-proto` | Clipboard, sound and shared types |
| `tests` | Tests that need neither macOS nor a GPU |
| `packaging` | Staging and the installer |

## How app windows work

1. A script in macOS lists its windows 20 times a second: place, size, order, and which window each belongs to.
2. [`window_tree.hpp`](../src/wsm-runtime/include/wsm/window_tree.hpp) decides what gets a Windows window. A sheet, menu or bubble inside its window needs none. One that sticks out gets a window its owner owns: no taskbar button, and it moves and hides with the owner.
3. QEMU sends what changed on the Mac screen. The streamer cuts each window's picture out of it, and keeps the last good one while windows change places ([`window_focus.hpp`](../src/wsm-runtime/include/wsm/window_focus.hpp)).
4. Mouse and keyboard go to the same point on the Mac screen. Moving a window happens on Windows alone; resizing drags the edge inside macOS.

Limit: a Mac window that another one covers inside macOS has no new picture until it comes to the front.

## Try a change

Replace only the file you changed in a copy of an installation, never in the one you use every day:

```powershell
$env:WSM_ROOT = 'D:\wsm-test'
.\build\native\bin\Release\wsmd.exe
```

| Variable | Effect |
|---|---|
| `WSM_ROOT` | The WSM folder to use |
| `WSM_USB_LOG` | File for `wsm-usb.dll` to write what it does |
| `WSM_USB_TEST_CAMERA=1` | Adds a camera with a moving test picture |
| `WSM_STREAM_SCREENDUMPS=1` | Uses screen captures instead of the VNC stream after input |

## Make a release

1. Set the version in `src/wsm-runtime/include/wsm/version.hpp` and write `docs/RELEASE-<version>.md`.
2. Stage the files, then build the installer with Inno Setup 6 from `packaging/wsm-setup.iss`:
   ```powershell
   packaging\build-release.ps1 -BinDir build\native\bin\Release -RuntimeRoot D:\WSM
   ```
3. Attach `WSM-Desktop-Setup-<version>.exe` and its checksums to a GitHub release. The updater looks for that name.

## Follow the original project

```powershell
git fetch upstream
git merge upstream/main
```

After a merge, check that `kLatestPath` in `updater.cpp` still names this repository and that `version.hpp` has this edition's version. This edition keeps its additions in files of their own where it can, so that merges stay small.
