# Workshop release – TFP Addons AIO 0.1

## Title
TFP Addons AIO

## Description (paste into the Workshop page)
All-in-one addon by Task Force Phalanx:
- **Medical menu** – inspect a casualty, pick a body part, treat from your own inventory (bandage, tourniquet, morphine, epinephrine, painkillers).
- **Down / revive system** – players and AI go down instead of dying; CPR, slap-revive, pulse and blood rules, configurable in the mission header.
- **Arsenal** – ACE-style arsenal with loadouts.
- **Respawn** – squad teleport terminal (target: medic > squad leader > member).

Version 0.1 – first public test release. Feedback and bug reports welcome. No other mods required.

## Publish steps (Workbench)
1. Close Workbench, `git pull`, start Workbench, open `TFP_AddonsAIO/addon.gproj`.
2. Check Script Editor shows no compile errors and the medical menu opens in Play.
3. Resource Manager: Project > Publish (or "Workshop" button). Choose "Create new", title "TFP Addons AIO".
4. Version: `0.1.0`. Paste the description above. Preview image: 16:9 PNG/JPG, e.g. the medical menu screenshot (the dialog has a field for it).
5. Visibility: start with Unlisted/Private for a smoke test, then Public.
6. Dependencies are taken from addon.gproj (vanilla only).

Note: the version is entered in the publish dialog, `addon.gproj` has no version field.
