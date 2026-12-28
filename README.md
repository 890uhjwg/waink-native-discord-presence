# waink-native-discord-presence

Discord Rich Presence for Grand Theft Auto VI on PC runners (Vodka, larp, larp-more-better, Darner and the rest), as one DLL you drop in the runner's `mods` folder. What your profile says is yours to choose: pick a preset, from `simple` (only what happens in the game) to `full`, or one that shows exactly what Xbox play shows; or write your own, since each line is a template, each part of it has its own format, and every name in it can be changed.

It is named after WAiNK, the AI assistant on the phone in GTA VI, which keeps an eye on everything you do.

<img width="1920" height="1080" alt="1-driving-wanted" src="https://github.com/user-attachments/assets/29b4bc97-3a4a-42d4-9bf0-7413c693e840" />


## No dependencies

- **No mod framework.** It needs no VISE, ViceHook, ScriptHook, ASI loader or plugin host. The runner loads it as it loads any mod, and it finds what it needs in the game by itself.
- **No Discord SDK, no bridge program.** It talks to the Discord client on your computer through Discord's local pipe, the same one the official SDK uses. Nothing else runs beside the game.
- **No runtime to install.** The C++ runtime is built into the DLL. Its only imports are Windows' own `kernel32`, `user32`, `gdi32` (to draw the menu), `shell32` and `version`.
- **No art to upload, no application to make.** It uses Discord's own *Grand Theft Auto VI* application, so your profile shows the game's official name, icon and cover art, as for any game Discord knows. Nothing to register on Discord's developer site.

## What it shows

```
Grand Theft Auto VI
Jason · Driving Vapid '70 Ganado at 54 mph · 📍 Downtown, Vice City · 📻 Flash FM · Give Me All Your Luvin' by Madonna
📖 17% · Chapter 1 · 🕖 7:05 pm · ☀️ Clear 70°F · 💵 $0 · 🏦 $12,634 · 💰 $2,480
12:34 elapsed
```

