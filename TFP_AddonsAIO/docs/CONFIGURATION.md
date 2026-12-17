# TFP Addons AIO – configuration reference

All configurable options of all modules. Only the **revive system** has a config file; Arsenal and Squad Teleport are configured in game (Game Master) or in the World Editor.

## 1. Revive system

Source of truth: `scripts/Game/TFP_MedicalMenu/Revive/TFP_ReviveSettings.c`. Values are read **by the server only**.

### Where to set it (priority high → low)

1. **Mission header** (World Editor, mission header `.conf`, section **TFP Revive**). Per-scenario values. Groups left empty fall back to the defaults below.
2. **Default config** `TFP_AddonsAIO/Configs/TFP_Revive/TFP_ReviveSettings.conf` (applies to all missions without the header section).
3. **Built-in defaults** if the file cannot be loaded (a warning is logged: `[TFP_Revive] Could not load ...`).

Example `.conf` (same format for the mission header section):

```
TFP_ReviveSettings {
 m_Players TFP_ReviveGroupSettings {
  m_bEnabled 1
  m_fHeadshotInstakillFactor 3
  m_fOverkillFactor 5
 }
 m_AI TFP_ReviveGroupSettings {
  m_bEnabled 0
 }
 m_fReviveDuration 0
 m_fCPRSuccessChance 0.3
}
```

> **Note:** the shipped `.conf` currently has **AI enabled** (`m_AI.m_bEnabled 1`, headshot factor 2) for solo testing. The code default for AI is *disabled*. Set `m_bEnabled 0` for normal missions.

### Per group: `m_Players` and `m_AI`

| Option | Type | Code default (players / AI) | Shipped `.conf` (players / AI) | Meaning |
| --- | --- | --- | --- | --- |
| `m_bEnabled` | bool | 1 / 0 | 1 / 1 | Down system on for this group. Off = vanilla death rules |
| `m_fHeadshotInstakillFactor` | float 0–100 | 3 / 2 | 3 / 2 | Single head hit ≥ factor × head max health (after armor) kills instantly. 0 = never |
| `m_fOverkillFactor` | float 0–100 | 5 / 5 | 5 / 5 | Single hit to any part ≥ factor × its max health (explosions, big calibers) kills instantly. 0 = never |

### Global options

| Option | Type / range | Default | Meaning |
| --- | --- | --- | --- |
| `m_bReviveRequiresNoBleeding` | bool | 1 | All bleeding must be stopped before a revive |
| `m_fReviveDuration` | 0–120 s | 0 | Time the slap (wake-up) takes. 0 = instant |
| `m_fReviveMaxDistance` | 1–10 m | 3 | Max distance medic ↔ patient during revive |
| `m_fReviveHealthScaled` | 0.01–1 | 0.3 | Minimum health fraction after revive |
| `m_fReviveMinBloodScaled` | 0–1 | 0.5 | Blood level needed for a slap (vanilla knockout is ~0.33, so it must be higher to matter) |
| `m_fCardiacArrestBloodScaled` | 0–1 | 0.5 | Below this blood level the heart stops. CPR can only restart it at or above this level |
| `m_fCardiacArrestTimeout` | 1–600 s | 180 | Seconds without pulse before death. CPR resets this timer while it runs |
| `m_fCPRCycleSeconds` | 1–120 s | 15 | Length of one CPR cycle; after each cycle there is a restart chance |
| `m_fCPRSuccessChance` | 0–1 | 0.3 | Chance per cycle the heart restarts (needs blood ≥ cardiac arrest level) |
| `m_bTestStartInCardiacArrest` | bool | 0 | **Test only.** Every character that goes down starts without pulse |
| `m_bCPRAnimation` | bool | 1 | CPR animation via invisible helper compartment. Set 0 if it misbehaves; CPR works without |
| `m_fAutoWakeBloodScaled` | 0–1 | 0.8 | A downed patient **with a pulse** can wake up on his own at or above this blood level |
| `m_fAutoWakeIntervalSeconds` | 1–600 s | 10 | Seconds between two wake-up chances |
| `m_fAutoWakeChance` | 0–1 | 0.1 | Wake-up chance per interval. 0 = patients never wake up on their own |
| `m_bMorphineHeals` | bool | 0 | Morphine also heals over time like vanilla. Off: only the **Painkillers** item heals, morphine only affects the pulse (and overdose) |
| `m_fMorphinePulseReduction` | 0–60 bpm | 15 | Heart rate reduction while morphine is active |
| `m_fMorphineDuration` | 1–3600 s | 300 | How long a morphine dose stays active |
| `m_iMorphineOverdoseDoses` | 0–20 | 3 | Active doses at once that cause cardiac arrest. 0 = no overdose |
| `m_fMorphineLowBloodScaled` | 0–1 | 0.3 | Below this blood level every dose carries an overdose risk |
| `m_fMorphineLowBloodArrestChance` | 0–1 | 0.5 | Cardiac arrest chance per dose at low blood |
| `m_fEpinephrineCPRBonus` | 0–1 | 0.4 | Added to the CPR success chance while epinephrine is active |
| `m_fEpinephrineDuration` | 1–3600 s | 180 | How long epinephrine stays active |

