# Reel

Plays a random video from your Plex library, then another, and another.
Turn on **Play a random video when I log in** and it opens fullscreen every
time you log in to Omarchy.

![Reel playing a random episode](docs/screenshot.png)

## Setup

1. Open Reel from the app launcher (`Super + Space`).
2. Choose **Sign in with Plex**, go to [plex.tv/link](https://plex.tv/link),
   and enter the code Reel shows.
3. Pick your server from the list, or type its address (`192.168.1.20` is
   enough; Reel adds `http://` and port `32400`).
4. Untick any libraries you don't want in the mix. Movie libraries play
   movies; TV libraries play single episodes.
5. Turn on **Play a random video when I log in** if you want it at boot.

Every video in the ticked libraries is equally likely, so a small library
doesn't come up as often as a big one. Videos play straight from the server
without transcoding. If one won't play, Reel moves on to another. If the
server can't be reached (say, right after boot), it keeps retrying every
10 seconds.

## Shortcuts

| Key     | Action                       |
| ------- | ---------------------------- |
| Space   | Pause or resume              |
| N       | Play another random video    |
| ← / →   | Back or forward 10 seconds   |
| M       | Mute                         |
| F       | Fullscreen                   |
| S       | Settings                     |
| Esc     | Close or leave fullscreen    |
| ?       | Shortcuts                    |
| Q       | Quit                         |

## Files

- `~/.config/reel/config.json`: the Plex token, server, and libraries.
  Readable by you only.
- `~/.config/autostart/reel.desktop`: exists while "play when I log in" is on.
  It runs `reel --autostart`, which opens fullscreen.

## Building

```sh
bin/build     # build/reel
bin/test      # unit tests, offscreen
bin/install   # makepkg -fsi, installs into the app launcher
```

Needs `qt6-base`, `qt6-declarative`, `qt6-multimedia`,
`qt6-multimedia-ffmpeg`, and `qt6-wayland`, all part of Omarchy.
