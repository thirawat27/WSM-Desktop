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

## Measured by the original project

For WSM 0.2.6, on its developer's PC: about 60 pictures a second in app windows, 31 ms from a key press to the screen, 29 ms from a click. Setup took 82 minutes on a slow test PC, 40 to 60 on an SSD.

## Windows on ARM64

The processor is emulated in software, so everything takes several times longer. None of the numbers above apply.
