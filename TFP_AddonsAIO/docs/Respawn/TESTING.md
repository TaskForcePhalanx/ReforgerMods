# TFP Respawn – test checklist

Nothing here has been compiled or run yet. Report results (log output / screenshots) in the project thread.

## Workbench

1. Pull, then **fully restart** Workbench (or recompile scripts in the Script Editor).
2. Add `TFP_AddonsAIO/addon.gproj` as a project (or as a dependency of the test mission's project).
3. Script Editor: compile. Expect no errors from `TFP_Squad*` / `SCR_PlayerController.c`.
4. Open `Prefabs/Props/TFP_Respawn/TFP_SquadTeleportTerminal.et`. Check that the box mesh shows and the
   `ActionsManagerComponent` lists 10 `TFP_SquadTeleportUserAction` entries (slots 0-9).

## Singleplayer / Play in Workbench

Use a mission with groups (e.g. a Game Master or Conflict scenario), place the terminal next to the spawn.

- [ ] Alone: terminal shows your own squad, action is greyed out with "Only you are in this squad".
- [ ] With AI-only squads: they are **not** listed (only squads with players count).

## Game Master

- [ ] Content browser: search `TFP Squad Teleport` finds the terminal. Placing it works, the box shows for all clients.
- [ ] Right click a placed prop (e.g. a table or crate): **Add squad teleport** shows. After it, walking up to the prop shows
      the teleport actions. **Remove squad teleport** removes them.
- [ ] Delete the prop: the actions disappear within ~2 s (helper removed).
- [ ] Vanilla GM assets still place correctly (the terminal is appended after the vanilla list).

## Multiplayer (needed for real coverage)

Peer tool or dedicated server with 2+ clients.

- [ ] Terminal lists all occupied squads of your faction with correct callsign and player count.
- [ ] Teleport lands you next to the **medic** of the squad if there is one.
- [ ] Without medic: lands next to the **squad leader**.
- [ ] Target unconscious / dead / in a vehicle: next member is used; if none, hint "No squad member available".
- [ ] Enemy squads are never listed.
- [ ] Teleport works on the **client**, not only on the host (owner-side teleport).
- [ ] Spamming the action: at most one teleport every 3 s.
