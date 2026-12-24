# Discord Rich Presence assets

This folder holds the image used by the PC-only Discord Rich Presence feature
(`src/pc/DiscordRichPresence.*`). Nothing here is compiled into the game: it is
the artwork you upload once to the Discord developer portal.

## Files

| File | Purpose |
| --- | --- |
| `dirt.png` | 512x512 nearest-neighbour upscale of the dirt block, for upload. |
| `dirt_16x16.png` | The original 16x16 dirt tile, extracted from `terrain.png` at atlas tile (2, 0). |

## Setup

Rich Presence only works once you point the build at your own Discord
application and register the large-image asset under the key the game sends
(`dirt`):

1. Create an application at <https://discord.com/developers/applications>.
2. Open **Rich Presence -> Art Assets** and upload `dirt.png` using the asset
   name **`dirt`** (the key must match `PRESENCE_LARGE_IMAGE` in
   `src/pc/DiscordRichPresence.cpp`).
3. Copy the application's **Application ID**.
4. Configure the build with it, for example:

   ```sh
   cmake -S . -B build -DOPTICRAFT_DISCORD_CLIENT_ID=<your-application-id>
   ```

   or set the environment variable at runtime instead:

   ```sh
   OPTICRAFT_DISCORD_CLIENT_ID=<your-application-id> ./OptiCraft
   ```

5. In game, open **Options -> Other Settings** and turn on
   **Discord Rich Presence**. The Discord desktop client must be running.

With no application id configured (neither the build define nor the
environment variable), the **Discord Rich Presence** toggle is hidden entirely,
so it never clutters the menu. Once an id is available the toggle appears and
enabling it publishes your world.
