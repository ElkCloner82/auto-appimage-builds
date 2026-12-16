# Spotify for FEX-Emu (aarch64)

Runs the x86-64 Spotify desktop client under FEX-Emu, with offline downloads.

**The AppImage does not contain Spotify.** On first run it downloads the package from
Spotify's own server, checks its SHA-256, and unpacks it to `~/.local/share/spotify-fex/`.
Spotify's terms apply to it.

## Needs
- aarch64 Linux with FEX-Emu and a FEX RootFS (not bundled)
- FUSE (`fusermount3`), `curl`

## Use
    chmod +x Spotify-FEX-*-aarch64.AppImage
    ./Spotify-FEX-*-aarch64.AppImage              # run
    ./Spotify-FEX-*-aarch64.AppImage --install    # app menu entry and spotify: links
    ./Spotify-FEX-*-aarch64.AppImage --uninstall  # also removes the downloaded Spotify

Run `--install` again after moving or replacing the AppImage.
Crash details from the last run are in `~/.local/state/spotify-fex/`.

## Why it needs a fix
- Spotify's child processes do not start through the system's x86 binfmt handler, so
  `src/spotifyfix.c` starts them with FEX directly.
- The interface process crashes now and then under FEX with V8's compiler on, so it runs
  with `--js-flags=--jitless`.

## Bundled libraries
The appindicator and dbusmenu libraries are unmodified Ubuntu packages; their licenses are
in `usr/share/doc` inside the AppImage, and their source is at https://packages.ubuntu.com.
