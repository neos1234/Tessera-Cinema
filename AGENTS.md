# Filmix plugin development

This repository contains the standalone Tessera plugin with id `filmix`.

- Follow the upstream plugin format documented at https://github.com/MaxGramser/tessera-plugins/blob/main/AGENTS.md.
- Keep Filmix authentication, catalogue requests and stream resolution on the panel. Do not move Filmix credentials or cookies into Home Assistant.
- Home Assistant is limited to listing available `media_player` entities and sending playback/control actions.
- Do not commit credentials, session cookies or real stream URLs.
- A successful CI compile is not proof of working login or playback; verify on a physical JC4880P443 before calling it release-ready.
