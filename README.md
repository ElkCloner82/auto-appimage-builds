# auto-appimage-builds

AppImages of projects that do not ship a package format I like, built automatically.
Downloads are on the [releases page](https://github.com/ElkCloner82/auto-appimage-builds/releases).

| App | Arch | Checked | Upstream |
| --- | --- | --- | --- |
| Pdx-Unlimiter | x86_64 | hourly | [crschnick/pdx_unlimiter](https://github.com/crschnick/pdx_unlimiter) |
| [Spotify-FEX](apps/spotify-fex/) | aarch64 | monthly | [Spotify](https://www.spotify.com) (downloaded on first run) |

Each app has its own workflow in `.github/workflows/` and its own release tags (`<app>-<version>`).
