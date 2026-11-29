# Tessera Cinema

A portrait-oriented cinema discovery and playback plugin for Tessera.

## Goals

- Browse movie releases and a searchable movie catalogue.
- Show movie artwork and metadata.
- Use Home Assistant entity selectors for the target `media_player` and optional playback script; do not hardcode entity IDs.
- Hand off playback through a selected Home Assistant player, with DLNA/UPnP-compatible direct media URLs where supported.
- Keep provider authentication and stream resolution outside the Tessera UI. A catalogue metadata source (for example TMDB) is not itself a playback source.
- Design the interface for a portrait 480×800 display.

## Important playback constraint

A Filmix account or website page URL is not automatically a DLNA media URL. Playback requires a compatible, authorized direct stream URL and a receiver that supports its media format and transport. The plugin must report unsupported playback rather than pretending that a page URL is playable.

## Development status

Initial repository scaffold. The plugin manifest, Tessera SDK integration, Home Assistant contract, and build/test workflow must be verified against the actual Tessera SDK before a release is considered functional.

## Planned milestones

1. Inspect and pin the supported Tessera plugin SDK/API version.
2. Add a minimal plugin that builds and renders in the official preview.
3. Implement portrait catalogue UI and movie details.
4. Add dynamic Home Assistant player/script configuration.
5. Add playback handoff with capability/error reporting.
6. Document setup and test on the target display and Android TV receiver.