That is the `full` preset (see [Presets](#presets)); the default, `standard`, leaves out the song, completion, chapter and money. With the picture set to the box art or the icon (`large_image = cover`; Discord's own picture, the default, has no hover text), hovering over it shows the runner and graphics: `larp-more-better 0.8.1 · 3840×2160 · High End PC · DLSS RR Balanced · DLSS FG 2x · 60 fps`.

| | |
|---|---|
| Title, icon, cover art | Discord's own, from its *Grand Theft Auto VI* application |
| Character | Jason or Lucia (Mandy can be named in the settings, see [Characters](#characters)) |
| What you are doing | In menus, Loading, Paused, Wasted; in a vehicle `Driving Vapid '70 Ganado at 54 mph`, `Flying Buckingham SuperVolito at 120 mph`, Boating, Riding, Cycling, On a train, `Idling in Vapid '70 Ganado` when stopped; on foot Running, Sprinting, Climbing, Sitting, Sleeping, Working out, `Watching Megamundo`, `Playing DeZombifier`, Swimming, Diving, Skydiving, Parachuting, Fishing, Using binoculars, Taking photos, On the phone, `Brandishing a shotgun` (see [On foot](#on-foot)) |
| Wanted level | as six stars: `🚨 ★★★☆☆☆` |
| Vehicle and speed | the vehicle you are in, as the game names it (`Vapid '70 Ganado`), and its speed in mph or km/h like the game's own setting |
| Radio | the station you are listening to: `📻 Flash FM` (see [Radio](#radio)) |
| Where you are | the district, roughly: `📍 Rockridge, Vice City`, `Port Gellhorn`, `Mariana County` (see [Location](#location)) |
| Time of day | the game's clock, as `🕡 6:43 pm` or `🕡 18:43` like the game's own setting, with the clock face nearest the time |
| Weather | `☀️ Clear`, `🌙 Clear` at night, `☁️ Overcast`, `🌧️ Rain`, `⛈️ Thunderstorm`, `🌀 Hurricane`... |
| Temperature | 70°F, or °C when the game shows it so, as the HUD gives it |
| Elapsed time | since the game started |
| Runner | which one and its version, found by itself or set in the settings |
| Graphics | resolution, quality preset, upscaler (DLSS, FSR, XeSS and mode), frame generation, fps |
| Completion | *experimental*, off by default: `📖 17%`, as the pause menu shows it |
| Song or podcast | *experimental*, off by default: `Give Me All Your Luvin' by Madonna`, `#402 Family by Drunk Kings`: what the radio wheel shows, shortened to fit (see [below](#experimental-money-mission-completion-and-the-song)) |
| Chapter | *experimental*, off by default: `Chapter 1`; the last mission done can be added (`Chapter 1 · ✔ Building a Life`), see below |
| Money (wallet, bank, stash) | *experimental*, off by default: `💵 $0 · 🏦 $12,634 · 💰 $2,480`, see below |

## Presets

One line in the settings picks how much shows:

```ini
[discord]
preset = simple
```

Here is one moment, Jason driving through Downtown with two stars and Flash FM on, under each preset:

**`preset = simple`**

```text
Jason · Driving Vapid '70 Ganado at 54 mph
📍 Downtown, Vice City
```

**`preset = standard`**

```text
Jason · Driving Vapid '70 Ganado at 54 mph · 📍 Downtown, Vice City · 📻 Flash FM
🚨 ★★☆☆☆☆ · 🕖 7:05 pm · ☀️ Clear 70°F
```

Hover (with a picture): `larp-more-better 0.8.1 · 3840×2160 · High End PC · DLSS RR Balanced · DLSS FG 2x · 60 fps`

**`preset = detailed`**

```text
Jason · Driving Vapid '70 Ganado at 54 mph · 📍 Downtown, Vice City · 📻 Flash FM · Give Me All Your Luvin' by Madonna
🚨 ★★☆☆☆☆ · 📖 17% · Chapter 1 · 🕖 7:05 pm · ☀️ Clear 70°F
```

Hover (with a picture): `larp-more-better 0.8.1 · 3840×2160 · High End PC · DLSS RR Balanced · DLSS FG 2x · 60 fps`

**`preset = full`**

```text
Jason · Driving Vapid '70 Ganado at 54 mph · 📍 Downtown, Vice City · 📻 Flash FM · Give Me All Your Luvin' by Madonna
🚨 ★★☆☆☆☆ · 📖 17% · Chapter 1 · 🕖 7:05 pm · ☀️ Clear 70°F · 💵 $0 · 🏦 $12,634 · 💰 $2,480
```

Hover (with a picture): `larp-more-better 0.8.1 · 3840×2160 · High End PC · DLSS RR Balanced · DLSS FG 2x · 60 fps`

**`preset = xbox`**

```text
(no text: only the title, the art and the time played)
```

`xbox` copies what Discord shows for a game played on Xbox: the title, the picture and the time played. The "Playing on Xbox" heading above it is Discord's own, for accounts linked to Xbox, so it is not shown. Any line written in the settings goes over the preset, so `preset = simple` with a `state = ...` of your own keeps the rest of simple. `[display] show_runner = 0` and `show_graphics = 0` leave the runner or the graphics settings out of the hover text in any preset.

## Examples

Each of these is what the mod sends Discord, made by its own code from a made-up moment in the game, with the `full` preset:

```text
▸ Driving through Downtown
  Jason · Driving Vapid '70 Ganado at 54 mph · 📍 Downtown, Vice City · 📻 Flash FM · Give Me All Your Luvin' by Madonna
  📖 17% · Chapter 1 · 🕖 7:05 pm · ☀️ Clear 70°F · 💵 $0 · 🏦 $12,634 · 💰 $2,480

▸ Stopped at the lights
  Jason · Idling in Vapid '70 Ganado · 📍 Key Lento · 📻 AfroBank FM · Run No More by Hugh Masekela
  📖 17% · Chapter 1 · 🕖 7:05 pm · ☀️ Clear 70°F · 💵 $0 · 🏦 $12,634 · 💰 $2,480

▸ Three stars, flat out
  Jason · Driving Pegassi '96 Infernus at 112 mph · 📍 Ocean Beach, Vice Beach · 📻 V-Rock
  🚨 ★★★☆☆☆ · 📖 17% · Chapter 1 · 🕖 7:05 pm · ☀️ Clear 70°F · 💵 $0 · 🏦 $12,634 · 💰 $2,480

▸ Lucia in a stolen police helicopter at night
  Lucia · Flying Buckingham Police Maverick at 121 mph · 📍 Starfish Island
  🚨 ★★★★★☆ · 📖 42% · Chapter 1 · 🕦 11:40 pm · 🌙 Clear 64°F · 💵 $48,210 · 🏦 $12,634

▸ Jet ski on a hot afternoon
  Jason · Boating Seashark Azure at 41 mph · 📍 Ocean Beach, Vice Beach · 📻 Vice City FM · Steamy Windows by Tina Turner
  📖 17% · Chapter 1 · 🕜 1:20 pm · ☀️ Sunny 89°F · 💵 $0 · 🏦 $12,634 · 💰 $2,480

▸ Dirt bike out in the country
  Jason · Riding Maibatsu Sanchez at 67 mph · 📍 Ambrosia · 📻 Back Country Radio · Pickup Man by Joe Diffie
  📖 17% · Chapter 1 · 🕖 7:05 pm · ☀️ Clear 70°F · 💵 $0 · 🏦 $12,634 · 💰 $2,480

▸ On foot in the rain, a podcast on headphones
  Jason · On foot · 📍 Downtown, Vice City · 📻 Media Player · #402 Family by Drunk Kings
  📖 17% · Chapter 1 · 🕖 7:05 pm · 🌧️ Rain 75°F · 💵 $0 · 🏦 $12,634 · 💰 $2,480

▸ Riding a freight train at dawn
  Jason · On a train · 📍 Port Gellhorn
  📖 17% · Chapter 1 · 🕡 6:30 am · 🌫️ Foggy 66°F · 💵 $0 · 🏦 $12,634 · 💰 $2,480

▸ Wasted
  Jason · Wasted · 📍 Key Lento
  🚨 ★★★★☆☆ · 📖 17% · Chapter 1 · 🕖 7:05 pm · ☀️ Clear 70°F · 💵 $0 · 🏦 $12,634 · 💰 $2,480

▸ Paused
  Jason · Paused · 📍 Key Lento
  📖 17% · Chapter 1 · 🕖 7:05 pm · ☀️ Clear 70°F · 💵 $0 · 🏦 $12,634 · 💰 $2,480

▸ Title screen
  In menus

▸ Out of the box (the standard preset)
  Jason · Driving Vapid '70 Ganado at 54 mph · 📍 Key Lento · 📻 Vice City Rap Radio
  🕖 7:05 pm · ☀️ Clear 70°F

▸ Shotgun out
  Jason · Brandishing a shotgun · 📍 Starfish Island
  📖 17% · Chapter 1 · 🕖 7:05 pm · ☀️ Clear 70°F · 💵 $0 · 🏦 $12,634 · 💰 $2,480

▸ Binoculars
  Jason · Using binoculars · 📍 Starfish Island
  📖 17% · Chapter 1 · 🕖 7:05 pm · ☀️ Clear 70°F · 💵 $0 · 🏦 $12,634 · 💰 $2,480

▸ Fishing off the pier
  Jason · Fishing · 📍 Starfish Island
  📖 17% · Chapter 1 · 🕖 7:05 pm · ☀️ Clear 70°F · 💵 $0 · 🏦 $12,634 · 💰 $2,480

▸ Scuba diving
  Jason · Diving · 📍 Starfish Island
  📖 17% · Chapter 1 · 🕖 7:05 pm · ☀️ Clear 70°F · 💵 $0 · 🏦 $12,634 · 💰 $2,480

▸ Skydiving
  Jason · Skydiving · 📍 Starfish Island
  🚨 ★☆☆☆☆☆ · 📖 17% · Chapter 1 · 🕖 7:05 pm · ☀️ Clear 70°F · 💵 $0 · 🏦 $12,634 · 💰 $2,480

▸ Taking a photo
  Jason · Taking photos · 📍 Starfish Island
  📖 17% · Chapter 1 · 🕖 7:05 pm · ☀️ Clear 70°F · 💵 $0 · 🏦 $12,634 · 💰 $2,480
```

Discord takes 128 bytes a line, and an emoji is four of them. A longer line loses whole parts from its end, never half of one, which is why the defaults put the song and the money last. With *Three stars* the long car and place names leave no room for the song, so the station shows alone. In Lucia's helicopter her $1,250,000 stash is what drops.

## Make it yours

Here is one moment under different settings: Jason driving through Downtown at 54 mph, two stars, Flash FM on. Each block is all you would add to `waink-native-discord-presence.ini` (starting from the `full` preset, as in the first), and below it is what Discord shows.

**The full preset**

```ini
[discord]
preset = full
```

```text
Jason · Driving Vapid '70 Ganado at 54 mph · 📍 Downtown, Vice City · 📻 Flash FM · Give Me All Your Luvin' by Madonna
🚨 ★★☆☆☆☆ · 📖 17% · Chapter 1 · 🕖 7:05 pm · ☀️ Clear 70°F · 💵 $0 · 🏦 $12,634 · 💰 $2,480
```

**Just what you are doing and where**

```ini
[discord]
details = {activity}
state = {location}
```

```text
Driving Vapid '70 Ganado at 54 mph
📍 Downtown, Vice City
```

**Now playing**

```ini
[discord]
details = {radio}
state = 🎵 {song}

[display]
radio_format = 📻 {station}

[experimental]
song_format = {title} — {artist}
```

```text
📻 Flash FM
🎵 Give Me All Your Luvin' — Madonna
```

**No emojis, 24-hour clock**

```ini
[discord]
details = {character} · {activity} · {location}
state = {wanted} · {time} · {weather}, {temperature}

[display]
wanted_format = Wanted: {level} of 6
location_format = in {area}
time_format = 24h
```

```text
Jason · Driving Vapid '70 Ganado at 54 mph · in Downtown
Wanted: 2 of 6 · 19:05 · Clear, 70°F
```

**Your own words: labels, vehicle and station names, km/h**

```ini
[discord]
details = {character} · {activity} · {radio}
state = {wanted} · {location}

[display]
vehicle_format = {activity} in a {vehicle} ({speed})
speed_units = kmh

[labels]
driving = Cruising

[vehicles]
0x65A46D35B8A9CFAD = Ganado

[radio]
RADIO_FLASH_FM = Flash FM 🔥
```

```text
Jason · Cruising in a Ganado (87 km/h) · 📻 Flash FM 🔥 · Give Me All Your Luvin' by Madonna
🚨 ★★☆☆☆☆ · 📍 Downtown, Vice City
```

**Story and money**

```ini
[discord]
details = {character} · {progress} · {mission}
state = {money}

[experimental]
mission_format = {chapter} · ✔ {mission}
progress_format = {exact}% complete
```

```text
Jason · 16.83% complete · Chapter 1 · ✔ Building a Life
💵 $0 · 🏦 $12,634 · 💰 $2,480
```

**Songs as the game writes them (short_songs = 0)**

```ini
[discord]
details = {radio}
state = {activity}

[display]
short_songs = 0
```

```text
📻 Flash FM · Give Me All Your Luvin' by MADONNA FT. NICKI MINAJ & M.I.A.
Driving Vapid '70 Ganado at 54 mph
```

**For the benchmark crowd**

```ini
[discord]
details = {activity}
state = {runner} · {upscaler} · {fps}

[display]
fps_format = {fps_output} fps with frame generation
```

```text
Driving Vapid '70 Ganado at 54 mph
larp-more-better 0.8.1 · DLSS RR Balanced · 120 fps with frame generation
```

Any part can go in either line, in any order, with any text around it. A part whose placeholders are all empty is left out with its ` · `, so nothing reads "Wanted" while you are not wanted, and nothing names a station with the radio off.

## Install

1. Copy `waink-native-discord-presence.dll`, and if you want to change settings `waink-native-discord-presence.ini`, into the runner's mods folder:

   | Runner | Mods folder |
   |---|---|
   | Vodka | `mods` beside `vodka.exe`, by default `%LOCALAPPDATA%\VODKA\mods` (or `%LARP_MODS_DIR%`) |
   | Vodka Continued | `mods` beside `vodka-continued.exe`, by default `%LOCALAPPDATA%\Vodka Continued\mods` |
   | larp-more-better | `mods` in its install folder (beside `larp-launcher.exe`) |
   | larp, LarpCity, Dagorhir | `mods` in the runner's folder, or `%LOCALAPPDATA%\larp\mods` |
   | Clancy | `mods` in the runner's folder, or `%LOCALAPPDATA%\clancy\mods` |
   | Darner | `%DARNER_HOME%\mods`, by default `%LOCALAPPDATA%\darner\mods` |
   | VIctory | `%LOCALAPPDATA%\victory\mods` |
   | Mothercore | `%LOCALAPPDATA%\mothercore\mods` |

2. Have the Discord desktop app running, with activity sharing on (*Settings → Activity Privacy*).
3. Start the game. The presence appears within seconds, and goes when the game closes.

To remove it, delete the DLL.

It writes what it does to `waink-native-discord-presence.log` beside the DLL. Look there first if nothing shows. Your own folders show in it as `%USERPROFILE%`, `%LOCALAPPDATA%` and `%APPDATA%`, and your Windows user name inside any other path as `%USERNAME%`, so it is safe to attach to a bug report.

## The in-game menu

Press **Insert** in the game to open the menu. It changes the settings that are a choice or a switch, and each change is written to `waink-native-discord-presence.ini` at once and shown on Discord within seconds (Discord takes one update every four seconds). The foot of the menu shows, live, what your profile says: the two lines and the hover text, with their emoji in colour as Discord shows them. Windows' DirectWrite draws those; it is loaded from System32 the first time the menu draws, not imported, and without it the preview leaves the emoji out.

| Key | Does |
| --- | --- |
| Insert | Opens and closes the menu |
| Q, E | Change the tab: Profile, Display or Extras |
| Up, Down | Move between rows |
| Left, Right, Enter | Change the row |
| Backspace, Escape | Close |

While the menu is open these keys do not reach the game. The mod hooks the keyboard only then, to keep them from it: while the menu is closed it only looks at the Insert key, a few times a frame, and the key reaches the game as usual.

| Tab | Rows |
| --- | --- |
| Profile | Preset, Time played, Picture (Discord's default, box art or icon), Runner on hover, Graphics on hover |
| Display | Clock (as the game, 12- or 24-hour), Speed (as the game, mph or km/h), Temperature (as the game, °F or °C), Short song names, Artist names |
| Extras | Song on the radio, Completion, Chapter, Money (the experimental parts), Song list (the catalogue), Debug log |

Choosing a preset in the menu comments out the experimental lines (`; money = 1`), so the preset decides them again. The lines' templates and the names stay in the settings file, to edit by hand; those are read when the game starts. `[advanced] menu_key` picks another key (a [Windows virtual-key number](https://learn.microsoft.com/windows/win32/inputdev/virtual-key-codes), 36 for Home), and `0` leaves the menu off. Like x3GPS's, the menu is a panel laid over the game's window, not drawn into the game's frames, so a recording of the game alone does not show it.

## Settings

Every setting is in [`config/waink-native-discord-presence.ini`](config/waink-native-discord-presence.ini), with what it does. Each has a default, so the file is optional: delete a line, or the whole file, to use the default.

### `[discord]`: the two lines and the art

| Setting | Default | |
|---|---|---|
| `preset` | `standard` | `simple`, `standard`, `detailed`, `full` or `xbox` (see [Presets](#presets)); the settings below go over it |
| `details` | `{character} · {activity} · {location} · {radio}` | the first line (simple: `{character} · {activity}`; xbox: none) |
| `state` | `{wanted} · {progress} · {mission} · {time_icon} {time} · {weather_icon} {weather} {temperature} · {money}` | the second line (simple: `{location}`; xbox: none) |
| `large_image` | empty | empty for the picture Discord shows by itself; `cover` (the game's box art), `logo` (its icon) or an `https://` URL |
| `large_text` | `{runner} · {resolution} · {preset} · {upscaler} · {framegen} · {fps}` | shown on hovering over the picture, so only with a `large_image` (simple and xbox: none) |
| `small_image`, `small_text` | empty | a second, small picture in the corner of the art, and its hover text |
| `elapsed` | `1` | show the time since the game started |
| `client_id` | `1445160676522856458` | Discord's own *Grand Theft Auto VI* application |

### `[display]`: how each part reads

| Setting | Default | |
|---|---|---|
| `wanted_format` | `🚨 {stars}` | `{stars}` ★★★☆☆☆, `{level}` the number |
| `wanted_stars` | `6` | how many stars `{stars}` draws |
| `location_format` | `📍 {location}` | `{location}` "Rockridge, Vice City", `{area}` "Rockridge", `{region}` "Vice City" |
| `vehicle_format` | `{activity} {vehicle} at {speed}` | in a vehicle, moving |
| `idle_format` | `{activity} in {vehicle}` | in a vehicle, stopped (`[labels] idling`) |
| `speed_format` | `{speed} {unit}` | `54 mph` |
| `speed_units` | `auto` | `auto` (the game's own setting), `mph` or `kmh` |
| `time_format` | `auto` | `auto` (the game's own setting), `12h` (6:43 pm) or `24h` (18:43) |
| `temperature_format` | `{temperature}{unit}` | `70°F` |
| `temperature_units` | `auto` | `auto` (as the game shows it), `f` or `c` |
| `radio_format` | `📻 {station} · {song}` | while the radio is on |
| `short_songs` | `1` | shorten songs and podcast episodes to fit (see [below](#experimental-money-mission-completion-and-the-song)); `0` shows them as the game writes them |
| `artist_case` | `title` | `title` puts the game's all-capitals artists in ordinary capitals; `as_is` leaves them |
| `title_max` | `40` | a title longer than this many bytes is cut at a word (`0`: no limit) |
| `fps_format` | `{fps} fps` | `{fps}` the game's own frame rate, `{fps_output}` that times frame generation |
| `weapon_format` | `{action} {weapon}` | a weapon in hand: `Brandishing a shotgun` |
| `gaming_format` | `Playing {game}` | on the console at home: `Playing DeZombifier`; `{activity}` is the label alone, `Playing video games` |
| `tv_format` | `Watching {channel}` | at a TV: `Watching Megamundo`; `{activity}` is the label alone, `Watching TV` |
| `show_runner` | `1` | `0` leaves out `{runner}`, `{runner_name}` and `{runner_version}` |
| `show_graphics` | `1` | `0` leaves out `{resolution}`, `{preset}`, `{upscaler}`, `{framegen}` and `{fps}` |

### `[experimental]`: read from the game's engine, on build 1.0.2.1

The presets turn these on and off: `detailed` turns on the song, completion and chapter, `full` the money too. Written in the settings, they go over the preset.

| Setting | Default | |
|---|---|---|
| `money` | `0` | wallet, bank and stash |
| `money_format` | `💵 {pocket} · 🏦 {wallet_total} · 💰 {safe}` | also `{money}`, `{wallet}`, `{bank}` |
| `progress` | `0` | completion, as the pause menu shows it |
| `progress_format` | `📖 {percent}%` | `{percent}` rounded as the menu does, `{exact}` to two places |
| `mission` | `0` | the chapter, and the last mission done |
| `mission_format` | `{chapter}` | `{chapter} · ✔ {mission}` adds the mission |
| `song` | `0` | the song or podcast episode playing |
| `song_format` | `{title} by {artist}` | `{title_full}` and `{artist_full}` are the game's own, unshortened |
| `catalogue` | `0` | keep a list of the stations, songs and episodes you hear |

### Names

Each of these sections maps what the game calls something to what is shown. Add a line to name something new or rename it; the built-in names need no line.

| Section | Key | Example |
|---|---|---|
| `[labels]` | `menus`, `loading`, `paused`, `wasted`, `on_foot`, `driving`, `flying`, `boating`, `riding`, `cycling`, `on_train`, `idling`, `running`, `sprinting`, `climbing`, `sitting`, `sleeping`, `working_out`, `tv`, `gaming`, `swimming`, `diving`, `skydiving`, `parachuting`, `camera`, `phone`, `fishing`, `binoculars`, `flashlight`, `brandishing`, `armed` | `driving = Cruising` |
| `[weapons]` | `0x` and the weapon's hash, or `GROUP_` and a weapon group | `GROUP_SHOTGUN = a shotgun` |
| `[scenarios]` | `0x` and the hash of what the player is in the middle of | `0x40AE8C07 = Relaxing on the sofa` |
| `[weather]` | the weather type's name, or `0x` and its hash | `HIGHPRESSURE = Clear` |
| `[radio]` | `RADIO_` and the station's name, or `0x` and its hash | `RADIO_FLASH_FM = Flash FM` |
| `[vehicles]` | `0x` and the model's 64-bit hash | `0x65A46D35B8A9CFAD = Ganado` |
| `[characters]` | `0x` and the player model's hash | `0x072B3FF4 = Jason` |
| `[songs]`, `[artists]` | the title or artist as the game writes it, any case | `Under Me Sleng Teng Version = Sleng Teng` |

With `[advanced] debug = 1` the log names the hash of each weather type, station, vehicle, weapon and character the mod meets, so any of them can be added.

### `[runner]`, `[graphics]` and `[advanced]`

| Setting | Default | |
|---|---|---|
| `[runner] name` | `auto` | finds the runner; or `vodka`, `larp`, `larp-more-better` (or `lmb`), `LarpCity`, `Dagorhir`, `Clancy`, `Darner`, `VIctory`, `Mothercore`, `XCL`; any other text is shown as written |
| `[runner] version` | empty | shown instead of the version found |
| `[runner] settings` | empty | the runner's settings file, if it is not where the runner keeps it |
| `[graphics] resolution`, `preset`, `upscaler`, `framegen` | empty | empty reads them from the runner; written, they show as written |
| `[advanced] debug` | `0` | write what the mod sees to `waink-native-discord-presence.log` |
| `[advanced] menu_key` | `45` | the key that opens the [in-game menu](#the-in-game-menu), a Windows virtual-key number (45 Insert, 36 Home); `0` for no menu |
| `[advanced] tick_natives` | three natives | the natives detoured to run on the game's script thread (see [How it works](#how-it-works)) |

### Placeholders

| Placeholder | Example | |
|---|---|---|
| `{character}` | `Jason` | |
| `{activity}` | `Driving Vapid '70 Ganado at 54 mph`, `Idling in Vapid '70 Ganado`, `On foot`, `Paused` | in a vehicle, `vehicle_format` or `idle_format` |
| `{action}` | `Driving`, `Idling` | the word alone |
| `{vehicle}`, `{vehicle_name}` | `Vapid '70 Ganado` | |
| `{weapon}` | `a shotgun` | with a weapon in hand |
| `{speed}`, `{speed_value}` | `54 mph`, `54` | while moving |
| `{location}`, `{area}`, `{region}` | `📍 Rockridge, Vice City`, `Rockridge`, `Vice City` | |
| `{wanted}`, `{wanted_level}` | `🚨 ★★★☆☆☆`, `3` | while wanted |
| `{time}`, `{time_icon}`, `{hour}`, `{minute}` | `7:05 pm`, `🕖`, `19`, `05` | the clock face is the one nearest the time |
| `{weather}`, `{weather_icon}` | `Clear`, `☀️` | `🌙` for clear skies from 8 pm to 6 am |
| `{temperature}`, `{temperature_value}` | `70°F`, `70` | |
| `{radio}`, `{station}` | `📻 Flash FM · Give Me All Your Luvin' by Madonna`, `Flash FM` | while the radio is on |
| `{song}`, `{title}`, `{artist}` | `Give Me All Your Luvin' by Madonna`, `Give Me All Your Luvin'`, `Madonna` | with `song = 1` |
| `{title_full}`, `{artist_full}` | `Give Me All Your Luvin'`, `MADONNA FT. NICKI MINAJ & M.I.A.` | with `song = 1`, as the game writes them |
| `{progress}` | `📖 17%` | with `progress = 1` |
| `{mission}`, `{mission_name}`, `{chapter}` | `Chapter 1`, `Building a Life`, `Chapter 1` | with `mission = 1`; `{mission}` is `mission_format` |
| `{money}`, `{pocket}`, `{wallet}`, `{bank}`, `{safe}`, `{wallet_total}` | `💵 $0 · 🏦 $12,634 · 💰 $2,480`, `$0`, ... | with `money = 1` |
| `{runner}`, `{runner_name}`, `{runner_version}` | `larp-more-better 0.8.1`, `larp-more-better`, `0.8.1` | |
| `{resolution}`, `{preset}`, `{upscaler}`, `{framegen}` | `3840×2160`, `High End PC`, `DLSS RR Balanced`, `DLSS FG 2x` | |
| `{fps}`, `{fps_value}` | `60 fps`, `60` | while playing |

The clock, speed and temperature alone change Discord at most every 30 seconds, because Discord takes few updates, so they can be a little behind.

### Where the graphics settings come from

| Runner | Read from |
|---|---|
| larp-more-better | the `lmb.toml` it was started with (`--config`): resolution, preset, upscaler and mode, ray reconstruction, frame generation. Changes made in its F10 menu show within seconds. |
| Vodka, larp, LarpCity, Dagorhir | `data\7952987A\settings.ini` (upscaler, mode, frame generation), with any `LARP_*` variable over it, and `LARP_RESOLUTION` |
| Clancy | the same with `CLANCY_*` |
| Darner, VIctory | the `DARNER_MENU_*` / `VICTORY_MENU_*` settings its F1 menu keeps, including its quality preset |
| others | the game window's size |

The resolution falls back to the size of the game's window when the runner does not say. The fps is measured in the game: it counts the game's frames.

### Characters

Characters are told apart by the hash of the player's model. Jason (`0x072B3FF4`) and Lucia (`0xD058819F`) are built in. To add one, turn on `[advanced] debug = 1`, play as them, find `character 0x…` in the log, and add a line under `[characters]`:

```ini
[characters]
0x12345678 = Mandy
```

### Location

GTA VI has no native that names the zone you are in, so the mod places you itself: it takes the player's position and names the district that most of the nearest landmarks are in. The landmarks are *GTA VI Landmarks Data* by [gtadb.org](https://map.gtadb.org) and its contributors (CC BY 4.0): 1,375 places in 60 districts, placed by the community, so the district is a good guess, not the game's own word. Near a border it can name the district next door, and far from any landmark (out at sea) it shows nothing.

### Weather

The game has 168 weather types. Fifteen have names everyone knows (`SUNNY`, `RAIN`, `HIGHPRESSURE`...). The rest are variants whose names are not known, but each has the same parameters as one of the named ones, so the mod names it after that one. The variants are all dry: they match `HIGHPRESSURE`, `SUNNY`, `OVERCAST` or `OVERCASTDARK`, except three `HURRICANE` ones; rain comes as the named rain types. `HIGHPRESSURE`, the settled clear weather the game's weather app calls "High pressure", shows as `Clear`. Over a change of weather it shows the weather that is more than half there.

The temperature is the game's own, `_GET_WEATHER_TYPE_TEMPERATURE`: the time-cycle's temperature for the weather at the clock's time of day, so it warms through the day and cools at night. Over a change of weather it moves from one type's temperature to the next as the weather does. It shows in °F or °C as the game's own setting does (`_SHOULD_USE_METRIC_TEMPERATURE`), unless `[display] temperature_units` says otherwise.

### Vehicle

`GET_ENTITY_MODEL` gives the vehicle's model, and the mod names it from x3Vice's list of 327 vehicles (`Vapid '70 Ganado`). No native gives the name the game shows, so a vehicle not on the list shows without a name (`Driving at 54 mph`), until it is named under `[vehicles]`. The speed is `GET_ENTITY_SPEED`. What you are doing follows the sort of vehicle: the game's own `IS_THIS_MODEL_A_...` checks tell helicopters and planes (`Flying`), boats, jet skis and kayaks (`Boating`), motorbikes and quad bikes (`Riding`), bicycles (`Cycling`) and trains (`On a train`) from cars (`Driving`).

### On foot

On foot, the mod asks the game what the player is doing, in this order, and shows the first that holds: skydiving (`IS_PED_IN_PARACHUTE_FREE_FALL`), parachuting (`GET_PED_PARACHUTE_STATE`), diving (`IS_PED_SWIMMING_UNDER_WATER`, with scuba gear or without), swimming, climbing a wall or ladder or vaulting (`IS_PED_CLIMBING`, `_IS_PED_CLIMBING_LADDER`, `IS_PED_VAULTING`), taking photos with the phone (`_IS_CELL_CAM_ACTIVE_FOR_PED`), fishing and using binoculars (`_IS_WEAPON_A_FISHING_ROD` and `_IS_WEAPON_BINOCULARS` on what is in hand), working out (the kettlebell, bench press and deadlifts all run task 141, `GET_IS_TASK_ACTIVE`, for half a minute and more; other animations run it for a second or two, so it counts once it has run for 5 seconds), a weapon in hand (`GET_CURRENT_PED_WEAPON`), on the phone, watching TV (the channel from the TV's own prompt, `TV (Megamundo)`, read with `_UI_PROMPT_GET_ACTIVE_PROMPT_TEXT`), sleeping (in bed, by its scenario or `_IS_PED_LYING_DOWN`), sitting (in a chair or on a sofa, by the scenario the game puts the player in, `_GET_SCENARIO_TYPE_OF_POINT_PED_IS_USING`), and sprinting or running (`IS_PED_SPRINTING`, `IS_PED_RUNNING`). The argument each native takes was read from its code in the game, and the offline test checks each is where it was read.

A weapon shows by its group, the game's own (`GROUP_SHOTGUN` reads `a shotgun`), until it is given a name of its own under `[weapons]` by its hash, which the log names with `debug = 1`. One whose name has "flashlight" in it shows as `Using a flashlight`.

Swimming, diving, the phone, running, sprinting, climbing a ladder, sitting, the TV, the console, sleeping in bed and working out have been checked in the game. Playing the console at home shows as `Playing DeZombifier`, the game picked in its menu (`Console (DeZombifier)`), or `Playing video games` when it was not seen: the console game puts the player in a nameless character of its own, with its own clock, weather and money, so while it runs the card keeps the story character and how their world was. Other seats (a bench, a bar stool) may be scenarios of their own: with `debug = 1` the log names each scenario met, and `[scenarios]` gives any of them words of its own. It also names what the game reports at other pastimes (scenario, schedule activity, sports, minigame, what is in hand, and every task the player is running), to find what each looks like.

### Radio

`GET_PLAYER_RADIO_STATION_INDEX` and `GET_RADIO_STATION_NAME` give the station, which the game hashes from `RADIO_` and the station's audio name (`RADIO_FLASH_FM`). All 23 stations are named, AfroBank FM to the talk stations, and so is the Media Player (`RADIO_MEDIA_PLAYER`), the last station of the game's list, which is where the podcasts play. The station shows in a vehicle and on foot with headphones on, and not once the radio is switched off: `GET_PLAYER_RADIO_STATION_INDEX` keeps the station a vehicle was last tuned to, so the mod asks `_GET_ENTITY_RADIO_IS_ON` and `_GET_LOCAL_PLAYER_RADIO_IS_ON` whether the vehicle's radio or the headphones are on. The song is experimental, see below.

## Experimental: money, mission, completion and the song

`[experimental] money = 1`, `mission = 1`, `progress = 1` and `song = 1` read the wallet, bank and stash balances, the last mission done and the completion percentage from the game's engine. No native gives these. The engine functions they need were found by Alexr03's [x3Vice](https://github.com/Alexr03/x3Vice) on build **1.0.2.1**. The mod checks each function's bytes first and leaves the feature off on any other build, so on another build it is just off, never a crash. Which amount is the wallet, the bank and the stash has not been checked against the in-game HUD yet. Missions and their chapters are named from x3Vice's mission list. The game keeps the last mission you finished (the one in the save's name), not one under way, so by default only its chapter shows; `mission_format = {chapter} · ✔ {mission}` adds the mission, marked done. Completion is the game's "Total Progress Made" stat (the name is from x3Vice's stat list), which the pause menu rounds: it held 16.83 while the menu read 17%.

The song is what the radio wheel shows, read the way the game's own `_FIND_ENTITY_RADIO_SONG_TEXT` and `_FIND_ENTITY_RADIO_ARTIST_TEXT` natives get it. Those take a vehicle, so the mod asks the same engine functions from the station instead, which also works on foot with headphones. The station's track gives the text labels of its song and artist, `<id>S` and `<id>A`, and the game's text tables give the text. A station that plays one long mix (Radio On-U) still names each song, because the id comes from the track's markers at the time it has played to. For a podcast the two are the episode and the show. Idents, DJ links and adverts have no text, so the station shows alone while they play.

To fit Discord's 128 bytes the song is shortened by rules, which work on every song and episode with no list kept: the lead artist (`MADONNA FT. NICKI MINAJ & M.I.A.` shows as `Madonna`), the game's all-capitals artists in ordinary capitals (`José Luis Rodríguez`; acronyms such as `M.I.A.`, `DJ` or `A$AP` stay), the title less what follows it in brackets (`Run No More (A Vuo Mo)` is `Run No More`) or a ` - Remastered` style suffix, and a podcast's `Episode #402 - Family` as `#402 Family`. A title still over 40 bytes is cut at a word. `[display] short_songs = 0` shows them as the game writes them, and `[songs]` and `[artists]` name any the rules do not suit. `{title_full}` and `{artist_full}` are always the game's own text, and the catalogue keeps that.

`[experimental] catalogue = 1` keeps a list of what you have heard in `waink-native-discord-presence-catalogue.tsv` beside the DLL: each station once, and each song or podcast episode once, with when it was first met, the station, the title and artist as the game writes them, and the number of their text labels (`7031` for `7031S` and `7031A`) with the labels' hashes. The file is tab-separated, so a spreadsheet opens it, and it is kept across sessions: what it holds already is not written again.

## Known issues

- **Some antivirus programs flag the DLL.** A few antivirus engines, Windows Defender among them, flag it as a trojan or an unwanted program. These are guesses by machine-learning models, not matches with known malware. The DLL does things such models look for: it hooks the game's code and reads its memory to find what you are doing, it watches the keyboard for the menu's key, and it talks to another program (Discord) through a pipe; and it is new, unsigned and has few users. It does not connect to the internet (its one connection is the local pipe to the Discord app) and writes only its own files beside the DLL. Each release's build attestation proves its DLL was built by GitHub Actions from the public source in this repository, with nothing added or changed on the way, so it does exactly what the code here does, which anyone can read ([check a release, or build it yourself](#builds-you-can-check)).
- **Fixed in 0.4.0: stuck on "In menus" with the VISE mod loader** ([#1](https://github.com/890uhjwg/waink-native-discord-presence/issues/1)). [VISE](https://github.com/letilav0/VISE) runs the game's scripts from its own code, and up to 0.3.2 the mod did not recognise their calls as the game's, so Discord showed "In menus" the whole time. VISE also hooks functions the money, mission, completion, song and pause flag read, and the mod turned all of them off. From 0.4.0 it calls those functions through VISE's hooks, as the game does, and only a function another mod has actually rewritten turns off the one feature that needs it (the log says which).

## How it works

The runner loads every DLL in its mods folder before the game starts. This one then:

1. **Finds the game.** It waits for the runner to map the game's image into its process (on larp-more-better a `larp-image-….dll`, about 185 MB on 1.0.2.1), then tells it from other large modules by its natives.
2. **Finds the script natives by their hashes,** without a hardcoded address. Each native's handler starts with a check of its argument count (`cmp dword [rcx+10h], 0`) and, on failure, jumps to code that loads its 64-bit hash. Scanning the game's function table for that shape finds all of them (6,829 on 1.0.2.1), along with the lock the game takes around native calls. The same scan works on any build. The method is VISE's, as used by x3Vice.
3. **Runs on the game's script thread.** Natives must be called from the thread that runs the game's scripts. The mod detours three natives the scripts call every frame (`IS_CONTROL_JUST_PRESSED`, `IS_CONTROL_PRESSED`, `IS_SCREEN_FADED_OUT`). Four times a second, when one is called from the game's own code, it reads the player's index, character, wanted level, position, whether they are dead or in a vehicle (and which, and how fast), loading and fade state, the clock, the weather and its temperature, and the radio station. A native can be detoured only once, so these three were picked because no x3 mod, PandaMart or VISE plugin is known to take them. They can be changed in `[advanced]`.
4. **Knows when the game is paused.** The scripts stop while the game is paused, so a gap in those calls means paused or loading.
5. **Tells Discord.** It sends the activity through `\\.\pipe\discord-ipc-N`, at most once every four seconds and only when something changed, and reconnects if Discord restarts.

Every call into the game is guarded. A native that faults is never called again, and the game's lock is released so the game goes on.

## Building

Visual Studio 2022 (C++ desktop workload) and CMake 3.24+:

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DNRP_GAME_EXE="D:\path\to\game_scarlett_master.exe"
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

`build\Release` then holds `waink-native-discord-presence.dll` and `waink-native-discord-presence.ini`.

- `unit_tests`: templates, the presence, Discord's messages, the settings file and the menu's edits of it, runner detection on made-up runners, the location lookup, weather naming, vehicle names, and the detour on a function of its own.
- `offline_scan <exe>` (run by ctest when `NRP_GAME_EXE` is set): the native scan and lock finder on the game's exe from disk. It checks them against the addresses the x3 mods hardcode for 1.0.2.1, and checks the engine functions' bytes and where the weather table is found.
- `inspect_game [seconds]`: a read-only look at a running game from outside it. It shows the runner and its settings as the mod would see them, the natives and whether other mods detour them, the engine table, and then the pause flag and the player as you play.
- `presence_demo [seconds]`: sets a sample presence on your Discord profile for some seconds, then clears it.
- `menu_preview <settings.ini> <out.bmp> [tab] [row] [scale%]`: draws the in-game menu's panel into an image, to see its layout without the game.

### Builds you can check

Releases are built by GitHub Actions ([`.github/workflows/build.yml`](.github/workflows/build.yml)) from the tagged commit, in the open; no one uploads a DLL by hand. Each release carries:

- `SHA256SUMS`, the checksum of each file, and `BUILD-INFO.txt`, the commit, the workflow run and the compiler version it was built with;
- notes with the install steps and the changes since the release before, one line per commit, written by [`tools/release_notes.ps1`](tools/release_notes.ps1);
- a signed record of where the DLL came from (a build provenance attestation), which anyone can check against this repository:

  ```sh
  gh attestation verify waink-native-discord-presence.dll --repo 890uhjwg/waink-native-discord-presence
  ```

The build is reproducible: the same commit built with the same MSVC version gives the same bytes, wherever and by whoever it is built, and the workflow checks this on every run by building twice in different folders. The DLL holds nothing of the machine or the person that built it: no build time (`/Brepro` puts a hash of the contents in its place), no file paths, no debug-file path and no record of the tools (`/emittoolversioninfo:no`). To check a release yourself, check out its commit and, with the compiler version `BUILD-INFO.txt` names:

```sh
cmake -S . -B build -A x64
cmake --build build --config Release
```

then compare `build/Release/waink-native-discord-presence.dll` with `SHA256SUMS`.

## Credits

- [Alexr03](https://github.com/Alexr03)'s x3 mods ([x3GPS](https://github.com/Alexr03/x3GPS), [x3Vice](https://github.com/Alexr03/x3Vice), x3QoL and the rest, MIT) showed how a DLL hooks the game with no framework. The 1.0.2.1 engine addresses, the mission list, vehicle names and stat names come from x3Vice. `src/vehicles.inc` is made from its names by `tools/make_vehicles.py`.
- The native scan follows VISE's (MIT).
- Native names and hashes are from the GTA VI NativeDB (CC BY 4.0).
- The landmarks that place you in a district are *GTA VI Landmarks Data* by [gtadb.org](https://map.gtadb.org) and contributors (CC BY 4.0), as carried by x3Vice. `src/places.inc` is made from them by `tools/make_places.py`.

Not affiliated with Rockstar Games, Take-Two or Discord. *Grand Theft Auto VI* and its art belong to Rockstar Games; the art shown is served by Discord for its own application.

## Licence

MIT, see [LICENSE](LICENSE).