Items: **Painkillers** (`TFP_Painkillers.et`, vanilla morphine healing, no pulse effect, no overdose), **Morphine** (pulse reduction, overdose risk), **Epinephrine** (CPR bonus). Painkillers and Epinephrine are offered in the TFP arsenal for all factions.

Behavior details (rules, CPR, morphine): [MedicalMenu/REVIVE.md](MedicalMenu/REVIVE.md).

### Recipes

- **Hardcore:** `m_fCPRSuccessChance 0.15`, `m_fCardiacArrestTimeout 90`, `m_fHeadshotInstakillFactor 2`.
- **No auto wake-up:** `m_fAutoWakeChance 0` (patients only wake via slap).
- **Forgiving:** `m_fReviveMinBloodScaled 0.35`, `m_fCardiacArrestBloodScaled 0.3`, `m_fCPRSuccessChance 0.6`.
- **Players only (normal missions):** `m_AI.m_bEnabled 0`.
- **Disable everything:** `m_Players.m_bEnabled 0` and `m_AI.m_bEnabled 0` (vanilla death rules; menu, CPR items remain).

## 2. Medical Menu

No configuration. The menu replaces vanilla *Inspect casualty* via `modded class` (no prefab overrides) and closes when the patient is more than 3 m away or dead. Treatment duration and effects stay vanilla. Details: [MedicalMenu/README.md](MedicalMenu/README.md).

## 3. Arsenal

Configured **in game by the Game Master**, no config file.

| Setting | Where | Values / meaning |
| --- | --- | --- |
| Mode (per arsenal box) | GM: right click box → **TFP Arsenal** → *Mode* | **Vanilla** (default), **Full** (every item of every loaded faction/mod), **Whitelist** |
| Whitelist | GM arsenal editor | Tick items; category list, search, *Allow shown*, *Forbid shown*, *Faction + Add faction items*, *Clear all*. **SAVE** syncs to all players, also late joiners |
| Personal loadouts | Player, bottom bar *Save loadout* | File `$profile:TFP_Arsenal/loadouts.txt` (per player profile), max 100 loadouts, name ≤ 40 characters |
| Shared loadouts | Player *share* | Server memory, **lost on server restart**. Only the author or a GM can remove one |
| Loadout export/import | Player *Export* / *Import* | Clipboard text |

Which items exist comes from the vanilla entity catalogs (all factions + general). In the player menu the item list can be sorted (button cycles): name A-Z / Z-A, and for clothing/vests/backpacks *capacity* high/low, for headgear/vests/uniforms with armor *armor* high/low (values are also shown in each row). The window is semi-transparent so the 3D preview shows through. A modded item shows up if its mod registers it in a faction or general item catalog. The TFP epinephrine injection is added by script for all factions. Loading a loadout skips items not allowed in that arsenal and reports the count. Details: [Arsenal/README.md](Arsenal/README.md).

## 4. Squad Teleport (Respawn)

| Setting | Where | Meaning |
| --- | --- | --- |
| Terminal prefab | World Editor: `Prefabs/Props/TFP_Respawn/TFP_SquadTeleportTerminal.et`; GM: content browser `TFP Squad Teleport Terminal` | Ready-made terminal |
| Any object as terminal (GM) | Right click object → **Add squad teleport** / **Remove squad teleport** | Spawns an invisible helper at the object (experimental, does not follow the object) |
| Any object as terminal (World Editor) | Add `ActionsManagerComponent` with context `default` (radius ≈ 2 m), then `TFP_SquadTeleportUserAction` entries under `additionalActions`, `ParentContextList` = `default` | One entry per listed squad |
| `m_iSquadSlot` | on each `TFP_SquadTeleportUserAction` | 0, 1, 2, … = n-th occupied squad of the player's faction. Unused slots are hidden |
| Medic keywords | `TFP_SquadTeleportHelper.MEDIC_KEYWORDS` (script constant) | Default `medic`, `corpsman`, `sanit` (case-insensitive, matched against character prefab and loadout name). Edit the script to change |
| Cooldown | script (server) | 3 s per player |
| Landing spot | script | Free spot within 5 m of the target |

Target order: medic > squad leader > other member. Dead, unconscious and mounted members are skipped. Details: [Respawn/README.md](Respawn/README.md).

## Known limits

- All modules are **untested in multiplayer**; most are untested in Workbench. See the TESTING files.
- Requires the addon on server **and** clients.
