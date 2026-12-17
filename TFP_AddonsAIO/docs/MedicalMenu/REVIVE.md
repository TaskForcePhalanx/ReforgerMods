# TFP down / revive system

Arma 3 / ACE3 style: players rarely die instantly. A hit that would kill them puts them **down** instead,
and a medic can bring them back. Part of the `TFP_AddonsAIO` addon (Medical Menu feature), so no extra mod is needed.

## Rules

| Situation | Result |
| --- | --- |
| Damage that would kill (vanilla) | **Down**: unconscious, does not wake up on its own |
| Downed and nobody helps | Stays down. There is no fixed timer, only blood loss and cardiac arrest kill |
| Blood runs out (bleeding is not stopped) | Dead (vanilla rule, also while down) |
| One hit to the head with ≥ `m_fHeadshotInstakillFactor` × head max health (after armor) | Dead instantly |
| One hit to any body part with ≥ `m_fOverkillFactor` × its max health (explosions, big calibers) | Dead instantly |
| Game Master "kill" | Dead |
| Downed player uses **Respawn** in the pause menu | Dead (give up) |
| Normal vanilla knockout (resilience) | Unchanged, wakes up on its own |

Players and AI have **separate** values (e.g. players survive a hit up to 3x a body part's health, AI only 2x). AI is off by default.

## Pulse and blood

A revive needs **two things**: a pulse and enough blood.

- The heart rate of a downed character follows the blood level: about 60 bpm at full blood, rising to about
  140 bpm just above the cardiac arrest level. It is shown in the medical menu (`Pulse: 92 bpm`).
- Below `m_fCardiacArrestBloodScaled` the heart stops (`NO PULSE`). Without a pulse the character dies after
  `m_fCardiacArrestTimeout` seconds. The heart does **not** restart by itself, not even when blood is restored: it needs **CPR**.
- Revive additionally needs blood ≥ `m_fReviveMinBloodScaled`.

## CPR

1. Medical menu on a patient without pulse → **Start CPR**.
2. While CPR runs, the cardiac arrest timer starts over every second, so **CPR keeps the patient alive** as long as it
   goes on, even with very little blood.
3. The heart can only restart when blood is above the cardiac arrest level. Until then CPR just keeps the patient alive
   (a second medic gives saline). After every `m_fCPRCycleSeconds` (15 s) with enough blood there is a
   `m_fCPRSuccessChance` (30%) chance that the heart restarts ("Heartbeat restored").
4. CPR stops on success, with **Stop CPR**, or when the medic is too far away or incapacitated. The timer then runs again.
5. Then bandage, give saline up to the minimum blood level and **Revive patient**.

Vanilla blood loss death (blood hit zone empty) can still not be stopped by CPR.

**CPR animation (experimental).** While CPR runs, the medic is put into an invisible one-seat helper
(`Prefabs/Helpers/TFP_CPRHelperCompartment.et`) next to the patient. Its animation graph plays the vanilla clips
`anims/anm/player/injury/p_cro_revive_CPR_in/loop/out.anm`. Same idea as ACE-Anvil's CPR helper, but our own files.
Switch it off with `m_bCPRAnimation 0` if it misbehaves, CPR works without it.

Safety nets: if the medic cannot enter, the helper is removed after 5 s. At the end of CPR the medic gets out with
the Out animation, or is teleported out after 3 s. The helper is never deleted while the medic is still inside.
Known unknowns: the kneeling position next to the patient (tuned for a patient lying on the back), the animation graph
(untested), and multiplayer.

Vanilla reference: the blood hit zone knocks a character out at about 33% blood (value from the vanilla prefab as
quoted by a workshop mod, not in the script source). Where vanilla death by blood loss is exactly is not known yet.

There is no CPR / epinephrine yet, so a stopped heart only restarts through blood.

## Reviving

1. Look at the downed player → **Open Medical Menu**. The status line shows `DOWN`, pulse and blood.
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
| `m_fHeadshotInstakillFactor` | 3 | 2 | Headshot instakill at this multiple of head max health, 0 = never |
| `m_fOverkillFactor` | 5 | 5 | Instakill at this multiple of any body part's max health, 0 = never |

Global:

| Setting | Default | Meaning |
| --- | --- | --- |
| `m_bReviveRequiresNoBleeding` | 1 | All bleeding must be stopped before a revive |
| `m_fReviveDuration` | 10 | Revive time in seconds |
| `m_fReviveMaxDistance` | 3 | Max medic distance in meters |
| `m_fReviveHealthScaled` | 0.3 | Minimum health after revive |
| `m_fReviveMinBloodScaled` | 0.5 | Blood level (0..1) needed to revive. Vanilla knocks out at ~33% |
| `m_fCardiacArrestBloodScaled` | 0.2 | Below this blood level the heart stops |
| `m_fCardiacArrestTimeout` | 120 | Seconds without pulse before death |
| `m_fCPRCycleSeconds` | 15 | Seconds per CPR cycle |
| `m_fCPRSuccessChance` | 0.3 | Chance per cycle that the heart restarts |
| `m_bCPRAnimation` | 1 | Play the CPR animation (medic kneels next to the patient) |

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
