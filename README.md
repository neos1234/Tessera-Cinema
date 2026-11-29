# Tessera Cinema

Tessera Cinema is being rebuilt around **Filmix running directly on the JC4880P443C panel**.

## Set up

Install this plugin through Tessera's plugin interface in Home Assistant. The current development snapshot is not a functional Filmix player yet; do not install it expecting Filmix login or playback until the end-to-end implementation and preview build are complete.

## Target architecture

- The panel connects to filmix.gg itself.
- The panel performs Filmix website login, catalog/search, title details, translation and quality selection, and stream URL resolution.
- Home Assistant is used only to expose/select media_player entities and send the resolved URL to the selected receiver with media_player.play_media.
- No Filmix proxy, Filmix script, or separate server is part of the target design.

## Hardware target

Guition JC4880P443C: ESP32-P4 main controller, ESP32-C6 Wi-Fi co-processor, 16 MB flash, 32 MB PSRAM, 480×800 portrait display. The firmware runs ESPHome/Tessera; it is not a Linux host.

## Current development status

The native C++ Filmix #2 player-payload decoder and quality-link parser have been added to the firmware component. They are a building block only: **website login, Filmix catalog/search, playlist retrieval, the on-screen browser, and receiver handoff are not yet complete**. No working Filmix playback build is claimed yet.

The upstream Filmix website flow uses browser cookies and POST requests, while Tessera's manifest fetch runs in the Home Assistant app and only supports a limited GET/JSON workflow. Therefore Filmix requests must be implemented in the panel firmware, asynchronously, rather than in manifest fetches.

## Credentials and privacy

Filmix username/password must never be embedded in the firmware image, logged, or exposed as a Home Assistant entity. The implementation must use an on-panel entry flow and must not persist credentials or session cookies in plaintext. Until a safe credential/session storage path is verified, login persistence across reboots is intentionally not claimed.

TMDB is not the source of Filmix playback. Any optional metadata enrichment must remain separate from Filmix catalog and stream resolution.

## Privacy

Filmix credentials and session cookies are not currently collected or stored by this development branch. The native decoder processes player payloads in firmware memory only. Once the network client is implemented, credentials must remain on the panel and must not be sent to Home Assistant, embedded in firmware, or written to logs. The legacy 0.1 prototype still contains its TMDB metadata fetch and script handoff code; those paths are not the target Filmix architecture and will be removed as the panel-native flow replaces them.

## Display

The target layout is portrait 480×800. Tessera owns the screen orientation and grid; the plugin adapts to the tile dimensions supplied by Tessera.
