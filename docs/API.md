# Control WSM from scripts

WSM's background service answers on `http://127.0.0.1:17421`, on this PC only. The WSM window uses the same interface. It can change between versions.

Requests from web sites are refused. Scripts and programs on the PC are not, so treat it like any local tool that can shut your Mac down.

## Examples

PowerShell:

```powershell
$wsm = 'http://127.0.0.1:17421'

# What is macOS doing?
Invoke-RestMethod "$wsm/api/vm/status"

# Start it, pause it, shut it down
Invoke-RestMethod "$wsm/api/vm/start" -Method Post
Invoke-RestMethod "$wsm/api/vm/sleep" -Method Post
Invoke-RestMethod "$wsm/api/vm/stop"  -Method Post
```

Open a Mac app by its identifier. macOS starts first if it has to:

```powershell
Invoke-RestMethod "$wsm/api/apps/launch" -Method Post -Body 'com.apple.Safari'
```

Install an app and wait for it:

```powershell
Invoke-RestMethod "$wsm/api/apps/install" -Method Post -Body 'C:\Users\me\Downloads\Firefox.dmg'
Invoke-RestMethod "$wsm/api/apps/install/status"
```

Check the network, and repair it when macOS is offline:

```powershell
$n = Invoke-RestMethod "$wsm/api/network"
if ($n.ok -and -not $n.internet) { Invoke-RestMethod "$wsm/api/network/repair" -Method Post }
```

Connect the first camera:

```powershell
$cam = (Invoke-RestMethod "$wsm/api/usb/devices").devices | Where-Object kind -eq 'camera' | Select-Object -First 1
Invoke-RestMethod "$wsm/api/usb/attach" -Method Post -Body "$($cam.bus) $($cam.address) $($cam.product) $($cam.vendor)"
```

## Requests

Bodies are plain text. Answers are JSON. A failed request has a 4xx or 5xx status and an `error` text.

| Request | Body | Does |
|---|---|---|
| `GET /api/health` | | Says that the service runs |
| `GET /api/vm/status` | | State of macOS |
| `POST /api/vm/start`, `sleep`, `stop` | | Starts, pauses or shuts down macOS |
| `GET /api/apps` | | Apps in the library |
| `POST /api/apps/launch` | App identifier | Opens an app |
| `POST /api/apps/install` | Path of a `.dmg`, `.pkg` or `.app` | Installs an app |
| `GET /api/apps/install/status` | | Progress of the installation |
| `GET /api/windows` | | Mac windows open on Windows |
| `GET /api/network` | | Internet, address, drives and clock of macOS |
| `POST /api/network/repair` | | Repairs the connection, then answers as above |
| `GET /api/usb/devices` | | Cameras and USB devices |
| `POST /api/usb/attach`, `detach` | `bus address product vendor` | Gives a device to macOS, or takes it back |
| `GET`, `POST /api/share` | `on` or `off` | Windows drives in macOS |
| `GET`, `POST /api/desktop` | `window`, `fullscreen` or `off` | Full desktop or app windows; restarts macOS when it changes |
| `GET`, `POST /api/settings/resources` | `cores memory-in-MB` | Processor and memory |
| `GET`, `POST /api/settings/display` | Such as `1920x1200` | Size of the Mac screen |
| `GET`, `POST /api/settings/auto-start` | `on` or `off` | Start with Windows |
| `POST /api/diagnostics/export` | | Saves the diagnostic report |

## Command line

`wsm.exe` is in the `bin` folder of the WSM folder.

```powershell
wsm doctor                        # is this PC ready?
wsm import C:\Downloads\App.dmg   # add an app
wsm apps                          # list apps
wsm launch com.apple.Safari       # open one
```
