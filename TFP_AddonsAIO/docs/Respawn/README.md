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

**Game Master (in a running mission):**

- **Ready-made terminal:** search the content browser for `TFP Squad Teleport Terminal` (filter: Systems / spawn point trait) and place it at base.
- **Any object** (phone, laptop, table, flag pole, ...): place the object, right click it and choose **Add squad teleport**.
  The object now offers the teleport actions. **Remove squad teleport** takes them away again. *Experimental:*
  an invisible helper is spawned at the object's position. It does not follow the object, so after moving the object
  remove and add the teleport again. Deleting the object also deletes the helper.

**World Editor (fixed missions):**

- Drag `Prefabs/Props/TFP_Respawn/TFP_SquadTeleportTerminal.et` into the world.
- Or turn any other prefab into a terminal:
  1. Create a prefab that inherits from the object (or select the placed object).
  2. Add an `ActionsManagerComponent` (if it has none) with a `UserActionContext` named `default` (radius ~2 m).
  3. Under `additionalActions` add `TFP_SquadTeleportUserAction` entries with `ParentContextList` = `default` and
     `m_iSquadSlot` = 0, 1, 2, ... (one per squad you want to list; unused slots are hidden).

### How it works

| File | Role |
|---|---|
| `TFP_SquadTeleportUserAction.c` | Local user action per slot. Names itself after the squad, sends the request. |
| `SCR_PlayerController.c` (modded) | RPC client -> server (request), server -> owner (teleport or failure hint). 3 s server cooldown against spam. |
| `TFP_SquadTeleportHelper.c` | Squad list, display names, medic detection, target choice, landing position. |
| `TFP_SquadTeleportAttachmentComponent.c` | Invisible helper (`TFP_SquadTeleportAttachment.et`) the Game Master puts on any object. |
| `Editor/TFP_SquadTeleportContextActions.c` | GM context actions *Add / Remove squad teleport* (registered in `TempEdit.conf`). |
| `Editor/SCR_PlacingEditorComponent.c` (modded) | Appends the terminal prefab to the GM content browser, no editor prefab override. |

The teleport itself is vanilla `SCR_Global.TeleportLocalPlayer`, executed on the owning client like vanilla's spawner teleport.

## Ideas for later

- Squad leader rally points (vanilla `SCR_RestrictedDeployableSpawnPoint` as base).
- Block teleports while the target is in contact (enemies within X m).
- Teleport into a free seat when the whole squad is mounted.
