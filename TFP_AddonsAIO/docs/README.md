# TFP Addons AIO – documentation

Documentation for mission makers, Game Masters and server admins. One Workbench project / one addon (`TFP_AddonsAIO`) contains all modules below.

> **Status:** written against the current code. Most features are still **untested in Workbench / multiplayer**. Each module page lists known unknowns.
> **Keeping it current:** option tables in [CONFIGURATION.md](CONFIGURATION.md) mirror the `[Attribute]` definitions in the scripts. When you add or change an option, update the table in the same PR.

## Modules

| Module | What it does | Details |
| --- | --- | --- |
| **Medical Menu** | ACE3-style menu: inspect another character's wounds, treat from your own inventory | [MedicalMenu/README.md](MedicalMenu/README.md) |
| **Down / Revive system** | Players go down instead of dying; pulse, cardiac arrest, CPR, slap (wake-up), auto wake-up, morphine, painkillers, epinephrine | [MedicalMenu/REVIVE.md](MedicalMenu/REVIVE.md) |
| **Arsenal** | ACE3-style arsenal, GM turns any vanilla arsenal box into a full/whitelist arsenal; loadouts | [Arsenal/README.md](Arsenal/README.md) |
| **Squad Teleport (Respawn)** | Terminal at base to teleport to your squad (medic > leader > member) | [Respawn/README.md](Respawn/README.md) |

Test checklists: [MedicalMenu/TESTING.md](MedicalMenu/TESTING.md), [Arsenal/TESTING.md](Arsenal/TESTING.md), [Respawn/TESTING.md](Respawn/TESTING.md).

## Quick start

1. Add the addon `TFP Addons AIO` (depends only on vanilla Arma Reforger). It must be loaded on **server and clients**.
2. Nothing else is required: vanilla behavior is kept until you use a feature.
3. Optional: tune the revive system, see [CONFIGURATION.md](CONFIGURATION.md).

## What each role needs to know

| Role | Module | How to use |
| --- | --- | --- |
| Player | Medical Menu | Look at a wounded character, action **Open Medical Menu** |
| Player | Revive | Medic opens the menu on a downed player: stop bleeding, saline, **Start CPR** (no pulse), **Slap patient** |
| Player | CPR | While CPR runs a hint shows the key to stop it (exit key); walking away also stops it |
| Player | Arsenal | **Open Arsenal** on a TFP arsenal box; sort lists by name, capacity or armor |
| Player | Squad Teleport | Use the terminal at base: **Teleport to <squad>** |
| Game Master | Arsenal | Right click an arsenal box → **TFP Arsenal**, pick mode, build whitelist, **SAVE** |
| Game Master | Squad Teleport | Place `TFP Squad Teleport Terminal` from the content browser, or right click any object → **Add squad teleport** |
| Mission maker | Revive | Mission header section **TFP Revive**, or edit the default config |
| Mission maker | Squad Teleport | Drag `TFP_SquadTeleportTerminal.et` into the world, or add `TFP_SquadTeleportUserAction` to any prefab |
| Server admin | Arsenal | Shared loadouts live in server memory only; personal loadouts are in the player's profile folder |
| Server admin | Revive | Settings are read by the server only; set them in the mission header for per-scenario values |

## Updating after a `git pull`

Fully restart Workbench (or recompile scripts in the Script Editor). Pressing Play alone keeps old compiled scripts. Layouts reload automatically.
