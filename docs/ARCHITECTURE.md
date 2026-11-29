# Architecture and verified constraints

## Tessera plugin contract

A plugin is a folder with a `tessera-plugin.yaml` manifest, `plugin.yaml` ESPHome package, C++ component, translations, README and changelog. The Home Assistant app performs declared fetches; the ESP32 screen receives mapped JSON and draws it. The screen does not make arbitrary internet requests itself.

The current upstream plugin API is 0.29 on Tessera's development branch. The official plugin repository documents the contract and provides validation/preview tools:
- https://github.com/MaxGramser/tessera-plugins
- https://github.com/MaxGramser/tessera-plugins/blob/main/AGENTS.md
- https://github.com/MaxGramser/tessera-plugins/blob/main/docs/MAKING_A_PLUGIN.md
- https://github.com/MaxGramser/tessera-plugins/blob/main/docs/MANIFEST.md
- https://github.com/MaxGramser/tessera-plugins/blob/main/docs/FIRMWARE_API.md
- https://github.com/MaxGramser/tessera-plugins/blob/main/docs/FETCH.md

## Existing built-in Cinema plugin

Tessera already has a plugin named `cinema` in the upstream plugin repository. It uses TMDB to show films currently in cinemas, upcoming films and popular films as poster cover-flow. It is not a Filmix browser or Android TV launcher. This project therefore uses a distinct plugin id, `tessera_cinema`, and should reuse only verified patterns, not conflict with the built-in plugin.

## Playback boundary

- Tessera screen displays catalogue metadata and receives user taps.
- Home Assistant is the control bridge.
- The player entity is selected dynamically in the tile's settings using a manifest option of kind `entity` and domain `media_player` (supported since plugin API 0.15).
- Playback is requested with a declared Home Assistant action/service, using the selected entity at runtime.
- A DLNA receiver must receive a direct media URL and a compatible media format. A Filmix website page, account URL, or login page is not equivalent to a stream URL.
- If the configured Home Assistant integration cannot supply a playable direct URL, show a clear unavailable/unsupported state; do not claim playback succeeded.

## Display

The requested target is a 480×800 portrait display. Tessera's grid orientation is configured in the screen editor; portrait support is not established by inventing a fixed panel driver resolution. Layout should adapt to actual tile width/height supplied by `TileContext`, using Tessera sizing helpers and theme roles.
