# Development notes

This repository contains a standalone Tessera plugin. Follow the upstream plugin contract and validate every release with the official tools.

## Authoritative references

- Plugin authoring guide: https://github.com/MaxGramser/tessera-plugins/blob/main/AGENTS.md
- Plugin docs: https://github.com/MaxGramser/tessera-plugins/tree/main/docs
- Plugin template: https://github.com/MaxGramser/tessera-plugins/tree/main/template
- Existing Cinema catalogue example: https://github.com/MaxGramser/tessera-plugins/tree/main/plugins/cinema
- Tessera firmware/API: https://github.com/MaxGramser/homeassistant_espscreen

Read upstream `AGENTS.md` and the relevant docs before changing the manifest or C++ API. Do not invent Tessera API calls or manifest fields. Run the upstream `tools/check.py` and `tools/preview.py` against a local checkout before calling the plugin buildable.

## Project-specific requirements

- Plugin id: `tessera_cinema` (distinct from Tessera's built-in `cinema` plugin).
- Portrait-first layout for the 480×800 target; still handle smaller tile sizes and boards without picture support.
- All Home Assistant entities must be selected through manifest entity options. Never hardcode a user's `media_player.*` or `script.*` entity id.
- Tessera is the catalogue UI, not an Android TV app. Playback handoff goes through Home Assistant services to a user-selected player.
- Never assume a Filmix page/login URL is a playable DLNA stream. Playback needs a compatible, authorized direct media URL. Keep stream resolution in a user-configured Home Assistant integration/script, not in firmware.
- Keep secrets out of firmware, logs, manifests, and committed files. Use Tessera secret inputs only where appropriate.
- Preserve upstream copyright and license notices when adapting code; check source license before copying files.
