# Filmix for Tessera

**Current version: 0.1.34** · **Target: JC4880P443 (Spalnya2)**

A native Filmix plugin for Tessera touch screens. The plugin id is `filmix`; this repository is the standalone source used by Tessera's **Add with a link** flow.

## What runs where

- Filmix sign-in, search, catalogue browsing, title/player-data requests, translations, series entries, quality parsing and stream URL resolution run on the JC4880P443 panel.
- The Filmix username and password are configured only in Home Assistant Tessera → **Screen Manager** → select the **Filmix** tile → right inspector: **Filmix username** and **Filmix password**. Click **Save and send** to store the values in that tile's configuration.
- **Important:** the current Tessera manifest schema does not accept the `secret` option for tile fields. The password field is therefore a regular text option and its masking is not guaranteed. Treat the Screen Manager inspector as a place where the password may be visible; do not assume it is hidden.
- Tapping the Filmix tile starts sign-in automatically with its configured credentials and opens the catalogue. There is no login form or credential entry on the physical panel, no separate plugin settings page, and no Home Assistant `input_text` helpers.
- The panel keeps the configured values in runtime memory for the Filmix client. Credentials are not written to ESP32 NVS. Filmix session cookies and resolved stream URLs remain in panel RAM.
- Home Assistant is used only to enumerate available `media_player` entities and send play, pause and stop actions. It does not perform Filmix authentication, search, catalogue access or stream resolution.
- Filmix HTTP requests and session cookies stay on the panel. An optional HTTP proxy can be configured per Filmix tile; HTTPS is tunneled with CONNECT and TLS remains end-to-end to Filmix.

## Set up

1. Open Tessera in Home Assistant and go to **Plugins**.
2. Choose **Add with a link**.
3. Enter `https://github.com/neos1234/Tessera-Cinema`.
4. Select the JC4880P443 screen and apply. Tessera builds the plugin into that screen's firmware.
5. In **Screen Manager**, add the Filmix tile to the layout and select it.
6. In the right inspector, enter **Filmix username** and **Filmix password**. Optionally configure **Proxy URL** (for example `socks5h://user:password@host:1080`) or use the legacy **Proxy host**, **Proxy port**, and credential fields, then click **Save and send**. Be aware that the password may be displayed as plain text in the inspector.
7. Tap the Filmix tile on the panel. It signs in automatically and opens the catalogue.

## Compatibility and status

- Target: JC4880P443, portrait 480×800.
- Manifest API: `0.12`, matching the plugin API level used by the compatible Tessera integration. The manifest API field is not the GitHub API version or rate limit.
- Automatic proxy discovery is temporarily disabled in 0.1.30. A manually configured proxy remains available; with no manual proxy configured, Filmix uses a direct connection.
- The Filmix website protocol, sign-in flow, proxy behavior and receiver compatibility still require testing on the physical panel and target media players.

## Security and privacy

Credentials are part of the Filmix tile configuration in Screen Manager and are sent with the screen configuration. **The current manifest cannot request password masking**, because the catalog validator rejects the `secret` option for tile fields. Assume the Filmix password can be visible in the editor and protect access to Home Assistant and Screen Manager accordingly. If proxy authentication is configured, its password is also a regular text option and may be visible in the editor. The panel does not persist credentials in ESP32 NVS and does not ask the user to type them on the physical display. The Filmix client clears temporary credential and request-body buffers after starting the sign-in request. Session cookies and resolved stream URLs are kept in panel RAM. HTTPS requests are bounded and redirects are restricted to the Filmix origin. Home Assistant is used only to enumerate available media players and send the selected playback/control actions. The selected media player receives the resolved stream URL when playback is started.

## Changelog

### 0.1.34
- Match TLS memory checks to the exact internal/default heap capabilities requested by the failing allocation (`0x1800`).
- Retain the matching ELF in CI artifacts for accurate crash-PC decoding.

### 0.1.33
- Check the largest internal heap block before direct HTTPS and automatic proxy-list HTTPS requests; skip TLS safely when contiguous memory is insufficient.

### 0.1.32
- Add stage-by-stage TLS diagnostics and heap snapshots around MbedTLS setup, handshake, writes and reads; credentials and response contents are not logged.

### 0.1.31
- Skip proxy TLS setup when the largest contiguous internal heap block is below a conservative threshold.

### 0.1.30
- Temporarily disable automatic proxy discovery for Filmix.
- Preserve manually configured HTTP/SOCKS proxy settings; use direct connection when no manual proxy is configured.

### 0.1.29
- Reduce proxy TLS record size to 4 KiB to lower peak contiguous internal-RAM demand on ESP32-P4.
- Log internal heap availability before TLS setup for further diagnostics.

### 0.1.28
- Replace the invalid wildcard network permission with explicit allowed hostnames: `filmix.gg`, `filmix.my` and `raw.githubusercontent.com`.

### 0.1.27
- Attempted unrestricted outbound network access for connectivity diagnostics; wildcard host permissions are rejected by the Tessera manifest validator.

### 0.1.26
- Log the panel Wi-Fi connection, IPv4 address, subnet mask, gateway, DNS servers, SSID and signal strength without logging passwords.
- Add detailed automatic proxy-list HTTPS fetch diagnostics and allow `raw.githubusercontent.com` in the network permissions.

### 0.1.25
- Remove unsupported `group` properties from tile options so the manifest remains compatible with plugin API `0.12`.

### 0.1.21
- Fix translation key placement for proxy URL labels and hints in English and Russian catalogs.

### 0.1.20
- Add a unified proxy URL setting supporting HTTP, SOCKS4/4a and SOCKS5/5h.
- Support URL-encoded credentials and IPv6 addresses; retain legacy proxy fields as fallback.

### 0.1.14
- Correct the manifest API compatibility declaration to `0.12`.
- Align the README and changelog with the manifest; no runtime behavior change.

### 0.1.13
- Add optional per-tile HTTP CONNECT proxy settings (host, port, username and password) for panel-side Filmix HTTPS requests.
- Keep the proxy tunnel and TLS connection on the panel; proxy credentials are used for HTTP Basic proxy authentication.

### 0.1.12
- Keep the username and password options grouped in the Filmix tile inspector.
- Clarify that password masking is not currently supported by the accepted tile-option schema.

### 0.1.11
- Remove the unsupported `secret` tile-option field so the manifest is accepted by the current Tessera catalog validator.
- Keep Filmix credentials configurable in Screen Manager tile options.

### 0.1.10
- Configure Filmix credentials in the Filmix tile options in Screen Manager.
- Start Filmix sign-in automatically when the tile is opened.
- Remove credential entry from the physical panel and the separate plugin settings page.
- Mark the password tile option as secret so Screen Manager masks it.

### 0.1.8
- Add username and masked password fields with a sign-in button directly inside the full-screen Filmix card.
- Remove Home Assistant credential helpers and plugin-settings credential rows; credentials are used in panel RAM only.

See [CHANGELOG.md](CHANGELOG.md) for the complete version history.

## Development

The component is in `components/filmix/`. Protocol helper tests are in `tests/test_filmix_protocol.cpp` and run in the repository's GitHub Actions workflow.

The native panel HTTP client is intentional for this project requirement: Filmix authentication and stream resolution remain on the panel, not in Home Assistant. This differs from Tessera's usual plugin pattern in which network fetches are performed by the Home Assistant app; the code therefore needs to be built and tested against the target firmware, rather than represented as a normal manifest fetch.
