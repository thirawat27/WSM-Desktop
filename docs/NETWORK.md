# Network

macOS uses the internet connection of Windows, VPN included. There is nothing to set up.

## Check and repair

Open **Network** in WSM.

| Row | What it means |
|---|---|
| Internet | macOS reached a site of Apple's |
| Address | The address of the virtual Mac and its gateway |
| Finding a site | How long a name takes to look up |
| Connecting to it | How long a connection takes |
| Windows drives | Whether your drives answer in Finder |
| Clock | Difference from Windows; a wrong clock makes secure sites fail |

**Repair connection** renews the address, clears saved names, sets the clock and connects the Windows drives again. It takes up to half a minute and closes nothing.

## Reach Windows from a Mac app

In macOS, Windows is `10.0.2.2`.

**Example: open a website you develop on Windows.** Start your server as usual:

```powershell
npx vite --port 3000
```

In Safari on the Mac, open `http://10.0.2.2:3000` instead of `http://localhost:3000`. If the server refuses the name, add `10.0.2.2` to its allowed hosts.

**Example: use a database on Windows from a Mac app.** Enter `10.0.2.2` as the host and the usual port, such as `5432`.

## Reach the Mac from Windows

macOS is behind its own router, so other devices can't connect to it. WSM uses a private connection on `127.0.0.1` for itself.

## Windows drives

WSM serves your drives to macOS over WebDAV on `127.0.0.1:17422`. Other computers can't reach it, and each request needs a secret that is made for this installation.

Terminal in macOS may say `Operation not permitted` for `~/Windows`. Allow it in **System Settings > Privacy & Security > Files and Folders**. Finder and other apps ask by themselves.

## Faster downloads during setup

WSM fetches macOS from Apple in eight parts at once, and checks the result against Apple's own checksums. On one test line the recovery system came in at 4.0 MB/s instead of 1.9.

It can't go faster than your line. Where one connection already fills it, as with the 18 GB installer on that same line, the time stays about the same.

This is off when you use a proxy (`ALL_PROXY`, `HTTPS_PROXY` or `HTTP_PROXY`).
