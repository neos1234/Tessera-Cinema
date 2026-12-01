# Changelog

## 0.1.38

- Publish the JC4880P443 compatibility build based on screen firmware 0.69.0 and verified with ESPHome 2026.9.0. No Filmix runtime behavior changes from 0.1.37.

## 0.1.37

- Publish a compatibility build for JC4880P443 using the screen firmware 0.69.0 source, verified with ESPHome 2026.9.0. No Filmix runtime behavior changes from 0.1.36.


## 0.1.36

- Route direct Filmix HTTPS requests through the same bounded MbedTLS transport used for proxy connections, avoiding the separate ESP HTTP client TLS allocation path.
- Keep TLS certificate-bundle verification, 4 KiB fragment negotiation, staged internal-heap checks, and existing HTTP parsing/cookie handling.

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

- Fix translation key placement for proxy URL labels and hints in English and Russian.
