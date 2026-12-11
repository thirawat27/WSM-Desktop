# Contributing

Thank you for helping. A working installation matters more than a quick merge.

## Before you start

- Open an issue first for large changes.
- If the fix also suits the original WSM, offer it [there](https://github.com/mxhm11cr/WSM) as well.
- Keep both modes, app windows and full desktop, working and switchable.
- Put additions in files of their own where you can. It keeps merges from the original small.

[Development](docs/DEVELOPMENT.md) explains the build and the source.

## Test with a real macOS

Tests and a green build don't show that app windows, input, devices or setup work. For changes to these, say in the pull request:

- the commit, the Windows version and the hardware
- what you did, and what you saw
- what you did **not** test

Use a copy of an installation, never the only one. Open a draft if you couldn't test. Changes to documents need no macOS.

## Example of a good description

> **Windows behind another one resized the wrong app.** The press on the edge went to the window in front. Now the window comes to the front first.
> Tested on Windows 11, 125 % scaling, Chrome behind Maps: resized to 1000 × 700, both sizes right. Not tested: two monitors.

## Licence

Contributions are under [Apache-2.0](LICENSE). Name the source, version and licence of code you didn't write, and add it to [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md). Never commit keys, macOS images or app installers.

Be kind: see the [code of conduct](CODE_OF_CONDUCT.md).
