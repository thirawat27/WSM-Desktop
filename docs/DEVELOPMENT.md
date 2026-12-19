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

1. A script in macOS lists its windows up to 75 times a second: place, size, order, and which window each belongs to.
2. [`window_tree.hpp`](../src/wsm-runtime/include/wsm/window_tree.hpp) decides what gets a Windows window. A sheet, menu or bubble inside its window needs none. One that sticks out gets a window its owner owns: no taskbar button, and it moves and hides with the owner.
3. The graphics device draws the Mac screen into a window that nobody sees: fully transparent, click-through, under everything. Windows passes its pictures on as textures, and [`screen_source.cpp`](../src/wsm-compositor/src/screen_source.cpp) and `present_screen` cut each app window out of them on the GPU. While windows change places, a window keeps its last good picture ([`window_focus.hpp`](../src/wsm-runtime/include/wsm/window_focus.hpp)).
4. Mouse and keyboard go to the same point on the Mac screen. Moving a window happens on Windows alone; resizing drags the edge inside macOS.

Where that isn't possible, QEMU sends the pictures over VNC and the processor cuts them up, as before: on Windows 10, without GPU acceleration, and when the Mac screen is larger than the monitor. `GET /api/stream/status` says which one is in use (`"pictures":"gpu"` or `"vnc"`).

A window is on the Mac screen before WSM hears of it. So a picture waits until macOS' windows were looked at *after* it arrived, 25 to 45 ms, and the windows of all lists in between are cut out. The script in macOS looks about 75 times a second while something happens and sends the time of each look; [`report_clock.hpp`](../src/wsm-runtime/include/wsm/report_clock.hpp) relates that time to Windows' clock, so reports that were held up don't count as new. There is no exception for the window in use. [`picture_proof.hpp`](../src/wsm-runtime/include/wsm/picture_proof.hpp) decides which picture may fill the covered parts.

The same script hides the Mac pointer, which would trail behind the one of Windows, and sends its shape for Windows to show.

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
| `WSM_GPU_WINDOWS=0` | Pictures through VNC, for comparing; applies when macOS starts |
| `WSM_USB_LOG` | File for `wsm-usb.dll` to write what it does |
| `WSM_USB_TEST_CAMERA=1` | Adds a camera with a moving test picture |
| `WSM_STREAM_SCREENDUMPS=1` | Uses screen captures instead of the VNC stream after input |

## Make a release

1. Set the version in `src/wsm-runtime/include/wsm/version.hpp` and write `docs/RELEASE-<version>.md`.
2. Try it first: run the **Release** workflow by hand (**Actions > Release > Run workflow**). It builds, tests and packages without publishing. Install the files of its `wsm-release` artifact over a copy of a real installation.
3. Publish: push the tag `v<version>` of a commit on `main`. The same workflow makes the files again and publishes them with the notes of that version. WSM's updater looks for `WSM-Desktop-Setup-<version>.exe`.

To make the files on your PC, with Inno Setup 6 and the `wsm-programs` artifact that CI builds:

```powershell
packaging\make-release.ps1 -BinDir <folder of wsm-programs>
```

QEMU, reims-ctl and the GPU kexts come from the published package of 1.1.0, checked by its SHA-256. To ship newer ones, change `$baseVersion` in that script, and the patches and notices with them.

## Follow the original project

```powershell
git fetch upstream
git merge upstream/main
```

After a merge, check that `kLatestPath` in `updater.cpp` still names this repository and that `version.hpp` has this edition's version. This edition keeps its additions in files of their own where it can, so that merges stay small.
