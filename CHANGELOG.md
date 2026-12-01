# Changelog

## 0.1.35

- Add staged internal-memory preflight checks after TLS certificate setup and immediately before TLS handshake, so low-memory conditions fail gracefully with stage-specific diagnostics.

## 0.1.34

- Match TLS heap preflight and diagnostics to the exact `MALLOC_CAP_INTERNAL | MALLOC_CAP_DEFAULT` capability mask (`0x1800`) reported by the panel's failed 131073-byte allocation.
- Include the matching ESP32-P4 ELF in CI artifacts so future abort PCs can be symbolicated against the exact build.

## 0.1.33

- Add an internal-heap preflight before direct HTTPS requests and automatic proxy-list HTTPS fetches, matching the existing manual-proxy safeguard.
- Return a recoverable low-memory error instead of starting TLS when the largest internal block is below 160 KiB.


## 0.1.32

- Add detailed proxy TLS stage logging, MbedTLS error codes and internal-heap snapshots around TLS setup, handshake, writes and reads. Never log credentials, cookies or response contents.
- Return explicit errors for TLS configuration and session setup failures instead of silently abandoning the request.


## 0.1.31

- Prevent proxy TLS setup from entering MbedTLS when the largest contiguous internal heap block is below a conservative threshold; report a recoverable error instead of risking an allocator abort.


## 0.1.30

- Temporarily disable automatic proxy discovery for Filmix.
- Preserve manually configured HTTP/SOCKS proxy settings; use direct connection when no manual proxy is configured.

## 0.1.29

- Reduce TLS record buffers to 4 KiB to lower contiguous internal-RAM demand on ESP32-P4.
- Log available internal heap and largest free block before proxy TLS setup; report TLS configuration failures without aborting.


## 0.1.28

- Replace the invalid wildcard network permission with explicit Filmix and proxy-list hostnames accepted by the Tessera manifest validator.


## 0.1.27

- Temporarily allow unrestricted outbound network access to diagnose panel connectivity and automatic proxy retrieval.


## 0.1.26

- Log panel Wi-Fi, IPv4, gateway and DNS configuration without exposing credentials.
- Include detailed HTTPS fetch diagnostics for the automatic proxy-list source.
- Allow `raw.githubusercontent.com` for automatic proxy-list retrieval.


## 0.1.25

- Remove unsupported `group` properties from tile options so the manifest remains compatible with plugin API `0.12`.

## 0.1.21

- Fix translation key placement for proxy URL labels and hints in English and Russian catalogs.

## 0.1.20

- Add a unified proxy URL setting with HTTP, SOCKS4/4a and SOCKS5/5h support.
- Support proxy URL credentials and IPv6 addresses; retain legacy proxy fields as fallback.


## 0.1.19

- Bump plugin version to 0.1.19; no runtime behavior changes.

## 0.1.18

- Add stage-by-stage proxy diagnostics to ESPHome logs.
- Show clearer network, TCP, HTTP CONNECT, authentication and TLS failure reasons in the Filmix card.
- Never log proxy credentials or Filmix cookies.


## 0.1.14

- Correct the manifest API compatibility declaration to 0.12.
- Align the README and changelog with the manifest; no runtime behavior change.

## 0.1.13

- Add optional HTTP CONNECT proxy settings for Filmix HTTPS requests, including proxy authentication.
- Keep TLS end-to-end to Filmix through the proxy tunnel.

## 0.1.12

- Keep the username and password options grouped in the Filmix tile inspector.
- Document that password masking is not available through the currently accepted tile-option schema; treat the password as potentially visible in Screen Manager.

## 0.1.11

- Remove the unsupported `secret` tile-option field so the manifest passes the current Tessera catalog validator.
- Keep Filmix credentials configurable in Screen Manager tile options.

## 0.1.10

- Configure Filmix credentials in the Filmix tile options in Screen Manager.
- Start Filmix sign-in automatically when the tile is opened.
- Remove credential entry from the physical panel and remove the separate plugin settings page.
- Mark the password tile option as secret so Screen Manager masks it.

## 0.1.8

- Add username and masked password fields with a sign-in button directly inside the full-screen Filmix card.
- Remove Home Assistant credential helpers and plugin-settings credential rows; credentials are used in panel RAM only.

## 0.1.7

- Fix Home Assistant credential mirroring by calling the ESPHome Text entity `publish_state()` API directly; remove the unavailable `text.template.publish` action.

## 0.1.6

- Replace the ESPHome 2026.10-only Home Assistant text platform with template text entities compatible with ESPHome 2026.9.
- Forward edits from Tessera plugin settings to Home Assistant input_text helpers and restore their values from Home Assistant after connection.
- Explicitly disable ESP32 NVS restoration for both credential fields.

## 0.1.5

- Use Home Assistant `input_text` helpers as the durable credential store.
- Mirror the helpers into Tessera plugin settings; keep credentials out of ESP32 NVS.
- Document the required username and password helpers.

## 0.1.4

- Moved Filmix username and password entry to Tessera plugin settings.
- Added a password-mode Home Assistant text entity and a Save and sign in action.
- Disabled ESP32 NVS restore for credential entities; removed the panel login form and its keyboard.

## 0.1.3

- Added a Filmix tile to the layout editor; tapping it opens the Filmix screen.
- Re-enable the sign-in button when a login request cannot be started
