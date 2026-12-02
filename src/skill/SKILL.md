---
name: homeview
description: Read and switch the user's Home Assistant through the homeview command (lights, switches, thermostats, covers, media players, locks, scenes, sensors), and change which tiles the HomeView window and its Omarchy bar view show. Use when asked to turn something on or off at home, check a sensor or temperature, run a scene, or rearrange HomeView's tiles.
---

# HomeView

`homeview` talks to the user's Home Assistant with a token it stores itself;
never ask for or print the token.

```sh
homeview status --json [--view popup|window]   # the tiles of a view and their states
homeview entities --json [<filter>]            # every entity: id, name, domain, kind, state
homeview call <entity> <action> [value]        # see actions below
homeview tiles <popup|window> list --json
homeview tiles <popup|window> add <entity> [index]
homeview tiles <popup|window> remove <entity>
homeview tiles <popup|window> move <entity> <index>
homeview tiles window size <entity> <normal|wide>
homeview homes --json                          # every Home Assistant added: id, title, url, current
homeview homes use <id>                        # switch; every command above uses the current one
```

With several homes (home, office), check `homeview homes --json` before
switching anything, and say which home you switched in. Switch back to the
one that was current when you are done.

Actions: `toggle`, `on`, `off`, `brightness <0-100>` (lights),
`temperature <degrees>` (thermostats), `open`, `close`, `stop` (covers),
`playpause`, `next`, `previous` (media players), `lock`, `unlock`, `run`
(scenes, scripts, buttons).

- Find the entity with `homeview entities --json <word>` before switching
  anything; names are what the user calls things.
- Ask before `unlock` or opening a garage door or other entrance, every time.
- Every command exits 0 or 1; errors go to stderr. `status` prints its JSON
  even when Home Assistant is down, with `online: false` and an `error`.
- "popup" is the small view the bar icon opens, "window" the app. Both
  re-read the layout file on their own; no restart needed.
