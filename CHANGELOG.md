# Changelog

## 0.3.0
- Remove the legacy TMDB catalogue and Home Assistant script handoff.
- Add a direct media_player.play_media handoff for a resolved stream URL.
- Keep the Filmix #2 decoder and quality parser as panel-side building blocks.
- Document the official Tessera plugin policy blocker: plugin code cannot open network clients, so the required panel-native Filmix HTTP flow needs a Tessera core/custom-firmware change.
- No end-to-end Filmix login, search or playback is claimed.

## 0.2.0
- Begin the panel-native Filmix implementation.
- Add a native C++ decoder for Filmix website player payloads and a parser for available quality URLs.
- Document the intended panel-to-Filmix and Home Assistant-to-player boundary.
- No end-to-end Filmix login or playback is claimed.

## 0.1.0
- Initial TMDB catalogue prototype and Home Assistant script handoff (superseded by the panel-native Filmix design).
