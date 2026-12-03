# HomeView

Your Home Assistant's lights, switches, thermostats, covers, media players,
locks, scenes, and buttons as tiles, sorted by floor and room the way Home
Assistant sorts them, in a window and in the Omarchy bar. It follows the
Omarchy theme and language.

![HomeView with tiles grouped by floor and room](screenshot.png)

- **Bar icon**: a house that fills with the theme's accent color while
  something on its tiles is on, and turns the urgent color when Home
  Assistant can't be reached. Click it for the small view with the tiles
  you picked for the bar; right-click it to open HomeView.
- **Window**: every tile you picked for it, under floor and room headings,
  with brightness sliders, thermostat targets, cover and media buttons.
  Tiles can be wide. **G** switches between rooms and your own order.
- **Single lights**: right-click a room's lights (a Hue room or any light
  group) for each of its lights, with its own switch and brightness. This
  works in both views.
- **Several homes**: home, office, a holiday flat. Click the name next to
  HomeView (or **H**), or the title of the bar's view, for every Home
  Assistant you added; each has its own connection and tiles, and both
  views always show the same one.
- **Your layout**: both views have their own tiles. Add, remove, and
  reorder them in either place: in the window with **E** (or **B** for the
  bar's tiles), in the small view with the pencil.

![The lights of a room, opened with a right-click](members.png)

## What it shows

HomeView asks Home Assistant what each entity is and leaves out what a
dashboard leaves out, so nothing has to be sorted by hand:

- Floors, areas, and names come from Home Assistant's registries.
- Entities marked as configuration or diagnostics, hidden, or disabled are
  left out, as are the bridge's and other service devices' own controls
  (permit join, restart, backups) and technical domains such as updates.
- The first time Home Assistant answers, both views get tiles to start
  with: rooms' lights, thermostats, scenes, scripts and buttons, covers,
  media players, and locks. *Add tile* (**A**) lists the rest, with
  settings and diagnostics behind a checkbox.

## Install

```sh
git clone https://github.com/KushPaffer/homeview && homeview/bin/install
homeview bar install   # optional: the icon in the Omarchy bar
```

The bar icon is also an Omarchy plugin of its own,
[omarchy-homeview](https://github.com/KushPaffer/omarchy-homeview):
`omarchy plugin add https://github.com/KushPaffer/omarchy-homeview --enable`
does the same as `homeview bar install` and updates with
`omarchy plugin update`.

It needs Qt 6 (base, declarative, wayland, websockets), all available in
Omarchy. It runs on any Wayland or X11 desktop; the bar icon is Omarchy's.

## Setup

Open HomeView, enter Home Assistant's address (for example
`http://homeassistant.local:8123`), and paste a long-lived access token:
in Home Assistant, *Profile › Security › Long-lived access tokens ›
Create token*.

To add another Home Assistant, open the list of homes and pick *Add
home…*. Each home can have its own name in HomeView (many Home
Assistants are just called "Home"); *Rename or remove…* changes it.

## How it talks to Home Assistant

- **REST API** for states (`/api/states`) and for switching
  (`/api/services/…`), every 3 seconds while the window or the bar's view is
  open and every 20 seconds for the bar icon otherwise.
- **WebSocket API**, once every 10 minutes, for the entity, device, area,
  and floor registries, which only it has. They are cached in
  each home's `registry.json`.

Each home's token is stored in `~/.config/homeview/homes/<id>/config.json`,
readable only by you, and is only ever sent to the address you entered: a redirect to
another host, scheme, or port is refused. Answers are size-limited (32 MiB
for states and registries, 64 KiB for a switch's answer) and time out
after 8 seconds (10 for the registries). Lists are capped while they are
read, so nothing longer is ever held or sorted: at most 10,000 entities,
64 members per group, and 20,000 registry entries, 5000 devices, 500 areas,
and 100 floors. Over `http://` the token crosses your
network unencrypted, as with Home Assistant's own app; use `https://` if Home
Assistant is reachable from outside it.

## Keys

| Key | What |
| --- | --- |
| R | Refresh now |
| G | Rooms or your own order |
| H | Switch home, or add one |
| E | Edit tiles (window) |
| B | Edit the bar view's tiles |
| A | Add a tile |
| O | Open Home Assistant in the browser |
| S | Connection settings |
| ? | Show or hide shortcuts |
| Q | Quit |

Right-click a room's lights for its single lights. Unlocking a lock always
takes a second click.

## Command line

```sh
homeview status --json [--view popup|window]
homeview entities --json [--all] [<filter>]
homeview call <entity> toggle|on|off|brightness <0-100>|temperature <deg>|open|close|stop|playpause|next|previous|lock|unlock|run
homeview tiles <popup|window> list|add|remove|move|size ...
homeview homes [use <id>|add [--url <address>]|remove <id>|name <id> [<name>]]
homeview skill install    # agent skill for Claude Code
```

`status`, `entities`, `call`, `tiles`, and `setup` act on the selected home,
read once when the command starts; `--home <id>` names another. The bar icon
always passes the home it shows, so a click never reaches a home you just
switched away from.

## License

MIT
