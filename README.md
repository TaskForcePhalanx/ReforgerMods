# ReforgerMods

Arma Reforger mods by Task Force Phalanx (Enfusion; should largely carry over to Arma 4).

All features live in one Workbench project / one addon, **TFP Addons AIO** (`TFP_AddonsAIO/addon.gproj`). It depends only on vanilla Arma Reforger and must be loaded on **server and clients**. Each feature keeps its own scripts/UI subfolder and docs.

> **Status:** written against the current code. Most features are still **untested in Workbench / multiplayer**; each module page lists known unknowns.
> **Keeping it current:** the option tables in [CONFIGURATION.md](TFP_AddonsAIO/docs/CONFIGURATION.md) mirror the `[Attribute]` definitions in the scripts. Update them in the same PR when an option changes.

## Modules

| Module | What it does | Details |
| --- | --- | --- |
| **Medical Menu** | ACE3-style menu: inspect another character's wounds, treat from your own inventory | [README](TFP_AddonsAIO/docs/MedicalMenu/README.md) |
| **Down / Revive system** | Players go down instead of dying; pulse, cardiac arrest, CPR, slap (wake-up), auto wake-up, morphine, painkillers, epinephrine | [REVIVE](TFP_AddonsAIO/docs/MedicalMenu/REVIVE.md) |
| **Arsenal** | ACE3-style arsenal; the Game Master turns any vanilla arsenal box into a full or whitelist arsenal; loadouts | [README](TFP_AddonsAIO/docs/Arsenal/README.md) |
| **Squad Teleport (Respawn)** | Terminal at base to teleport to your squad (medic > leader > member) | [README](TFP_AddonsAIO/docs/Respawn/README.md) |

Test checklists: [Medical](TFP_AddonsAIO/docs/MedicalMenu/TESTING.md), [Arsenal](TFP_AddonsAIO/docs/Arsenal/TESTING.md), [Respawn](TFP_AddonsAIO/docs/Respawn/TESTING.md).

## Configuration

**All options of all modules with defaults and meaning: [CONFIGURATION.md](TFP_AddonsAIO/docs/CONFIGURATION.md).**

- **Revive system:** the only module with a config file. Set values in the mission header (section **TFP Revive**) per mission, or in `TFP_AddonsAIO/Configs/TFP_Revive/TFP_ReviveSettings.conf` as default. Only the server reads them.
- **Arsenal:** configured in game by the Game Master (mode, whitelist), no file.
- **Squad Teleport:** place the terminal prefab or add the action to any object, see the Respawn README.
- **Medical Menu:** no options.

## Who does what

| Role | Module | How to use |
| --- | --- | --- |
| Player | Medical Menu | Look at a wounded character, action **Open Medical Menu** |
| Player | Revive | Medic opens the menu on a downed player: stop bleeding, saline, **Start CPR** (no pulse), **Slap patient** |
| Player | CPR | A hint shows the key to stop CPR (exit key); walking away also stops it |
| Player | Arsenal | **Open Arsenal** on a TFP arsenal box; sort lists by name, capacity or armor |
| Player | Squad Teleport | Use the terminal at base: **Teleport to <squad>** |
| Game Master | Arsenal | Right click an arsenal box → **TFP Arsenal**, pick mode, build whitelist, **SAVE** |
| Game Master | Squad Teleport | Place `TFP Squad Teleport Terminal` from the content browser, or right click any object → **Add squad teleport** |
| Mission maker | Revive | Mission header section **TFP Revive**, or edit the default config |
| Mission maker | Squad Teleport | Drag `TFP_SquadTeleportTerminal.et` into the world, or add `TFP_SquadTeleportUserAction` to any prefab |
| Server admin | Arsenal | Shared loadouts live in server memory only; personal loadouts are in the player's profile folder |
| Server admin | Revive | Settings are read by the server only |

## Updating after a `git pull`

Fully restart Workbench (or recompile scripts in the Script Editor). Pressing Play alone keeps old compiled scripts. Layouts reload automatically.
