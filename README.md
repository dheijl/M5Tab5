# M5Tab5 MPD + P1 dashboard

Firmware for the [M5Stack Tab5](https://docs.m5stack.com/en/core/Tab5)
(ESP32-P4, 720 x 1280 portrait) that shows, at a glance:

- what an [MPD](https://www.musicpd.org/) music player is playing, with a
  play/pause button and a [menu](#menu) to switch players or play a
  favourite radio station
- live smart meter data from a P1 dongle, as text and as a bar chart
- battery / charging state, WiFi and date/time

The screen turns on when touched, stays on for 20 seconds and then goes dark.
On battery, the Tab5 powers itself off when the player is idle and comes back
on when it is shaken.

![screenshot](docs/m5tab5.png)

## Screen layout

| y (px)     | content                                                                                  |
| ---------- | ---------------------------------------------------------------------------------------- |
| 0 - 32     | battery level, current, external power / WiFi SSID and IP                                |
| 32 - 64    | date and time / MPD player name@ip with a state dot                                      |
| 64 - 284   | MPD now playing: state, menu and play/pause buttons, station or album, title, artist, audio format |
| 284 - 364  | MPD progress bar or elapsed time, queue info, MPD errors                                 |
| 364 - 764  | P1 smart meter: live power tiles, phase currents, meter readings                         |
| 764 - 1280 | P1 bar chart: phase currents (A) and power (kW)                                          |

### MPD player states

| state       | shown as                                                                 |
| ----------- | ------------------------------------------------------------------------ |
| playing     | green ▶, title in orange, progress bar (files) or elapsed time (streams) |
| paused      | yellow ❚❚, greyed text, progress bar                                     |
| stopped     | grey ■, the current or queued song greyed out, queue length              |
| unreachable | red ✕ with the player's name and ip:port (TCP connect failed)            |
| no response | red clock (connected, but no complete MPD reply)                         |

The play/pause button (top right) acts on a tap while the screen is on.
A tap on a dark screen only wakes it up.

| playing file | playing stream | paused | stopped |
| ------------ | -------------- | ------ | ------- |
| pause        | stop           | resume | play    |

Streams are stopped rather than paused: resuming a paused stream would play
stale buffered audio.

For streams, the station line shows the station name (`icy-name`), or the
stream URL when the station doesn't send a name (cut off at the front when
too long, as the end of the URL usually holds the station name). Titles in the
common radio format `Artist - Title` are split into title and artist.

While the screen is on, MPD is queried every 5 seconds; in between the elapsed
time ticks locally. An unreachable player is only retried on a tap.

## P1 smart meter

Smart meter data comes from a P1 dongle (an NRG Dongle Pro) on the meter's
P1 port, read over HTTP as JSON from
`http://nrg-dongle-pro.local/api/v2/sm/fields` (see `src/p1dongle.cpp`). The dongle is found by its mDNS name, so it must be on
the same network as the Tab5.

The meter is read when the Tab5 starts and on every tap that wakes up or
refreshes the screen (not on the play/pause button). If a read fails, the
previous values stay on screen.

Values shown (JSON field names between brackets):

| section          | values                                                                                                                                      |
| ---------------- | ------------------------------------------------------------------------------------------------------------------------------------------- |
| live power tiles | Import (`power_delivered`), Export (`power_returned`) and Peak (`highest_peak_pwr`) in kW; a tile at 0 is dimmed                            |
| phase currents   | L1 (`current_l1`) and L3 (`current_l3`) in A                                                                                                |
| meter readings   | imported (`energy_delivered_tariff1/2`) and exported (`energy_returned_tariff1/2`) kWh per tariff and in total, gas (`gas_delivered`) in m³ |

The bar chart below shows the phase currents on a 0 - 30 A scale (left axis)
and import, export and peak power on a 0 - 15 kW scale (right axis), with the
value above each bar. Bars are clamped at full scale; change `MAX_AMP` and
`MAX_KW` in `display_p1_chart()` (`src/ui.cpp`) to suit your connection. The
bar colours match the stripes on the power tiles.

Only the L1 and L3 currents are read: on a 3 x 230 V connection without
neutral the meter has no L2 reading, as L1 and L3 together carry the total.
For a 3 x 400 V connection with neutral, add `current_l2` to `P1_DATA`
(`include/p1dongle.h`), `p1_request()` and the display.

## Configuration

WiFi, player and favourites settings are stored in NVS (flash). To set or
change them, put these files in the root of a FAT formatted micro SD card and
boot the Tab5 with the card inserted; the card can be removed afterwards. The
layout is the same as for the M5Paper MPD client, so the same card works for
both.

`wifi.txt`:

    ssid|password
    ntp server|time zone

The second line is optional, e.g. `pool.ntp.org|CET-1CEST,M3.5.0,M10.5.0/3`.
The time zone is a POSIX TZ string. Without the line, `pool.ntp.org` and
Belgian time (CET/CEST) are used. Two public pool servers are always
configured as a fall-back. The RTC keeps local time, so a new time zone takes
effect at the next SNTP sync (at boot when the date changed, or at the daily
sync).

`players.txt` (one player per line, up to 5):

    name|host|port

e.g. `livingroom|volumio.local|6600`. The host can be an IP address, a
`.local` name (resolved with mDNS) or a DNS name. If it can't be resolved,
the address stored earlier for that host is kept.

`favs.txt` (one favourite per line, up to 50):

    name|url

e.g. `Classics 21|https://radio.rtbf.be/c21/mp3-160/me`.

## Menu

The menu button (three bars, left of the play/pause button) opens the menu
while the screen is on. It is also shown when the player is unreachable, so
you can switch to another one. The menu covers everything below the status
bars; tap a row to select it (it lights up briefly).

| row                              | action                                                                                                                                              |
| -------------------------------- | --------------------------------------------------------------------------------------------------------------------------------------------------- |
| **Player:** _name_               | opens the player list from `players.txt`. The active player has a green dot. Tapping another player makes it the active player and stores it in NVS |
| **Favourites 1 - 11**, **12 - 22**, ... | one row per page of up to 11 favourites from `favs.txt`. Tapping a favourite clears the active player's queue, adds the URL and starts playing it |
| **Close**                        | back to the dashboard                                                                                                                               |

Submenus have a **< Back** row that returns to the main menu, and the
favourites pages show their page number (e.g. `2 / 5`) top right. An MPD error
(e.g. a bad favourite URL) is shown in the player area afterwards.

The clock keeps running while the menu is open, but nothing else is refreshed
and the screen doesn't time out. The menu closes by itself after a minute
without a tap. When it closes, the player state (of the new player, if it
changed) and the P1 data are shown again.

## Power management

- Display on for 20 s after a touch (`DISPLAY_TIME_SECS` in `src/main.cpp`).
  While it is off, the CPU runs at 90 MHz instead of 360 MHz (`IDLE_CPU_MHZ`).
  Lower clocks starve the MIPI-DSI display controller.
- On battery, every 5 minutes: if MPD isn't playing (paused counts as not
  playing), the Tab5 powers off with the BMI270 IMU armed to power it on again
  on a shake (`src/shakesleep.cpp`, based on the M5Stack factory firmware).
- Below 20 % battery without external power the Tab5 powers off.
- Battery charging is enabled below 50 % and disabled above 95 %.
- Without a battery (external power only) none of the power-off logic applies.

ESP32-P4 light sleep and touch wake-up don't work with the current pioarduino
SDK, hence the CPU clock reduction instead of sleeping.

## Building

[PlatformIO](https://platformio.org/) with the
[pioarduino](https://github.com/pioarduino/platform-espressif32) platform
(Arduino core 3.x for the ESP32-P4), pinned to a known working release in
`platformio.ini`. M5Unified, M5GFX, ArduinoJson and StreamUtils are fetched
automatically.

    pio run                 # build
    pio run -t upload       # build and flash
    pio device monitor      # serial log (115200)

## Fonts

The MPD texts (song tags are UTF-8) use anti-aliased VLW fonts in 28, 32 and
40 px: `fonts/mpd_sans_*.vlw`. They are compiled into the firmware with
`board_build.embed_files` (see `platformio.ini`) and used directly from flash.

They are generated by `tools/make_vlw.py` from
[Noto Sans](https://notofonts.github.io/) Regular (version 2.004, as in
Debian's `fonts-noto-core`), with Latin-1, Latin Extended-A, Latin Extended
Additional without its Vietnamese part (but with Welsh ẁ ẃ ẅ ỳ), Greek,
Cyrillic, typographic punctuation and €, about 900 glyphs per size.
Characters without a glyph (e.g. Vietnamese, Japanese) are drawn as a gap.

To regenerate them (e.g. other sizes or characters, see `--help`):

    python3 -m venv /tmp/vlw-venv
    /tmp/vlw-venv/bin/pip install freetype-py pillow
    /tmp/vlw-venv/bin/python tools/make_vlw.py \
        --font /usr/share/fonts/truetype/noto/NotoSans-Regular.ttf \
        --sizes 28 32 40 --name mpd_sans --out fonts \
        --preview /tmp/mpd_sans.png

`--preview` renders sample text from the generated files, to check them
before flashing. When changing sizes, also update `board_build.embed_files`
and the `mpd_font_*()` functions in `src/ui.cpp`. The fonts' line heights
(from the top of the tallest glyph to the bottom of the lowest) determine the
row positions in `display_mpd_ui()`. The script can also fill gaps from a
second font (`--fallback`, scaled to the same capital height); this is not
used here, to keep the fonts under a single license.

## Licenses

The source code is MIT licensed, see `LICENSE`.

The generated fonts in `fonts/` are derived from Noto Sans and are licensed
under the SIL Open Font License 1.1, see `fonts/licenses/OFL.txt`.
