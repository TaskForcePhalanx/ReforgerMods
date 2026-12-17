# Testing TFP_Arsenal in Enfusion Workbench

Everything here is **untested** – written against the vanilla script sources, not compiled yet.

## 1. Open and compile

1. Arma Reforger Tools → *Add Existing* → `C:\repos\ReforgerMods\TFP_AddonsAIO\addon.gproj`
   (if rejected: create a new project `TFP_AddonsAIO` and copy `Configs`, `UI`, `scripts` into it, then restart Workbench).
2. Script Editor → compile (`F7`). Send the errors from the Log Console (file + line).
3. Open `UI/layouts/TFP_Arsenal/TFP_ArsenalMenu.layout` in the Layout Editor. The widgets are placed from script,
   so in the editor they are small boxes in the top left of a dark panel – that is expected.

## 2. Game Master side (single player)

World Editor → a Game Master world (e.g. `GM_Arland`) → **Play** → open Game Master.

- [ ] Place a vanilla arsenal box. Right click it: the context menu has **TFP Arsenal**.
- [ ] Clicking it opens the editor: categories left with counts `(allowed/total)`, items in the middle.
- [ ] Log contains `[TFP_Arsenal] Catalog built: N items` – please send N.
- [ ] Do the item names look right? (Some may show as prefab file names – tell me which.)
- [ ] Are items in the right categories? Anything in *Other* that should be somewhere else?
- [ ] Clicking an item toggles `[X]` / `[ ]`. Search filters across all categories.
- [ ] *Faction: …* cycles factions, *Add faction items* ticks that faction's items.
- [ ] *Mode* cycles Vanilla → Full → Whitelist. **SAVE** shows "Arsenal saved".

## 3. Player side

Leave Game Master, walk to the box.

- [ ] The box action is now called **Open Arsenal** and opens the TFP menu (in Vanilla mode: the normal inventory).
- [ ] Only allowed items are listed. Character preview on the right, rotates with mouse drag.
- [ ] Click a rifle: it replaces your rifle, the old one is gone (not on the ground).
- [ ] Click a launcher: it goes into the launcher slot and does **not** replace the rifle.
- [ ] Click a pistol, helmet, uniform, pants, vest, backpack, boots, gloves – each replaces the old item.
- [ ] Swap a vest/backpack with items in it: the items end up in the inventory.
- [ ] Magazines: only compatible ones are listed; toggle the filter in the toolbar. `+` (click) adds, `-` removes.
- [ ] Walking away (> 10 m) closes the menu with a hint. `ESC` and the red X close it.

If the box still opens the vanilla inventory in TFP mode, the box uses a different action than
`SCR_OpenStorageAction` – please tell me the action class on the box prefab (ActionsManagerComponent).

## 3b. Container content, attachments, loadouts (new)

- [ ] Select *Vest* on the left: the right panel shows tabs (Ammo, Grenades, ...). Click a magazine: it appears in the vest (check in the vanilla inventory), `x1` shows next to it, `-` removes it again.
- [ ] Same for uniform and backpack. Without a worn vest the panel says so.
- [ ] Select *Primary weapon*: the right panel lists attachment slots (Optics, Muzzle, ...). Attach a scope, replace it with another, press *remove*. Attachments are visible on the weapon / preview.
- [ ] If slot names look odd or the list is empty although the arsenal has attachments: send me the weapon name.
- [ ] *Save loadout* (type a name in the top box first). Change gear, open *Loadouts*, click the saved loadout: gear is back (clothing, weapon, attachments, container content). The feedback line says how many items were skipped.
- [ ] *share*, then ask a second player (Peer Tool) to open *Loadouts*: it appears on the right and can be loaded. *keep* copies it into their own list.
- [ ] *Export* then *Import*: the loadout shows up in *My loadouts* (type a name first to rename it).
- [ ] Whitelist mode: loading a loadout with forbidden items skips exactly those.

## 3c. ACE3 style layout (new)

- [ ] Left column: slot buttons with the icon of the worn item (empty box if the slot is empty).
- [ ] Item list: every row has an item icon (vanilla item preview render), the name and the faction tag at the right ("US", "COMMON"...). If icons stay empty or the menu is slow to open, tell me (rows are capped at 100).
- [ ] Search box and **Sort: A-Z / Z-A** button above the left list and above the right list; both filter and sort their list.
- [ ] Top middle stats panel: slot name and item, rate of fire + fire mode (weapons), load % (vest/uniform/backpack), item weight.
- [ ] Bottom left: total carried weight in kg and lb. Bottom right: name and faction of the picked item.
- [ ] Right side: icon-less column of tabs at the far right, list with `[icon] name count [+] [-]` (0 is grey).
- [ ] Bottom bar: **HIDE** (hides the panels, press again to restore), **LOADOUTS** (toggle), **SAVE**, **EXPORT**, **IMPORT**, **ITEMS: MY WEAPONS / ALL** (ammo filter), **TRY** (closes the arsenal).
- [ ] Not available (the game scripts do not expose them): accuracy, range, impact, ballistic protection, explosive resistance, mod icons.

## 4. Multiplayer (Peer Tool or dedicated server)

- [ ] Game Master saves a whitelist → a client sees the same items.
- [ ] A client who joins **after** the save also sees the whitelist (RplSave/RplLoad).
- [ ] Client equips / adds / removes items, other players see the new gear.
- [ ] A normal player (no Game Master) cannot change the config (server answers "Only a Game Master can configure the arsenal").

## Known limitations

- Whitelists are not saved with the scenario / persistence yet.
- Items must be registered in an entity item catalog (faction or general) to appear – same as vanilla.
- The editor lists at most 150 rows at once; use categories or the search.
