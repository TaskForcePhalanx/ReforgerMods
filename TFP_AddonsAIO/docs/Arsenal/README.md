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

**Players** (menu layout like the ACE3 arsenal)
- *Open Arsenal* on a TFP arsenal box opens the arsenal menu instead of the vanilla inventory.
- **Left:** slots (primary, handgun, launcher, headgear, uniform, vest, backpack, pants, boots, gloves).
  **Next column:** the items for that slot, **click = equip** (replaces the worn item; the content of the old
  uniform/vest/backpack is moved over). **Center:** 3D preview of your character (drag to rotate, wheel to zoom).
- **Right panel depends on the slot:**
  - *Uniform / vest / backpack:* everything that goes inside, sorted by tabs (ammo, grenades, explosives, medical,
    equipment, attachments, other). **Click = +1** into exactly that container, **"-" = -1**.
    *Ammo: only for my weapons* filters magazines to the weapons you carry.
  - *Primary / handgun / launcher:* every attachment slot of the carried weapon (optic, muzzle, ...) with the
    attachments that fit, click to attach/replace, "remove" to take it off.
- **Sorting:** the sort button above the item list cycles through name A-Z / Z-A and, where it applies, capacity (containers) and armor (armored gear). Capacity / armor are shown in each row. The window is semi-transparent.
- **Loadouts** (bottom bar): *Save loadout* stores your current gear (clothing, weapons + attachments, content of
  uniform/vest/backpack) in `$profile:TFP_Arsenal/loadouts.txt`. In the *Loadouts* view you can load a loadout
  (click), *share* it with everybody on the server, and load/keep/remove loadouts others shared.
  *Export* / *Import* copy a loadout as text to/from the clipboard.
  Shared loadouts live in server memory (gone after a server restart). Only the author or a Game Master can remove one.
- Loading a loadout is checked against the arsenal's whitelist: items that are not available in this arsenal,
  or that do not fit, are skipped and counted in the feedback line.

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
| `UI/TFP_ArsenalMenu.c` | Player menu (slots, container/attachment panel, loadouts), layout `UI/layouts/TFP_Arsenal/TFP_ArsenalMenu.layout` |
| `UI/TFP_ArsenalEditorMenu.c` | Game Master whitelist editor, layout `UI/layouts/TFP_Arsenal/TFP_ArsenalEditorMenu.layout` |
| `Data/TFP_ArsenalGear.c` | Looks at worn clothing, container content, weapons and attachment slots (client and server) |
| `Data/TFP_ArsenalLoadout.c` | Loadout format (text lines), capture, local file store, server-side shared list |
| `Server/TFP_ArsenalLoadoutApplier.c` | Applies a loadout step by step on the server (equip, attachments, container content) |

- No prefab overrides. Config overrides only add entries (`chimeraMenus.conf`, `TempEdit.conf`), same approach as ACE.
- Items come from the vanilla entity catalogs, so modded items show up if the mod registers them in a faction or general item catalog (the same requirement as for the vanilla arsenal).
- All item and config requests are validated on the server.

## Planned

- Loaded magazine / firemode in the weapon as part of a loadout, loadouts for other clothing contents (pouches)
- Export / import of whitelists (clipboard), whitelist saved with the scenario, persistent shared loadouts
- Item preview pictures in the list, icons instead of text buttons, string table localization
