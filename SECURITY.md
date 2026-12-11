# Security

Fixes go into the newest version of WSM-Desktop. Update before you check a problem.

## Report a vulnerability

Don't put details in a public issue. Use **Security > Report a vulnerability** in [this repository](https://github.com/thirawat27/WSM-Desktop/security). If the button isn't there, open an issue that only asks for a private contact.

Say which version is affected, how to reproduce it, and what an attacker gains. Test only on systems you may test.

If the problem is also in the original WSM, tell [its maintainers](https://github.com/mxhm11cr/WSM/security/advisories/new) privately too.

## What WSM opens on your PC

| Address | For | Protection |
|---|---|---|
| `127.0.0.1:17421` | WSM's window and scripts | This PC only; requests from web sites are refused |
| `127.0.0.1:17422` | Windows drives in macOS | This PC only; a secret in every request |
| `127.0.0.1`, other ports | Screen and control of the virtual Mac | This PC only |

Programs that run under your Windows account can use these. Mac apps can read and change files on your Windows drives while sharing is on: turn it off in **Settings > General** before you run Mac software you don't trust.
