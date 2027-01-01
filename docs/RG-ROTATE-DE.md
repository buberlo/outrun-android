# OutRun Online Arcade auf dem RG Rotate

[Projektübersicht](../README.md) · [Englische Entwicklerdokumentation](RG-ROTATE.md) · [Messprotokoll](RG-ROTATE.md#sustained-test-on-stock-android)

Die Android-App läuft nativ auf ARM64 und verwendet den mitgelieferten Vulkan-Treiber des Handhelds. Das Bild füllt den quadratischen Bildschirm. Du brauchst weder Root noch einen zusätzlichen Grafiktreiber.

**Du brauchst eine eigene Kopie des Spiels.** Unterstützt wird das XBLA-Basispaket mit der Titel-ID `58410968` und der Version `0.0.1.5`. Der Build übersetzt den Programmcode aus deiner Kopie und bindet ihn in deine APK ein. Deshalb gibt es hier nur den Quellcode für den Port. Die Spieldaten überträgt das Installationsskript separat.

## Wenn die App schon installiert ist

Öffne OutRun auf dem Rotate und drücke **Start**. Wähle im Einzelspielermodus mit dem Steuerkreuz dein Auto, das Getriebe und den Spielmodus aus. Bestätige mit **A**. Für den ersten Versuch eignen sich der F50 mit Automatik und der OutRun-Modus.

| Taste | Funktion |
|---|---|
| Steuerkreuz | Menüs bedienen, im Rennen nach links und rechts lenken |
| R2 | Gas geben |
| L2 | Bremsen |
| A / B | Bestätigen / zurück |
| Start | Starten oder pausieren |

Die Einstellung **Auto** verwendet eine quadratische Projektion. Bei 50 % Renderauflösung zeichnet das Spiel die 3D-Szene mit 360 × 360 Pixeln und gibt das Bild mit 720 × 720 Pixeln aus. Für die gemessene Leistung lass die Renderauflösung bei 50 % und MSAA bei 1×. Die Alternative 4:3 zeigt ein zentriertes Bild.

## Erste Installation

### 1. Mac vorbereiten

Die folgenden Schritte gelten für einen Mac mit Apple Silicon. Der Build für das Übersetzungswerkzeug hat macOS 26.0 als Zielversion. Verwende für die Build-Dateien ein separates Verzeichnis auf einem Volume, das Groß- und Kleinschreibung unterscheidet und symbolische Links unterstützt. Der Pfad darf keine Leerzeichen enthalten. Die Beispiele verwenden ein bereits eingehängtes APFS-Volume unter `/Volumes/OutRunBuild`.

| Werkzeug | Getestete Konfiguration |
|---|---|
| Mac | Git, Apple Clang, Homebrew LLVM, CMake 4, Ninja, Python ab 3.11, JDK 17 |
| Android SDK | Platform 35, Platform-Tools mit ADB, Build-Tools 35.0.0 |
| NDK und CMake im Android SDK | NDK 29.0.14206865, CMake 3.22.1 für DXC |
| Handheld | RG Rotate mit Android 12, Unisoc T618 und Mali-G52 |

Installiere die Android-Komponenten über den SDK Manager. In [environment.sh](../tools/rotate/environment.sh) findest du die Vorgaben für die Werkzeugpfade. Passe die Variablen an, wenn du andere Verzeichnisse verwendest. Führe die folgenden Befehle im selben Terminal aus.

```bash
git clone https://github.com/buberlo/outrun-android.git
cd outrun-android
export OUTRUN_ROOT=/Volumes/OutRunBuild
export ANDROID_HOME="${ANDROID_HOME:-$HOME/Library/Android/sdk}"
export PATH="$ANDROID_HOME/platform-tools:$PATH"
python3 --version
adb version
```

### 2. Spiel importieren und APK bauen

Suche in deiner Kopie im Ordner `58410968/000D0000` die Datei des Basisspiels. Ersetze den Beispielpfad durch den vollständigen Dateipfad. Der Import erwartet eine einzelne STFS-Datei. Ein Ordner, ein Titelupdate oder eine einzelne `default.xex` reichen für diesen Befehl nicht aus.

```bash
GAME_FILE="/Pfad/zu/58410968/000D0000/DATEI_DES_BASISSPIELS"
bash tools/rotate/build.sh all "$GAME_FILE"
```

Der Import liest die Originaldatei, entpackt sie lokal und prüft die SHA-256-Prüfsumme der enthaltenen `default.xex`. Für den ersten Build lädt das Skript die in [fetch.sh](../tools/rotate/fetch.sh) festgelegten Quellcode-Abhängigkeiten. Anschließend erzeugt es den C++-Code, baut die ARM64-Bibliotheken und prüft die Signatur der APK.

| Lokaler Pfad | Inhalt |
|---|---|
| `private/assets/` | Entpackte Spieldaten |
| `generated/default/` | Aus deiner Kopie erzeugter C++-Code |
| `$OUTRUN_ROOT/apk/outrun.apk` | Persönliche APK, standardmäßig mit `private/android/` verknüpft |
| `~/.android/outrun-rotate-private.p12` | Signaturschlüssel für diese und spätere Installationen |
| `private/profiles/` | Optionale lokale Compilerprofile |

Bewahre den Schlüssel sicher auf. Android akzeptiert ein Update nur mit passender Signatur. Halte die genannten Dateien aus öffentlichen Repositories, Releases und Fehlerberichten heraus.

### 3. Auf den Rotate übertragen

Aktiviere USB-Debugging auf dem Rotate, verbinde ihn per USB und bestätige den Zugriff des Macs auf dem Handheld. Lass dir die angeschlossenen Geräte anzeigen.

```bash
adb devices -l
```

Übernimm die Seriennummer aus der ersten Spalte der Zeile für den Rotate. Der Gerätestatus muss `device` sein. Prüfe vor dem Installieren, dass die Modellabfrage `RG Rotate` ergibt.

```bash
export SERIAL="SERIENNUMMER_DES_ROTATE"
adb -s "$SERIAL" shell getprop ro.product.model
bash tools/rotate/install.sh "$SERIAL"
adb -s "$SERIAL" shell am start -W -n outrun.recomp/outrun.recomp.Game
```

Das Skript prüft das Modell und die APK. Bei der ersten Installation überträgt es die Spieldaten in den privaten App-Speicher und verifiziert jede Datei. Die APK allein enthält diese Daten nicht. Warte auf die Erfolgsmeldung, bevor du das USB-Kabel abziehst.

## Die getestete Leistung erreichen

Der normale Erstbuild enthält noch kein Compilerprofil. Für die Messungen wurde ein Profil direkt auf dem Rotate während eines Rennens aufgezeichnet. Mit diesem Profil kann der Compiler häufig ausgeführte Funktionen gezielt optimieren.

Baue und installiere zuerst die Trainingsversion.

```bash
OUTRUN_ROTATE_PGO=TRAIN bash tools/rotate/build.sh apk
bash tools/rotate/install.sh "$SERIAL"
adb -s "$SERIAL" shell am start -W -n outrun.recomp/outrun.recomp.Game
```

Fahre ein Rennen mindestens 88 Sekunden lang. Lass die App geöffnet und führe im Projektverzeichnis die folgenden Befehle aus. Das Skript prüft, ob das Spiel das Profil vollständig geschrieben hat. Nur bei erfolgreicher Prüfung wird die optimierte Version gebaut und installiert.

```bash
profile=$(bash tools/rotate/merge-profile.sh "$SERIAL") &&
  OUTRUN_ROTATE_PGO="$profile" bash tools/rotate/build.sh apk &&
  bash tools/rotate/install.sh "$SERIAL"
```

Öffne danach OutRun erneut. Die Trainingsversion ist langsamer. Verwende für die beiden Builds denselben Quellstand und dieselbe NDK-Version. Ein späterer Build ohne `OUTRUN_ROTATE_PGO` schaltet die Profiloptimierung wieder aus.

## Was auf dem Gerät gemessen wurde

Der Test lief mit dem serienmäßigen Vulkan-Treiber 1.1.191. Das Limit von 34 FPS gilt während der Fahrt. Das Spiel behält seine normale Zeitmessung und Fahrphysik.

| Messgröße | Ergebnis |
|---|---:|
| Sitzung mit sieben Versuchen | 24 min 27 s |
| Rennintervalle einschließlich Rückkehr ins Menü | 21 min 30 s |
| Durchschnitt | 33,93 FPS |
| Niedrigster Wert in einem beliebigen vollen Sekundenfenster | **30 FPS** |
| Von Android bestätigte Einzelbilder | 43.906 |
| 95. Perzentil der Bildabstände | 33,2 ms |
| Längster Bildabstand | 99,5 ms |

Das Spiel meldete die tatsächlichen Präsentationszeiten über Vulkan. Die Auswertung verglich sie mit den Zeitstempeln von Androids SurfaceFlinger. Einzelne kurze Ruckler sind trotz des erreichten Sekundenminimums möglich.

Die Teststeuerung erreichte von Palm Beach aus links die Bay Area und rechts den National Park. Alle sieben Versuche endeten wegen Zeitablaufs in der zweiten Etappe. Ein weiterer Versuch im Time-Attack-Modus erreichte die Bay Area mit mindestens 31 FPS. Die Etappen drei bis fünf und ein vollständiger Zieleinlauf sind noch ungeprüft. Das [Messprotokoll](RG-ROTATE.md#sustained-test-on-stock-android) enthält die Einzelwerte und die Temperaturmessungen.

## Updates und Fehlerbehebung

Lass die App bei einem Update installiert. **Eine Deinstallation löscht die privaten Spielstände und Spieldaten.** Das Installationsskript sichert vorhandene Spielstände und Einstellungen unter `$OUTRUN_ROOT/backup.*` und installiert mit derselben Signatur über die vorhandene App.

Bei Änderungen am Spielcode genügt `bash tools/rotate/build.sh apk`. Für die profiloptimierte Variante wiederhole den Profilablauf oben. Wenn sich SDK-Patches geändert haben, führe vorher `bash tools/rotate/sdk.sh prepare` und `bash tools/rotate/sdk.sh android` aus. Für Plume-Patches verwende zusätzlich `bash tools/rotate/sdk.sh renderer`.

| Problem | Nächster Schritt |
|---|---|
| `Unsupported or missing default.xex` | Prüfe Titel-ID, Version und die gewählte Basispaketdatei. |
| `unauthorized` bei ADB | Entsperre den Rotate und bestätige den Debugging-Dialog für den Mac. |
| Android lehnt das Update ab | Vergleiche den verwendeten Signaturschlüssel mit dem der ersten Installation. |
| Das Spiel startet ohne Daten | Führe das Installationsskript mit der richtigen Seriennummer erneut aus. |
| Das Profil fehlt | Fahre mit der Trainingsversion mindestens 88 Sekunden am Stück und starte das Zusammenführen vor dem nächsten App-Start. |
| Die Bildrate fällt ab | Prüfe Renderauflösung, MSAA und die installierte Build-Variante. Beende andere laufende Spiele und wiederhole denselben Streckenabschnitt. |

Für einen [Fehlerbericht](https://github.com/buberlo/outrun-android/issues) helfen der Commit aus `git rev-parse --short HEAD`, die Android-Version, der Spielmodus und eine kurze Beschreibung des Streckenabschnitts. Entferne persönliche Pfade und Seriennummern aus Logauszügen.
