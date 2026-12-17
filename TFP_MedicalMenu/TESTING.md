# Testen im Enfusion Workbench

Der Code wurde **ohne Workbench** geschrieben. Die Spiel-APIs wurden gegen die offiziellen Vanilla-Skripte
(Reforger 1.9) geprüft, kompiliert wurde aber noch nichts. Rechnet mit ein bis zwei Runden Fehlerkorrektur.

## 1. Projekt öffnen

**Variante A – direkt öffnen**
1. Arma Reforger Tools starten → *Add Existing* → `TFP_MedicalMenu/addon.gproj` auswählen.
2. Falls die Projektdatei abgelehnt wird, Variante B nehmen.

**Variante B – neues Projekt, Dateien reinkopieren**
1. Arma Reforger Tools → *Create New Project* → Name `TFP_MedicalMenu`.
2. Die Ordner `Configs`, `UI` und `scripts` aus diesem Repo in den neuen Projektordner kopieren.
3. Workbench neu starten, damit die Ressourcen registriert werden.

## 2. Skripte kompilieren

1. Script Editor öffnen (`F7` = Compile).
2. Fehler aus dem **Log/Console**-Fenster kopieren und an Claude schicken (inklusive Dateiname und Zeile).

## 3. Layout prüfen

Das Layout wurde von Hand geschrieben. Öffnet `UI/layouts/TFP_MedicalMenu/TFP_MedicalMenu.layout` im Layout
Editor. Wenn es dort sauber angezeigt wird (dunkles Panel, Titel, zwei leere Spalten), passt es.
Falls der Editor meckert, die Meldung schicken.

## 4. Im Spiel testen (lokal, ein Spieler)

1. World Editor → eine Testwelt öffnen (z. B. `GM_Arland` / eine Game-Master-Welt) → **Play**.
2. Im Game Master einen KI-Soldaten neben euch spawnen und verwunden (z. B. Schaden per GM-Attribut oder anschießen).
3. Selbst Bandagen, Tourniquet, Kochsalz und Morphin im Inventar haben.
4. KI anschauen → **„Medizinisches Menü öffnen“**.

Checkliste:

- [ ] Aktion erscheint am verwundeten Charakter und heißt „Medizinisches Menü öffnen“.
- [ ] Menü öffnet sich, Mauszeiger ist sichtbar.
- [ ] Links stehen 7 Körperteile mit %, blutende sind mit `BLUTET` markiert.
- [ ] Beim blutenden Körperteil stehen rechts Bandage/Tourniquet mit Anzahl.
- [ ] Klick auf Bandage: Item kommt in die Hand, Heil-Animation am Patienten läuft, Blutung stoppt.
- [ ] Die Bandage ist danach aus dem Inventar verschwunden.
- [ ] Tourniquet anlegen und mit „Tourniquet abnehmen“ wieder entfernen (es landet wieder im Inventar).
- [ ] Kochsalz und Morphin funktionieren.
- [ ] Wegrennen (> 3 m) schließt das Menü mit Hinweis.
- [ ] `ESC` schließt das Menü.

## 5. Multiplayer testen (wichtig!)

Der kritische Punkt ist, ob die Aktion vom Client korrekt zum Server repliziert wird.

1. Workbench → *Play* → **Peer Tool** (lokaler Server und Client) oder einen eigenen Dedicated Server mit dem Mod.
2. Zwei Spieler: einer verwundet, der andere behandelt über das Menü.
3. Prüfen: Sieht der Patient die Behandlung? Stoppt die Blutung auch beim Patienten und auf dem Server?

Wenn im Singleplayer alles geht, im Multiplayer aber nicht, liegt es sehr wahrscheinlich an
`TFP_MedicalTreatment.PerformUserAction` (`ActionsPerformerComponent.PerformAction`). Dann bauen wir
einen eigenen Server-RPC über den `SCR_PlayerController`. ACE macht das genauso.

## Bekannte Einschränkungen (Prototyp)

- Nur für **andere** Charaktere. Für sich selbst gibt es ja schon das Vanilla-Inventar.
- Die Aktion erscheint nur, wenn der Patient verletzt ist. Diese Bedingung stammt aus der Vanilla-Aktion „Verwundeten untersuchen“.
- Brüche werden noch nicht angezeigt.
- Texte sind fest auf Deutsch, Körperteil- und Itemnamen kommen aus der Spiel-Lokalisierung.
- Das Menü ist bewusst schlicht gehalten: Es nutzt Vanilla-Textbuttons und hat noch keine Körpergrafik.
