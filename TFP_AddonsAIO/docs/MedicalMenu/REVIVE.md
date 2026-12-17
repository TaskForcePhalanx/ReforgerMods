# TFP down / revive system

Arma 3 / ACE3 style: players rarely die instantly. A hit that would kill them puts them **down** instead,
and a medic can bring them back. Part of the `TFP_AddonsAIO` addon (Medical Menu feature), so no extra mod is needed.

## Rules

| Situation | Result |
| --- | --- |
| Damage that would kill (vanilla) | **Down**: unconscious, does not wake up on its own |
| Down and not revived within `m_fBleedOutTime` (default 5 min) | Dead |
| Blood runs out (bleeding is not stopped) | Dead (vanilla rule, also while down) |
| One hit to the head with ≥ `m_fHeadshotInstakillFactor` × head max health (after armor) | Dead instantly |
| One hit to any body part with ≥ `m_fOverkillFactor` × its max health (explosions, big calibers) | Dead instantly |
| Game Master "kill" | Dead |
| Downed player uses **Respawn** in the pause menu | Dead (give up) |
| Normal vanilla knockout (resilience) | Unchanged, wakes up on its own |

Players and AI have **separate** values (e.g. players survive a hit up to 3x a body part's health, AI only 2x). AI is off by default.

## Reviving

1. Look at the downed player → **Open Medical Menu**. The status line shows `DOWN (dies in m:ss)`.
2. Stop all bleeding (bandages / tourniquets). If blood is very low, give saline first.
3. Click **Revive patient**. Stay within `m_fReviveMaxDistance` for `m_fReviveDuration` seconds.
4. The server checks everything again and wakes the patient up with at least `m_fReviveHealthScaled` health.

There is no animation yet: the medic only has to stay close.

## Settings (mission maker)

Everything can be set per mission: in the mission header (`SCR_MissionHeader`, section **TFP Revive**) in the
World Editor. If it is left empty, `Configs/TFP_Revive/TFP_ReviveSettings.conf` is used. Only the server reads them.

Per group (`m_Players`, `m_AI`):

| Setting | Players | AI | Meaning |
| --- | --- | --- | --- |
| `m_bEnabled` | 1 | 0 | Off = vanilla death rules for this group |
| `m_fBleedOutTime` | 300 | 300 | Seconds a downed character survives, 0 = unlimited |
| `m_fHeadshotInstakillFactor` | 3 | 2 | Headshot instakill at this multiple of head max health, 0 = never |
| `m_fOverkillFactor` | 5 | 5 | Instakill at this multiple of any body part's max health, 0 = never |

Global:

| Setting | Default | Meaning |
| --- | --- | --- |
| `m_bReviveRequiresNoBleeding` | 1 | All bleeding must be stopped before a revive |
| `m_fReviveDuration` | 10 | Revive time in seconds |
| `m_fReviveMaxDistance` | 3 | Max medic distance in meters |
| `m_fReviveHealthScaled` | 0.3 | Minimum health after revive |

The two instakill factors are first guesses and need tuning in game: the log prints the damage of every
instakill (`[TFP_Revive] Instakill ...`, log level DEBUG).

## How it works

All on the server, in `scripts/Game/TFP_MedicalMenu/Revive/`:

- `modded SCR_CharacterDamageManagerComponent`
  - `Kill()` is the common path of all scripted deaths. While death is prevented it calls `TFP_GoDown()` instead.
  - `HijackDamageHandling()` runs before any hit zone takes damage: applies the instakill rules and keeps the
    default hit zone above 0 HP.
  - `ShouldBeUnconscious()` returns true while downed, so vanilla never wakes a downed character.
  - `GetPermitUnconsciousness()` returns true, so it also works when the scenario disabled unconsciousness.
  - Downed state and remaining time are `RplProp`s for the UI. A 1 s call-queue timer counts down.
- `modded SCR_CharacterHealthHitZone`: `ComputeEffectiveDamage()` never lets the health hit zone drop to 0
  while death is prevented.
- `modded SCR_PlayerController`: revive request from the menu (client → server RPC), feedback back to the medic.
- `modded SCR_CharacterControllerComponent`: hint for the downed player.

## Not done yet / ideas

- Revive animation and a progress bar
- HUD timer for the downed player (currently a single hint)
- CPR / epinephrine, pulse, cardiac arrest (timer paused by CPR)
- Dragging / carrying downed players
