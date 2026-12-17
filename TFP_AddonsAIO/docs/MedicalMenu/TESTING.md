# Testing in Enfusion Workbench

## 1. Open the project

**Option A – open directly**
1. Start Arma Reforger Tools → *Add Existing* → select `TFP_AddonsAIO/addon.gproj`.
2. If the project file is rejected, use option B.

**Option B – new project, copy files in**
1. Arma Reforger Tools → *Create New Project* → name `TFP_AddonsAIO`.
2. Copy the `Configs`, `UI` and `scripts` folders from this repo into the new project folder.
3. Restart Workbench so the resources get registered.

## 2. Compile scripts

1. Open the Script Editor (`F7` = compile).
2. Copy errors from the **Log Console** (including file name and line).

## 3. Check the layout

The layout was written by hand. Open `UI/layouts/TFP_MedicalMenu/TFP_MedicalMenu.layout` in the Layout Editor.
If it renders cleanly (dark panel, title, two empty columns), it is fine.

## 4. Test in game (local, single player)

1. World Editor → open a test world (e.g. a Game Master world such as `GM_Arland`) → **Play**.
2. Spawn an AI soldier next to you via Game Master and wound it (e.g. shoot it in the leg).
3. Carry bandages, a tourniquet, saline and morphine yourself.
4. Look at the AI → **"Open Medical Menu"**.

Checklist:

- [ ] The action appears on the wounded character and is called "Open Medical Menu".
- [ ] The menu opens and the mouse cursor is visible.
- [ ] The body figure is a human silhouette (head, chest, abdomen, arms, legs) with dark outlines, not boxes.
  If it is missing completely, look for `Could not create the canvas widget` or `No shape for body part` in the log.
- [ ] The body figure shows 7 parts colored by health; bleeding parts show a blood drop icon.
- [ ] Clicking a body part selects it (white outline) and updates the item list. Hover shows a grey outline.
  Clicks only count inside the shape of a part (not in its bounding box).
- [ ] The red X in the top right corner closes the menu.
- [ ] For a bleeding body part, the right column lists bandage/tourniquet with count.
- [ ] Clicking a bandage: item goes into hand, treatment animation plays, bleeding stops.
- [ ] The bandage is gone from the inventory afterwards.
- [ ] Apply a tourniquet and remove it again with "Remove tourniquet" (it returns to the inventory).
- [ ] Saline and morphine work.
- [ ] Walking away (> 3 m) closes the menu with a hint.
- [ ] `ESC` closes the menu.

## 5. Multiplayer test (important!)

The critical part is whether the action is replicated correctly from client to server.

1. Workbench → *Play* → **Peer Tool** (local server and client), or a dedicated server with the mod.
2. Two players: one wounded, the other treats via the menu.
3. Check: does the patient see the treatment? Does the bleeding stop for the patient and on the server?

If single player works but multiplayer does not, the cause is most likely
`TFP_MedicalTreatment.PerformUserAction` (`ActionsPerformerComponent.PerformAction`). In that case we add our
own server RPC via `SCR_PlayerController` (the same approach ACE uses).

## Known limitations (prototype)

- Only for **other** characters; self-treatment is already covered by the vanilla inventory.
- The action only shows when the patient is injured (condition inherited from vanilla "Inspect casualty").
- Fractures are not shown yet.
- UI texts are hard-coded English; body part and item names come from the game's localization.

## Down / revive system

See [REVIVE.md](REVIVE.md) for the rules. For a single player test:

1. In `Configs/TFP_Revive/TFP_ReviveSettings.conf` temporarily set `m_AI` → `m_bEnabled 1`.
2. Restart Workbench (or recompile scripts), play a Game Master world, spawn an AI.
3. Shoot the AI in the torso until it would normally die.

Checklist:

- [ ] The AI does not die but falls unconscious. Log: `[TFP_Revive] ... is down`.
- [ ] Medical menu on it shows `DOWN`, pulse and blood, and a **Revive patient** button.
- [ ] While it bleeds, Revive answers "Stop all bleeding first".
- [ ] After bandaging: Revive → "Reviving..." → after 10 s "Patient revived", the AI wakes up.
- [ ] Walking away during the 10 s gives "Revive failed: Patient is too far away".
- [ ] Not reviving: the AI stays down as long as it does not bleed. With bleeding it ends in cardiac arrest and dies (`died: cardiac arrest`).
- [ ] A rifle headshot: down or dead? A grenade right next to it: dead? (tune the instakill factors)
- [ ] With AI disabled, let an AI shoot **you**: you go down and get the "Down" hint.
      Pause menu → Respawn still works.

- [ ] Mission header: add a TFP Revive section with different player/AI values and check they apply.

- [ ] Pulse shows in the menu (bpm rises as blood drops). Bleed a downed player until blood < 20%: `NO PULSE`
      with countdown. Saline brings the pulse back, otherwise death after 120 s (`died: cardiac arrest`).
- [ ] No pulse: menu shows `NO PULSE, CPR needed`. Saline alone does NOT bring the pulse back.
- [ ] **Start CPR** → "Performing CPR..." → within a few cycles "Heartbeat restored" and a bpm value shows. Arrest timer pauses meanwhile.
- [ ] CPR animation: the medic kneels next to the patient and compresses, then stands up when CPR ends. If he stays
      stuck, floats or the log shows `[TFP_CPR]` warnings, send the log and set `m_bCPRAnimation 0`.
- [ ] Walking away stops CPR with a message. **Stop CPR** works. Second medic cannot start CPR while one is active.
- [ ] Revive is refused below 50% blood ("Not enough blood to wake up").

Multiplayer (dedicated server + 2 clients) is the important test: revive goes through a server RPC.

Please send the log lines with `TFP_Revive` and any script errors.

## Solo test with AI patients (single player)

1. Edit `Configs/TFP_Revive/TFP_ReviveSettings.conf`: in the `m_AI` block set `m_bEnabled 1`.
   Optional for faster tests: `m_fBleedOutTime 120`, `m_fCPRSuccessChance 1`, and `m_bTestStartInCardiacArrest 1`
   (every downed character starts without pulse, so CPR can be tested immediately).
2. Restart Workbench completely (the config is cached while scripts are loaded), then Play a world with AI.
3. Shoot an AI in the torso or leg until it drops (headshots with a rifle may kill instantly, that is intended).
   Log shows `[TFP_Revive] AI ... is down`.
4. Walk to the AI (within 3 m), perform **Open Medical Menu**, check status `DOWN`, pulse or `NO PULSE`, blood %.
5. Stop bleeding (bandage/tourniquet), start CPR if there is no pulse, give saline if blood < 50%, click **Revive patient**.

Not testable solo: reviving a downed *player* (needs a second human), the player's own "You are down" hint and
the pause menu Respawn while down (shoot yourself via an AI instead: set `m_Players` enabled, let an AI down you).
