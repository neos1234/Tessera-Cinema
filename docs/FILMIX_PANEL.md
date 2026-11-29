# Panel-native Filmix implementation notes

## Network ownership

The required architecture places all Filmix HTTP traffic on the ESP32-P4 firmware. Tessera's normal plugin fetch is app-side: the Home Assistant application performs it, not the display. That fetch path is intentionally not used for Filmix login or stream resolution. **There is a current platform blocker:** the official Tessera plugin checker rejects network clients in plugin C++ (`http_request`, `HTTPClient`, `esp_http_client`, `WiFiClient`) and rejects network components in plugin YAML. Thus an ordinary plugin cannot implement this panel-native HTTP flow while passing official checks. The core/firmware must expose an approved panel-side networking API, or the project must move to a maintained custom firmware fork. Do not work around this by moving Filmix to HA or a proxy.

The JC4880P443C is an ESP32-P4 + ESP32-C6 design with Wi-Fi supplied by the C6 co-processor and substantial PSRAM. This is enough hardware to investigate an asynchronous firmware HTTP client; it does not make blocking requests on Tessera's LVGL loop acceptable.

## Website session flow

The observed password website flow is:

1. GET the Filmix website root to obtain the initial browser/session cookies.
2. POST /engine/ajax/user_auth.php with login_name, login_password, login_not_save=1, and login=submit.
3. Visit the canonical title page to establish the server-side player context.
4. POST /api/movies/player-data with the active session and the canonical page as Referer.
5. Decode the returned #2 payload to get the player manifest URL.
6. GET and decode the manifest; each file field contains labelled quality/URL pairs.

The current upstream reference implementation documents this flow in https://github.com/n0madic/go-filmix. Its decoder constants are empirical and may need updating if Filmix rotates its obfuscation.

## Important unresolved part: password-only discovery/search

The reference library's password login creates a website cookie session for the player-data path. Its catalog search uses a separate mobile API bootstrap/device token. That is not equivalent to the user's requested username/password-only website flow. Before implementing the browser search UI, the panel implementation must verify a supported website search endpoint or parse the website's search results directly. It must not silently switch to a device-token flow.

## Credential handling

- Never place the password in tessera-plugin.yaml secret inputs: those are app-side fetch secrets, not a local secure vault on the panel.
- Never store a password or session cookie in an ordinary ESPHome text entity, YAML substitution, firmware constant, or log.
- Prefer volatile RAM for the initial implementation. Persistence may be added only if a device-backed protected storage facility is confirmed.
- Run HTTP work outside the LVGL event loop; deliver results back to UI state on the main loop.
- Restrict session cookies to Filmix hosts; do not follow arbitrary URLs with credentials attached.

## Current repository implementation status

The old TMDB catalogue and HA script proxy have been removed from this branch. The tile contains a direct `media_player.play_media` handoff path that accepts a resolved stream URL in its local state. The #2 decoder and quality parser are available. No panel-side HTTP client, password entry UI, website search/catalogue, cookie jar, player-data request, or end-to-end Filmix playback is implemented yet. The handoff scaffold alone does not populate a stream URL.

## Home Assistant boundary

Home Assistant supplies the selected media_player entity and receives a media_player.play_media action containing the resolved CDN URL and media_content_type: video. It must not log in to Filmix, search Filmix, fetch Filmix player data, or resolve the CDN URL.
