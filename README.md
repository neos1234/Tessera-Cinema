# Tessera Cinema

Tessera Cinema is being rebuilt around **Filmix running directly on the JC4880P443C panel**.

## Set up

Install this plugin through Tessera's plugin interface in Home Assistant. This development snapshot removes the old TMDB/script flow and contains a direct media-player URL handoff scaffold. It is not yet a functional Filmix player.

## Target architecture

- The required design is for the panel to connect to filmix.gg itself. The current official Tessera plugin sandbox does not permit that: its plugin checker explicitly rejects network clients in plugin C++ and network components in plugin YAML.
- The panel performs Filmix website login, catalog/search, title details, translation and quality selection, and stream URL resolution.
- Home Assistant is used only to expose/select media_player entities and send the resolved URL to the selected receiver with media_player.play_media.
- No Filmix proxy, Filmix script, or separate server is part of the target design.

## Hardware target

Guition JC4880P443C: ESP32-P4 main controller, ESP32-C6 Wi-Fi co-processor, 16 MB flash, 32 MB PSRAM, 480×800 portrait display. The firmware runs ESPHome/Tessera; it is not a Linux host.

## Current development status

The native C++ Filmix #2 player-payload decoder and quality-link parser are present. The old TMDB catalogue and HA script proxy have been removed. The tile now has a direct `media_player.play_media` handoff path for an already-resolved stream URL. However, the panel-side HTTP/login/search/player-data client is not implemented. No working Filmix playback build is claimed.

The upstream Filmix website flow uses browser cookies and POST requests, while Tessera's manifest fetch runs in the Home Assistant app and only supports a limited GET/JSON workflow. More importantly, the official Tessera plugin checker rejects network clients in plugin C++ (`http_request`, `HTTPClient`, `esp_http_client`, `WiFiClient`) and rejects network components in plugin YAML. Therefore the required panel-native network client cannot be delivered as an ordinary plugin under the current official plugin rules. It requires a change to the Tessera firmware/core (or an explicitly maintained custom firmware fork); it cannot be honestly completed by adding a normal plugin fetch.

## Credentials and privacy

Filmix username/password must never be embedded in the firmware image, logged, or exposed as a Home Assistant entity. The implementation must use an on-panel entry flow and must not persist credentials or session cookies in plaintext. Until a safe credential/session storage path is verified, login persistence across reboots is intentionally not claimed.

TMDB is not the source of Filmix playback. Any optional metadata enrichment must remain separate from Filmix catalog and stream resolution.

## Privacy

Filmix credentials and session cookies are not currently collected or stored by this development branch. The native decoder processes player payloads in firmware memory only. Once the network client is implemented, credentials must remain on the panel and must not be sent to Home Assistant, embedded in firmware, or written to logs. The legacy TMDB metadata fetch and script handoff have been removed from this branch. The current tile handoff accepts a direct stream URL from its local state, but no Filmix network path currently populates it.

## Display

The target layout is portrait 480×800. Tessera owns the screen orientation and grid; the plugin adapts to the tile dimensions supplied by Tessera.
