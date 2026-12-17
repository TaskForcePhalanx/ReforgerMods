# TFP_Arsenal

ACE3 style arsenal for Arma Reforger that the Game Master can set up in seconds.

## What it does

**Game Master (Zeus)**
1. Place any vanilla arsenal box (or use one already in the scenario).
2. Right click it → **TFP Arsenal**. The arsenal editor opens.
3. Pick the mode with the *Mode* button:
   - **Vanilla** – the box stays a normal vanilla arsenal (default for every box)
   - **Full** – every item from every faction and every loaded mod
   - **Whitelist** – only the items you tick
4. Build the whitelist:
   - click items to tick/untick them, browse by category on the left or use the search
   - *Allow shown* / *Forbid shown* – tick/untick everything currently listed (category or search result)
   - *Faction: …* + *Add faction items* – add the complete item catalog of a faction (e.g. US, USSR, FIA or modded factions)
   - *Clear all* – start from scratch
5. Press **SAVE**. Changes are synced to all players (also to players who join later).

**Players**
- *Open Arsenal* on a TFP arsenal box opens the arsenal menu instead of the vanilla inventory.
- Left: categories. Middle: items. Right: 3D preview of your character (drag to rotate, wheel to zoom).
- Weapons and clothing: **click = equip**. The old item is replaced. When you swap uniform, vest or backpack,
  its content is moved into your inventory (items that do not fit are removed, the feedback line tells you how many).
- Magazines, grenades, medical, equipment, attachments: **click = add one**, **"-" = remove one**.
- *Magazines: only for my weapons* filters magazines to the weapons you currently carry.

## How it works

| File | Purpose |
| --- | --- |
| `Data/TFP_ArsenalCatalog.c` | All arsenal items from the entity catalogs (all factions + general), sorted by prefab name so indices match on server and clients |
| `Data/TFP_ArsenalCategory.c` | Maps vanilla `SCR_EArsenalItemType`/`SCR_EArsenalItemMode` to ACE style categories |
| `Data/TFP_ArsenalCompatibility.c` | Magazine well check for the "only for my weapons" filter |
| `Components/SCR_ArsenalComponent.c` | `modded class`: TFP mode + whitelist bitmask, replicated via RPC and `RplSave`/`RplLoad` |
| `Network/SCR_PlayerController.c` | `modded class`: client → server requests, server → client feedback |
| `Server/TFP_ArsenalServer.c` | Server checks (Game Master rights, distance, whitelist) and the inventory operations |
| `UserActions/SCR_OpenStorageAction.c` | `modded class`: "Open Arsenal" opens the TFP menu on TFP arsenals |
| `Editor/TFP_ArsenalEditContextAction.c` | Game Master context action, registered in `Configs/Editor/ActionLists/Context/TempEdit.conf` |
| `UI/TFP_ArsenalMenu.c` | The menu (player and editor mode), layout `UI/layouts/TFP_Arsenal/TFP_ArsenalMenu.layout` |

- No prefab overrides. Config overrides only add entries (`chimeraMenus.conf`, `TempEdit.conf`), same approach as ACE.
- Items come from the vanilla entity catalogs, so modded items show up if the mod registers them in a faction or general item catalog (the same requirement as for the vanilla arsenal).
- All item and config requests are validated on the server.

## Planned (phase 2)

- Named loadouts: save / load / share
- Attach scopes and attachments directly to the weapon, magazine list next to the selected weapon
- Export / import of whitelists (clipboard), presets saved with the scenario
- Item preview pictures in the list, string table localization
