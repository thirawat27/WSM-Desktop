# Cameras and other devices

Open **Devices** in WSM. Start macOS first: the list shows what it can use.

## Cameras

Select **Connect** next to the camera. In the Mac app, pick the camera by the same name.

**Example: FaceTime or Photo Booth with a laptop camera**

1. Open Photo Booth from WSM.
2. Open **Devices** and connect your camera.
3. Go back to Photo Booth. If it still shows another camera, choose yours in its **Camera** menu.

Good to know:

- No driver is needed. Windows keeps the camera and passes its pictures on.
- The camera, and its light, is on only while a Mac app shows the picture.
- It works with built-in, USB and virtual cameras that Windows apps can use.
- Sizes are 640 × 480, 1280 × 720 and 1920 × 1080, at up to 30 pictures a second.
- A connected camera comes back by itself the next time macOS starts, until you disconnect it.
- Allow camera access in Windows: **Settings > Privacy & security > Camera > Let desktop apps access your camera**.

## Microphone and speakers

Sound goes through Windows. Choose the speaker and the microphone in Windows' sound settings.

The microphone is off until you turn it on:

1. Open **Devices** in WSM and turn on **Microphone of Windows**. macOS restarts.
2. Open a Mac app that records. macOS asks whether that app may use the microphone.

- Windows' default recording device is used. After you choose another one, restart macOS.
- If the app hears nothing, allow it in Windows: **Settings > Privacy & security > Microphone > Let desktop apps access your microphone**.

## iPhone and iPad

Plug it in while macOS runs. It connects by itself. Unlock it and answer **Trust This Computer**.

## USB devices

Windows holds most USB devices with a driver of its own. To hand one over, WSM needs [UsbDk](https://github.com/daynix/UsbDk/releases), a separate open-source driver:

1. Install UsbDk and restart the PC.
2. Open **Devices** and connect the device. An iPhone or iPad connects by itself; anything else waits for you the first time.

While macOS has the device, Windows can't use it. **Disconnect** gives it back.

| Device | Comes back after macOS restarts |
|---|---|
| Camera, iPhone, iPad, most others | Yes |
| Drive, Bluetooth adapter | No, so Windows doesn't lose them by surprise |

WSM doesn't hand over a drive that Windows, WSM or macOS' own disk is on.

> [!WARNING]
> Eject a drive in Finder before you disconnect it, or files on it can be damaged.

## What isn't possible

- Bluetooth adapters other than Broadcom's.
- AirDrop and iPhone Mirroring.
- Keyboards and mice don't need connecting: they already work in Mac windows.

## How the camera works

```text
Windows camera (Media Foundation) → wsm-usb.dll → QEMU → a standard USB camera in macOS
```

`wsm-usb.dll` takes the place of `libusb-1.0.dll` next to QEMU. It passes real USB devices through and adds one virtual USB video device for each Windows camera. macOS uses its own driver for it. The source is in [`src/wsm-usb`](../src/wsm-usb).
