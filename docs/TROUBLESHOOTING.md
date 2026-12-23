# Troubleshooting

Find what you see, then try the steps in order.

## macOS or setup

| What you see | What to do |
|---|---|
| The first page says virtualization is off | Turn on Intel VT-x or AMD SVM in the BIOS/UEFI, then **Windows Hypervisor Platform** in *Turn Windows features on or off*. Restart |
| Setup can't reach Apple or GitHub | Check the connection. If your network blocks them, use another one, or choose **Use an installer I already have** |
| "Not enough free space" | Free the amount shown, or choose another drive. The download is kept |
| "Windows does not have enough available committed memory" | Close large programs, or let Windows manage the paging file's size |
| macOS takes minutes to start | Normal on a hard disk. Move to an SSD if you can |
| Graphics were switched to compatible | Your GPU or its driver lacks something. Update the driver, then choose GPU acceleration in **Settings > Display > Graphics** |
| Black windows on an AMD integrated GPU | Give it 2 to 4 GB in the BIOS/UEFI (**UMA Frame Buffer Size**), then choose GPU acceleration again |

## App windows

| What you see | What to do |
|---|---|
| Everything is too big or too small | **Settings > General > Mac app size** |
| The picture lags | Close Mac apps you don't use; give macOS more cores; plug a laptop in |
| A sidebar or background is tinted with the colour of another Mac window | macOS draws it see-through. In macOS, turn on **System Settings > Accessibility > Display > Reduce transparency** |
| A key seems stuck | Press and release it once inside the Mac window |
| An app doesn't open | Open it under **Full desktop**: it may be waiting for an answer there |

## Network

Open **Network**. It says whether Windows or only macOS is offline. Select **Repair connection**. If that doesn't help, shut macOS down and start it again. More: [Network](NETWORK.md).

## Camera and USB

| What you see | What to do |
|---|---|
| The camera isn't listed | Check that the Windows Camera app shows a picture, then **Look again** |
| It's connected, but the app shows no picture | Choose the camera in the app's own menu. Allow it in macOS: **System Settings > Privacy & Security > Camera** |
| "Windows is using this device" | Install [UsbDk](DEVICES.md#usb-devices) and restart the PC |
| A device is gone from Windows | macOS has it. Select **Disconnect** in **Devices** |

## Ask for help

1. Select **Settings > Help > Save report**. It puts a text file on your desktop with user names and paths removed. Read it before you share it.
2. Note the WSM version, the Windows version, the app, and the steps that lead to the problem.
3. Follow [SUPPORT.md](../SUPPORT.md).

Logs are in the `logs` folder of the WSM folder. `wsm.log` is the main one: this PC's details, then every setup stage, warning and error. `provision.log` has more about setup. Each log keeps its previous run as `.1`.

Never share passwords, `runtime\config\guest`, or the macOS disk.
