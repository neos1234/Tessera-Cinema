# Tessera Cinema

A portrait-first movie catalogue and search tile for Tessera and Home Assistant.

## First implementation

- Browse popular, now-playing and upcoming TMDB lists.
- Search TMDB by a title entered in the search tile's settings.
- Show one poster at a time. Tap the left third to go back, the right third to go forward, and the centre to request playback.
- The player and playback script are selected dynamically in tile settings through Home Assistant entity pickers. No entity IDs are hardcoded in firmware.
- On a centre tap, the plugin calls the selected script with `tmdb_id`, `film_title` and `player_entity` variables.

## Set up

1. Add this repository to Tessera using **Plugins → Add with a link**.
2. Enter the TMDB API key in the plugin's secret input (`tmdb_key`). It is stored by the Tessera app and is not compiled into the firmware.
3. To change the key later, open the plugin's configuration in Tessera and edit its secret input; a firmware rebuild is not needed.
4. Add a `catalogue` tile to browse TMDB lists, or a `search` tile to search by title.
5. In tile settings, select the Android TV / Google TV / DLNA `media_player` and a Home Assistant playback script.

The TMDB key is used for metadata requests and the resulting numeric TMDB ID is passed to Home Assistant when a film is selected. The ID is not a credential and does not replace the API key.

The selected Home Assistant script must accept the variables above, resolve the requested film through a provider integration you are authorized to use, and call `media_player.play_media` with a direct, compatible media URL.

A Filmix website or login URL is not itself a DLNA stream. This plugin deliberately does not scrape account pages, store Filmix credentials, or claim that a web page is playable. Actual playback depends on the configured Home Assistant integration/script and the receiver's supported formats.

## Portrait layout

The tile adapts to Tessera's supplied tile dimensions and is intended for a portrait 480×800 screen. Screen orientation and the overall page grid are configured in Tessera's display settings, not hardcoded in the plugin. Tile-specific options are configured in the plugin's tile settings.

## Privacy

The Tessera app fetches movie metadata from TMDB using the API key entered as a secret. Poster images are fetched from TMDB's image host. When the centre of a poster is tapped, the plugin sends the selected TMDB id, title and chosen player entity to the selected Home Assistant script. The script's own provider integrations may contact additional services; configure and review those separately.

## Current limitations

This initial version does not resolve Filmix streams itself. The playback script is an explicit bridge because Filmix account access does not guarantee a direct stream URL suitable for DLNA.
