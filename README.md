# Filmix for Tessera

A native Filmix plugin for Tessera touch screens. The plugin id is `filmix`; this repository is the standalone source used by Tessera's **Add with a link** flow.

## What runs where

- Filmix sign-in, search, catalogue browsing, title/player-data requests, translations, series entries, quality parsing and stream URL resolution run on the JC4880P443 panel.
- The Filmix username and password are entered on the panel. The password is masked, sent only for the sign-in request and is not stored in NVS or logged. Session cookies are kept in RAM.
- Home Assistant is used only to enumerate available `media_player` entities and to send play, pause and stop actions to the selected player.
- No Filmix credentials or session cookies are sent to Home Assistant. No Filmix proxy or separate server is used.

## Install through Tessera

1. Open Tessera in Home Assistant and go to **Plugins**.
2. Choose **Add with a link**.
3. Enter `https://github.com/neos1234/Tessera-Cinema`.
4. Select the JC4880P443 screen and apply. Tessera builds the plugin into that screen's firmware.
5. Open the Filmix card on the panel and enter your Filmix account details there.

This repository currently provides its default branch as a test source. A published GitHub release and a community-list entry can be added after the plugin has been validated on the actual screen.

## Compatibility and status

- Target: JC4880P443, portrait 480×800.
- Manifest API: `0.12`, the minimum API needed for JSON-object Home Assistant actions. Tessera release API `0.24` is compatible; no firmware API upgrade should be needed on a current release build.
- GitHub Actions firmware build #32 completed successfully in the source firmware repository. That confirms compilation for JC4880P443, not real-device login or playback.
- The Filmix website protocol, credentials flow and receiver compatibility still require testing on the physical panel and target media players.

## Security and privacy

Credentials are accepted only in the panel UI. The password is cleared from the input after the login request is started; the client does not persist it. Session cookies and resolved stream URLs are kept in panel RAM. HTTPS requests are bounded and redirects are restricted to the same Filmix origin. Home Assistant receives only media-player state enumeration and the selected playback/control actions.

Filmix itself receives the sign-in credentials and subsequent requests from the panel. The selected media player receives the resolved stream URL when playback is started.

## Development

The component is in `components/filmix/`. Protocol helper tests are in `tests/test_filmix_protocol.cpp` and run in the repository's GitHub Actions workflow.

The native panel HTTP client is intentional for this project requirement: Filmix authentication and stream resolution must remain on the panel, not in Home Assistant. This differs from Tessera's usual plugin pattern in which network fetches are performed by the Home Assistant app; the code therefore needs to be built and tested against the target firmware, rather than represented as a normal manifest fetch.
