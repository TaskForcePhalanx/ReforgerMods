# TFP Medical Menu (prototype)

ACE3-style medical menu: see the wounds of **another** player and treat them directly from your own inventory,
without having to manually take a bandage or similar item into your hand first.

## Usage

1. Look at a wounded teammate (or AI).
2. Perform the **"Open Medical Menu"** action. It replaces the vanilla "Inspect casualty" action, which already
   shows up on wounded characters.
3. The left side shows a body silhouette (front view: the patient's right side is on the left of the screen).
   Body parts are colored by health (green → yellow → red), bleeding parts show a blood drop icon,
   parts with a tourniquet show a tourniquet icon. Click a body part to select it (white outline).
4. The right column shows the selected body part's state and every item in your inventory that can be applied
   to it. Click one to treat.
5. If a tourniquet is applied, there is also a **"Remove tourniquet"** button.
6. The red **X** in the top right corner (or `ESC`) closes the menu. It also closes automatically if the patient
   is more than 3 m away or dead.

## How it works

The mod contains **no healing logic of its own**. It automates exactly what a player would do by hand:

1. The selected item is taken into the left hand via the vanilla `SCR_GadgetManagerComponent`.
2. The matching vanilla treatment action on the patient is performed (`SCR_BandageUserAction`,
   `SCR_TourniquetUserAction`, `SCR_SalineBagUserAction`, `SCR_MorphineUserAction`, ...) through the medic's
   `ActionsPerformerComponent`, i.e. the same path as pressing the action key.

Animations, treatment duration, medic bonus, server checks and replication therefore stay vanilla.
Mods that extend these actions (e.g. ACE Medical) should work along automatically.

**No prefabs are overridden**: the vanilla "Inspect casualty" action is redirected via `modded class`.

## Files

| File | Purpose |
| --- | --- |
| `addon.gproj` | Project file, dependency: Arma Reforger (`58D0FB3206B6F859`) |
| `Configs/System/chimeraMenus.conf` | Registers the menu (layout + class) |
| `UI/layouts/TFP_MedicalMenu/TFP_MedicalMenu.layout` | Menu layout (panel, two columns, status lines) |
| `scripts/.../UI/TFP_MedicalMenu.c` | Menu logic, close button |
| `scripts/.../UI/TFP_MedicalBodyFigure.c` | Clickable body silhouette (built from script) |
| `UI/Textures/TFP_MedicalMenu/BodyFigure/` | Silhouette textures, one fill + one outline per body part |
| `scripts/.../Medical/TFP_MedicalTreatment.c` | Takes the item in hand and performs the vanilla action |
| `scripts/.../Medical/TFP_MedicalMenuUtils.c` | Reads patient state, finds applicable items and actions |
| `scripts/.../UserActions/SCR_InspectCasualtyUserAction.c` | "Inspect casualty" now opens the menu |
| `scripts/.../UserActions/SCR_HealingUserAction.c` | Getter for the consumable type of vanilla actions |

## Body figure textures

Each body part is a grayscale texture tinted from script, so one set of textures covers every health color.
The source is the front view drawing `tools/TFP_MedicalMenu/body_source.png` (made by TFP).
`tools/TFP_MedicalMenu/generate_body_figure.py` (Python 3 with numpy, scipy, Pillow, opencv-python-headless)
cuts the figure out, removes the highlights baked into the drawing, splits it into the 7 hit zones and writes the `.png` source, the `.edds` and the `.edds.meta` for every part and
prints the `CreatePart(...)` lines for `TFP_MedicalBodyFigure.c`. `tools/TFP_MedicalMenu/preview.png` shows the result.
To change the drawing, replace `body_source.png` (adjust the cut lines at the top of the script if needed), run it and paste the printed lines into the script file.
The GUIDs are derived from the file paths, so they stay the same when the script is re-run.

Written against the vanilla scripts of **Reforger 1.9.0.47**.

The addon also contains the TFP down / revive system (players go down instead of dying), see [REVIVE.md](REVIVE.md).

For testing see [TESTING.md](TESTING.md).
