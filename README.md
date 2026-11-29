# Tessera Cinema

A portrait-first movie catalogue and playback handoff plugin for Tessera + Home Assistant.

## What it will do

- Browse popular, new and upcoming films; search the catalogue.
- Show posters, titles, release dates, ratings and film details.
- Let the user choose the Home Assistant `media_player` entity in the tile settings (dynamic entity picker, never a hardcoded entity id).
- Hand off playback to a compatible Android TV / Google TV / DLNA receiver through Home Assistant.
- Fit a 480×800 portrait screen while adapting to the actual tile dimensions Tessera supplies.

## Important playback constraint

A Filmix account or website page URL is not automatically a DLNA media URL. A receiver generally needs a compatible direct media URL and supported format. The plugin will use a user-configured Home Assistant integration/script as the playback bridge and must show a clear error when no playable URL is available. It will not pretend that a login or webpage URL is a stream.

## Tessera compatibility

Tessera already has a built-in plugin named `cinema`, which shows TMDB cinema releases as poster cover-flow. It is not a Filmix catalogue or TV launcher. This project has its own id, `tessera_cinema`, and follows the official plugin contract documented in [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) and [AGENTS.md](AGENTS.md).

## Development status

<badge>Scaffold</badge> Repository initialized; verified upstream API and plugin patterns documented. The actual component and playback flow are not implemented or build-tested yet.

## Planned milestones

1. Implement a minimal manifest/component using the official template and current API.
2. Build and render it with upstream `tools/check.py` and `tools/preview.py`.
3. Add portrait catalogue UI and film details.
4. Add dynamic player selection and Home Assistant playback handoff.
5. Test a real compatible direct stream on the Android TV / DLNA receiver.
