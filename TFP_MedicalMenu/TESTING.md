# Testing in Enfusion Workbench

## 1. Open the project

**Option A – open directly**
1. Start Arma Reforger Tools → *Add Existing* → select `TFP_MedicalMenu/addon.gproj`.
2. If the project file is rejected, use option B.

**Option B – new project, copy files in**
1. Arma Reforger Tools → *Create New Project* → name `TFP_MedicalMenu`.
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
  If the parts are invisible or plain rectangles, the textures were not loaded: check the log for
  `TFP_BodyFigure_*.edds` errors (see README, "Body figure textures").
- [ ] The body figure shows 7 parts colored by health; bleeding parts show a blood drop icon.
- [ ] Clicking a body part selects it (white outline) and updates the item list. Hover shows a grey outline.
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
