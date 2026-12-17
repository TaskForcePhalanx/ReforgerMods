# TFP Respawn

Flexible ways back into the fight. First feature: the **squad teleport terminal**.

## Squad teleport terminal

Players respawn at base, gear up at their own pace and then use a terminal (box, phone, laptop, ...) to teleport to their squad.

- The terminal lists every squad of the player's faction that has players in it: `Teleport to Alpha 1-1 (6)`.
- The target inside the squad is picked on the server:
  1. a **medic** (usually the safest spot in the squad),
  2. otherwise the **squad leader**,
  3. otherwise any other member.
- Dead, unconscious and mounted members are skipped. If nobody qualifies, the player gets a hint and stays at base.
- The player lands on a free spot within 5 m of the target (falls back to the target's position if none is found).

### Medic detection

A member counts as medic if their **character prefab name** or **loadout name** contains one of the keywords in
`TFP_SquadTeleportHelper.MEDIC_KEYWORDS` (default: `medic`, `corpsman`, `sanit`, case-insensitive).
Vanilla medics (`Character_US_Medic`, ...) match out of the box. Adjust the keywords if TFP loadouts are named differently.

### Placing a terminal

**Ready-made prefab:** `Prefabs/Props/TFP_Respawn/TFP_SquadTeleportTerminal.et` (a packed supply container with 10 squad slots). Drag it into the mission at base.

**Any other object** (phone, laptop, flag pole, ...):

1. Create a prefab that inherits from the object (or select the placed object in the World Editor).
2. Add an `ActionsManagerComponent` (if it has none) with a `UserActionContext` named `default` (radius ~2 m).
3. Under `additionalActions` add `TFP_SquadTeleportUserAction` entries with `ParentContextList` = `default` and `m_iSquadSlot` = 0, 1, 2, ... (one per squad you want to list; unused slots are hidden).

### How it works

| File | Role |
|---|---|
| `TFP_SquadTeleportUserAction.c` | Local user action per slot. Names itself after the squad, sends the request. |
| `SCR_PlayerController.c` (modded) | RPC client -> server (request), server -> owner (teleport or failure hint). 3 s server cooldown against spam. |
| `TFP_SquadTeleportHelper.c` | Squad list, display names, medic detection, target choice, landing position. |

The teleport itself is vanilla `SCR_Global.TeleportLocalPlayer`, executed on the owning client like vanilla's spawner teleport.

## Ideas for later

- Squad leader rally points (vanilla `SCR_RestrictedDeployableSpawnPoint` as base).
- Block teleports while the target is in contact (enemies within X m).
- Teleport into a free seat when the whole squad is mounted.
