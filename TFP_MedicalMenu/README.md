# TFP Medical Menu (Prototyp)

Medizinisches Menü wie in ACE3: Man sieht die Wunden eines **anderen** Spielers und behandelt sie
direkt aus dem eigenen Inventar. Man muss vorher nicht manuell eine Bandage o. Ä. in die Hand nehmen.

## Bedienung

1. Verwundeten Mitspieler (oder KI) anschauen.
2. Aktion **„Medizinisches Menü öffnen“** ausführen. Das ist die bisherige Vanilla-Aktion
   „Verwundeten untersuchen“, die beim Verwundeten ohnehin erscheint.
3. Links ein Körperteil wählen. Angezeigt werden Zustand in %, `BLUTET`, `Tourniquet` und `wird behandelt`.
4. Rechts erscheinen alle Items aus dem eigenen Inventar, die dort anwendbar sind. Ein Klick startet die Behandlung.
5. Bei angelegtem Tourniquet gibt es zusätzlich **„Tourniquet abnehmen“**.
6. `ESC` schließt das Menü. Es schließt sich auch automatisch, wenn der Patient weiter als 3 m entfernt oder tot ist.

## Wie es funktioniert

Der Mod baut **keine eigene Heil-Logik**, sondern macht automatisch genau das, was ein Spieler sonst von Hand macht:

1. Das gewählte Item wird über den Vanilla-`SCR_GadgetManagerComponent` in die linke Hand genommen.
2. Danach führt der Mod die passende Vanilla-Behandlungsaktion am Patienten aus (`SCR_BandageUserAction`,
   `SCR_TourniquetUserAction`, `SCR_SalineBagUserAction`, `SCR_MorphineUserAction`, …). Das läuft über den
   `ActionsPerformerComponent` des Sanitäters, also denselben Weg wie das Drücken der Aktionstaste.

Dadurch bleiben Animationen, Behandlungsdauer, Sanitäter-Bonus, Server-Prüfung und Replikation aus Vanilla erhalten.
Mods, die diese Aktionen erweitern (z. B. ACE Medical), sollten automatisch mitgehen.

Es werden **keine Prefabs überschrieben**: Die Vanilla-Aktion „Verwundeten untersuchen“ wird per `modded class` umgeleitet.

## Dateien

| Datei | Zweck |
| --- | --- |
| `addon.gproj` | Projektdatei, Abhängigkeit: Arma Reforger (`58D0FB3206B6F859`) |
| `Configs/System/chimeraMenus.conf` | Registriert das Menü (Layout + Klasse) |
| `UI/layouts/TFP_MedicalMenu/TFP_MedicalMenu.layout` | Menü-Layout (Panel, zwei Spalten, Statuszeilen) |
| `scripts/.../UI/TFP_MedicalMenu.c` | Menü-Logik |
| `scripts/.../Medical/TFP_MedicalTreatment.c` | Item in die Hand nehmen und Vanilla-Aktion ausführen |
| `scripts/.../Medical/TFP_MedicalMenuUtils.c` | Zustände auslesen, passende Items und Aktionen finden |
| `scripts/.../UserActions/SCR_InspectCasualtyUserAction.c` | „Verwundeten untersuchen“ öffnet jetzt das Menü |
| `scripts/.../UserActions/SCR_HealingUserAction.c` | Getter für den Consumable-Typ der Vanilla-Aktionen |

Geschrieben gegen die Vanilla-Skripte von **Reforger 1.9.0.47**.

Das Testen ist in [TESTING.md](TESTING.md) beschrieben.
