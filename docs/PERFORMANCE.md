# Performance

## Make it faster

1. Put macOS on an SSD. It matters more than anything else.
2. Update the graphics driver and keep **GPU acceleration** on in **Settings > Display**.
3. Give macOS 8 GB and 6 cores if your PC can spare them.
4. Plug a laptop in. On battery, Windows slows virtual machines down.
5. Quit Mac apps you don't use. App windows share one Mac screen.

## Measured in this edition

One PC: Windows 11, RTX 4050 Laptop, macOS 26 with 3.5 GB. Your numbers will differ.

| What | Result |
|---|---|
| macOS answers after a cold start | 19 s |
| Ready after a 45 s pause | 3 s |
| App window with an animation | About 60 pictures a second |
| From a key press to the changed page in Chrome | 63 ms (median of 120) |
| Processor time of WSM during that animation | 12 % of one core |
| Camera at 1080p | 29 pictures a second |
| Connecting or disconnecting a camera | 0.1 s |
| Finding a site from macOS | 38 to 61 ms |
| Repairing the connection | 4 to 5 s |
| Recovery system from Apple, 960 MB | 4.0 MB/s, instead of 1.9 with one connection |
| Installer from Apple, 18 GB | 11.5 MB/s, instead of 10.9: the line was full |

## What was tried to make WSM lighter

The same build settings and PC before and after, two runs each. The first two lines are `wsmd` without macOS and a Mac screen played by a test program, not a real macOS.

| Change | Before | After | Kept |
|---|---|---|---|
| Find QEMU's windows from the list of windows, not from every process of the PC | 90 to 106 million processor cycles a second while idle | 13 to 14 million | Yes |
| One set of shown pictures, buffers used again, opaque pixels set while copying (screen over VNC) | 12.7 to 15.1 million cycles a picture | 8.4 to 8.8 | Yes |
| The same, screen from the GPU | 1.5 million cycles a picture | 1.4 to 1.6: no change | Came with the line above |
| Free a window's icons when it closes | 2 USER and 6 GDI objects left per window | 0 | Yes |
| Parse an unchanged window list only once | 10 µs a list, about 60 a second | Not done: too small to matter | No |
| Fewer status requests from WSM's window | About 10 ms of waiting every 2.5 s | Not done: too small to matter | No |

On a real macOS 26.7.3 (a copy of an installation, sound off), both builds in turn beside the same running macOS. Processor use of `wsmd` alone, in million cycles a second; the Mac itself costs the same:

| Mode | Before | After |
|---|---|---|
| Full desktop in one window | 139 to 159 | 41 to 52 |
| App window from the GPU, Safari animation at about 60 pictures a second | 343 to 386 | 206 to 286 |
| App window over VNC, the same animation at 45 to 57 pictures a second | 870 to 1,089 | 500 to 572 |

## Measured by the original project

For WSM 0.2.6, on its developer's PC: about 60 pictures a second in app windows, 31 ms from a key press to the screen, 29 ms from a click. Setup took 82 minutes on a slow test PC, 40 to 60 on an SSD.

## Windows on ARM64

The processor is emulated in software, so everything takes several times longer. None of the numbers above apply.
