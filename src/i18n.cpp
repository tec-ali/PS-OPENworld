#include "i18n.h"

#include <cstring>
#include <unordered_map>

static Language g_lang = LANG_ENGLISH;

void setLanguage(Language lang) { g_lang = lang; }
Language language() { return g_lang; }

const char* languageName(Language lang)
{
    return lang == LANG_GERMAN ? "Deutsch" : "English";
}

static const std::unordered_map<std::string, const char*>& germanTable()
{
    static const std::unordered_map<std::string, const char*> table = {
        // ---- tabs & header
        {"Browser", "Browser"},
        {"Downloads", "Downloads"},
        {"Files", "Dateien"},
        {"Settings", "Einstellungen"},
        {"PKG Browser & File Manager", "PKG-Browser & Dateimanager"},

        // ---- download widget
        {"Waiting to start", "Wartet auf Start"},
        {"No active downloads", "Keine aktiven Downloads"},
        {"{1} queued", "{1} in Warteschlange"},
        {"{1} completed", "{1} abgeschlossen"},
        {"{1} failed", "{1} fehlgeschlagen"},
        {"PKG files go to {1}", "PKG-Dateien landen in {1}"},
        {"Connecting\xE2\x80\xA6", "Verbinde\xE2\x80\xA6"},
        {"{1} left", "noch {1}"},

        // ---- footer hints
        {"Select", "Ausw\xC3\xA4hlen"},
        {"Cancel", "Abbrechen"},
        {"Download PKG", "PKG laden"},
        {"Open link", "Link \xC3\xB6" "ffnen"},
        {"Download link", "Link herunterladen"},
        {"Address / Search", "Adresse / Suche"},
        {"Stop loading", "Laden stoppen"},
        {"Back", "Zur\xC3\xBC" "ck"},
        {"Page options", "Seitenoptionen"},
        {"Pause / Resume", "Pause / Fortsetzen"},
        {"Cancel / Delete file", "Abbrechen / Datei l\xC3\xB6schen"},
        {"Remove from list", "Aus Liste entfernen"},
        {"More", "Mehr"},
        {"Open", "\xC3\x96" "ffnen"},
        {"Up one level", "Eine Ebene hoch"},
        {"Delete", "L\xC3\xB6schen"},
        {"Actions", "Aktionen"},
        {"Page", "Seite"},
        {"Change", "\xC3\x84ndern"},
        {"Full file system access", "Voller Dateisystem-Zugriff"},
        {"Sandboxed (no GoldHEN)", "Eingeschr\xC3\xA4nkt (kein GoldHEN)"},

        // ---- access status
        {"GoldHEN not detected - running sandboxed", "GoldHEN nicht erkannt \xE2\x80\x93 eingeschr\xC3\xA4nkter Modus"},
        {"GoldHEN jailbreak call failed", "GoldHEN-Jailbreak fehlgeschlagen"},
        {"Jailbreak applied, but /system is not readable", "Jailbreak aktiv, aber /system ist nicht lesbar"},
        {"Full access via GoldHEN SDK", "Vollzugriff \xC3\xBC" "ber GoldHEN SDK"},
        {"Desktop preview - normal user permissions", "Desktop-Vorschau \xE2\x80\x93 normale Benutzerrechte"},

        // ---- start page
        {"Start", "Start"},
        {"Bookmarks", "Lesezeichen"},
        {"No bookmarks yet. Open a page and press OPTIONS to add one.",
         "Noch keine Lesezeichen. \xC3\x96" "ffne eine Seite und dr\xC3\xBC" "cke OPTIONS, um eins hinzuzuf\xC3\xBCgen."},
        {"How it works", "So funktioniert's"},
        {"Press TRIANGLE to type an address or a search term.",
         "Dr\xC3\xBC" "cke DREIECK, um eine Adresse oder einen Suchbegriff einzugeben."},
        {"Links to .pkg files are downloaded straight into your PKG folder ({1}).",
         "Links zu .pkg-Dateien werden direkt in deinen PKG-Ordner geladen ({1})."},
        {"Any other link opens as a page. Press SQUARE on a link to download it instead.",
         "Alle anderen Links \xC3\xB6" "ffnen sich als Seite. Dr\xC3\xBC" "cke QUADRAT auf einem Link, um ihn stattdessen herunterzuladen."},
        {"Tip: share a folder from your PC with \"python -m http.server 8000\" and open http://<PC-IP>:8000 here.",
         "Tipp: Gib einen Ordner auf deinem PC mit \"python -m http.server 8000\" frei und \xC3\xB6" "ffne hier http://<PC-IP>:8000."},
        {"Downloads keep running while you browse or manage files. Progress is shown in the top right.",
         "Downloads laufen weiter, w\xC3\xA4hrend du surfst oder Dateien verwaltest. Der Fortschritt steht oben rechts."},
        {"Local PC (python -m http.server)", "Lokaler PC (python -m http.server)"},
        {"DuckDuckGo Lite search", "DuckDuckGo-Lite-Suche"},
        {"Find and download PKG files", "PKG-Dateien finden und herunterladen"},
        {"Browse any website or local server \xE2\x80\x94 .pkg links are saved straight into your PKG folder.",
         "Durchsuche Webseiten oder lokale Server \xE2\x80\x94 .pkg-Links werden direkt in deinen PKG-Ordner gespeichert."},
        {"App by {1}", "App von {1}"},

        // ---- browser
        {"The server answered with HTTP {1}", "Der Server antwortete mit HTTP {1}"},
        {"Could not load the page", "Seite konnte nicht geladen werden"},
        {"Download this file?", "Diese Datei herunterladen?"},
        {"Save to: {1}", "Speichern in: {1}"},
        {"Download", "Herunterladen"},
        {"Cannot create folder {1}", "Ordner {1} kann nicht erstellt werden"},
        {"Added to downloads: {1}", "Zu Downloads hinzugef\xC3\xBCgt: {1}"},
        {"Enter an address or search term", "Adresse oder Suchbegriff eingeben"},
        {"That address does not look valid", "Diese Adresse scheint ung\xC3\xBCltig zu sein"},
        {"Reload page", "Seite neu laden"},
        {"Show website", "Webseite anzeigen"},
        {"Updates", "Updates"},
        {"Check for a new version of OpenWorld and install it", "Nach einer neuen OpenWorld-Version suchen und installieren"},
        {"Checking...", "Wird gepr\xC3\xBC" "ft..."},
        {"Checking for updates...", "Suche nach Updates..."},
        {"Check failed", "Pr\xC3\xBC" "fung fehlgeschlagen"},
        {"Could not check for updates", "Konnte nicht nach Updates suchen"},
        {"Could not read the release information", "Release-Informationen konnten nicht gelesen werden"},
        {"Up to date", "Aktuell"},
        {"OpenWorld {1} is the latest version", "OpenWorld {1} ist die neueste Version"},
        {"Version {1} available", "Version {1} verf\xC3\xBC" "gbar"},
        {"Version {1} is available (installed: {2}).", "Version {1} ist verf\xC3\xBC" "gbar (installiert: {2})."},
        {"OpenWorld downloads and installs it, then closes. Start it again afterwards.", "OpenWorld l\xC3\xA4" "dt sie herunter, installiert sie und schlie\xC3\x9F" "t sich dann. Starte die App danach neu."},
        {"Update available", "Update verf\xC3\xBC" "gbar"},
        {"Update now", "Jetzt aktualisieren"},
        {"Later", "Sp\xC3\xA4" "ter"},
        {"Downloading update...", "Update wird geladen..."},
        {"Downloading update {1}", "Update {1} wird heruntergeladen"},
        {"Update download failed", "Update-Download fehlgeschlagen"},
        {"Installing...", "Wird installiert..."},
        {"OpenWorld update is installing. Start OpenWorld again when it is done.", "OpenWorld-Update wird installiert. Starte OpenWorld danach neu."},
        {"Update is installing", "Update wird installiert"},
        {"The new version is being installed by the system (see the PS4 notifications). OpenWorld closes now; start it again when the installation is finished.", "Die neue Version wird vom System installiert (siehe PS4-Benachrichtigungen). OpenWorld wird jetzt geschlossen; starte die App neu, wenn die Installation fertig ist."},
        {"Close OpenWorld", "OpenWorld schlie\xC3\x9F" "en"},
        {"Install it manually", "Manuell installieren"},
        {"Automatic installation not possible", "Automatische Installation nicht m\xC3\xB6" "glich"},
        {"The update was saved to {1}. Install it with the package installer (GoldHEN: Debug Settings \xE2\x86\x92 Game \xE2\x86\x92 Package Installer).", "Das Update wurde unter {1} gespeichert. Installiere es mit dem Paket-Installer (GoldHEN: Debug-Einstellungen \xE2\x86\x92 Spiel \xE2\x86\x92 Package Installer)."},
        {"This version is already installed", "Diese Version ist bereits installiert"},
        {"Ad blocker", "Werbeblocker"},
        {"Blocks ads and pop-ups in the website view (TOUCHPAD)", "Blockiert Werbung und Pop-ups in der Webseiten-Ansicht (TOUCHPAD)"},
        {"Show website directly (no downloads)", "Webseite direkt anzeigen (ohne Downloads)"},
        {"Download started", "Download gestartet"},
        {"Download started: {1}", "Download gestartet: {1}"},
        {"Back to the page", "Zur\xC3\xBC" "ck zur Seite"},
        {"The download runs in OpenWorld. You can keep browsing; close this view to see the progress.", "Der Download l\xC3\xA4uft in OpenWorld. Du kannst weiter surfen; schlie\xC3\x9F" "e diese Ansicht, um den Fortschritt zu sehen."},
        {"Show website in the system browser", "Webseite im System-Browser anzeigen"},
        {"Could not open the web view", "Webansicht konnte nicht ge\xC3\xB6" "ffnet werden"},
        {"Back in the link view: PKG links on this page can be downloaded here.", "Zur\xC3\xBC" "ck in der Link-Ansicht: PKG-Links dieser Seite kannst du hier herunterladen."},
        {"Add bookmark", "Lesezeichen hinzuf\xC3\xBCgen"},
        {"Download all {1} PKG files on this page", "Alle {1} PKG-Dateien dieser Seite laden"},
        {"Go to start page", "Zur Startseite"},
        {"Remove selected bookmark", "Ausgew\xC3\xA4hltes Lesezeichen entfernen"},
        {"Bookmark added", "Lesezeichen hinzugef\xC3\xBCgt"},
        {"Download all PKG files?", "Alle PKG-Dateien herunterladen?"},
        {"{1} files will be added to the queue.", "{1} Dateien werden zur Warteschlange hinzugef\xC3\xBCgt."},
        {"Download all", "Alle laden"},
        {"Added {1} files to downloads", "{1} Dateien zu Downloads hinzugef\xC3\xBCgt"},
        {"Bookmark removed", "Lesezeichen entfernt"},
        {"Loading cancelled", "Laden abgebrochen"},
        {"Enter an address or search the web", "Adresse eingeben oder im Web suchen"},
        {"Edit address", "Adresse bearbeiten"},
        {"{1} links", "{1} Links"},
        {"This page has no readable content.", "Diese Seite hat keinen lesbaren Inhalt."},
        {"SELECTED", "AUSGEW\xC3\x84HLT"},
        {"PKG package", "PKG-Paket"},
        {"Web link", "Weblink"},
        {"Downloads to your PKG folder", "Wird in deinen PKG-Ordner geladen"},
        {"Opens as a page", "\xC3\x96" "ffnet sich als Seite"},
        {"SAVE LOCATION", "SPEICHERORT"},
        {"Download now", "Jetzt laden"},
        {"Download as file", "Als Datei laden"},
        {"Move the cursor onto a link to see where it leads and where downloads are saved.",
         "Bewege den Cursor auf einen Link, um zu sehen, wohin er f\xC3\xBChrt und wo Downloads gespeichert werden."},
        {"PKG FOLDER", "PKG-ORDNER"},

        // ---- downloads
        {"Download complete: {1}", "Download abgeschlossen: {1}"},
        {"Download failed: {1}", "Download fehlgeschlagen: {1}"},
        {"Delete downloaded file?", "Heruntergeladene Datei l\xC3\xB6schen?"},
        {"The file will be removed from the storage.", "Die Datei wird vom Speicher entfernt."},
        {"File deleted", "Datei gel\xC3\xB6scht"},
        {"Cancel download?", "Download abbrechen?"},
        {"The partially downloaded data will be deleted.", "Die bereits geladenen Daten werden gel\xC3\xB6scht."},
        {"Cancel download", "Download abbrechen"},
        {"Keep", "Behalten"},
        {"Pause the download before removing it", "Pausiere den Download, bevor du ihn entfernst"},
        {"Clear finished downloads", "Fertige Downloads entfernen"},
        {"Open PKG folder in Files", "PKG-Ordner in Dateien \xC3\xB6" "ffnen"},
        {"Downloading", "L\xC3\xA4" "dt herunter"},
        {"Connecting", "Verbinde"},
        {"Queued", "Wartet"},
        {"Paused", "Pausiert"},
        {"Completed", "Fertig"},
        {"Failed", "Fehlgeschlagen"},
        {"Canceled", "Abgebrochen"},
        {"Active", "Aktiv"},
        {"Total speed", "Gesamttempo"},
        {"No downloads yet", "Noch keine Downloads"},
        {"Open a .pkg link in the Browser tab and it will show up here.",
         "\xC3\x96" "ffne einen .pkg-Link im Browser-Tab und er erscheint hier."},
        {"{1} of {2}", "{1} von {2}"},
        {"Paused at {1}", "Pausiert bei {1}"},
        {"Connecting to {1}\xE2\x80\xA6", "Verbinde mit {1}\xE2\x80\xA6"},
        {"Waiting \xC2\xB7 {1}", "Wartet \xC2\xB7 {1}"},
        {"Server responded with HTTP {1}", "Server antwortete mit HTTP {1}"},
        {"Cannot write to {1}", "Kann nicht schreiben: {1}"},
        {"Write failed (storage full?)", "Schreiben fehlgeschlagen (Speicher voll?)"},
        {"Connection error", "Verbindungsfehler"},
        {"Connection closed early ({1} of {2})", "Verbindung vorzeitig beendet ({1} von {2})"},
        {"Could not rename the finished file", "Fertige Datei konnte nicht umbenannt werden"},
        {"Network library not initialised", "Netzwerkbibliothek nicht initialisiert"},
        {"Invalid address", "Ung\xC3\xBCltige Adresse"},
        {"Could not connect", "Verbindung fehlgeschlagen"},
        {"Connection lost", "Verbindung verloren"},

        // ---- files
        {"Cannot open {1}: {2}", "{1} kann nicht ge\xC3\xB6" "ffnet werden: {2}"},
        {"This folder and everything inside it will be deleted.", "Dieser Ordner und sein gesamter Inhalt werden gel\xC3\xB6scht."},
        {"This file will be deleted.", "Diese Datei wird gel\xC3\xB6scht."},
        {"This cannot be undone.", "Das kann nicht r\xC3\xBC" "ckg\xC3\xA4ngig gemacht werden."},
        {"WARNING: this is a system location. Deleting it can break your console.",
         "WARNUNG: Das ist ein Systembereich. L\xC3\xB6schen kann deine Konsole besch\xC3\xA4" "digen."},
        {"Delete system item?", "Systemelement l\xC3\xB6schen?"},
        {"Delete permanently?", "Endg\xC3\xBCltig l\xC3\xB6schen?"},
        {"Delete anyway", "Trotzdem l\xC3\xB6schen"},
        {"Deleting {1}\xE2\x80\xA6", "L\xC3\xB6sche {1}\xE2\x80\xA6"},
        {"Deleting\xE2\x80\xA6 {1} items removed", "L\xC3\xB6sche\xE2\x80\xA6 {1} Elemente entfernt"},
        {"Deleted {1}", "{1} gel\xC3\xB6scht"},
        {"Delete failed: {1}", "L\xC3\xB6schen fehlgeschlagen: {1}"},
        {"New folder", "Neuer Ordner"},
        {"Rename", "Umbenennen"},
        {"Go to path\xE2\x80\xA6", "Gehe zu Pfad\xE2\x80\xA6"},
        {"Refresh", "Aktualisieren"},
        {"Hide hidden files", "Versteckte Dateien ausblenden"},
        {"Show hidden files", "Versteckte Dateien anzeigen"},
        {"Jump to /", "Springe zu /"},
        {"Jump to /data", "Springe zu /data"},
        {"Jump to PKG folder", "Springe zum PKG-Ordner"},
        {"Jump to /user", "Springe zu /user"},
        {"Jump to USB (/mnt/usb0)", "Springe zu USB (/mnt/usb0)"},
        {"Jump to /mnt", "Springe zu /mnt"},
        {"File actions", "Dateiaktionen"},
        {"New folder name", "Name des neuen Ordners"},
        {"Folder created", "Ordner erstellt"},
        {"Could not create folder: {1}", "Ordner konnte nicht erstellt werden: {1}"},
        {"Renamed", "Umbenannt"},
        {"Rename failed: {1}", "Umbenennen fehlgeschlagen: {1}"},
        {"Go to path", "Gehe zu Pfad"},
        {"An item with this name already exists", "Ein Element mit diesem Namen existiert bereits"},
        {"Refusing to delete the root directory", "Das Stammverzeichnis wird nicht gel\xC3\xB6scht"},
        {"{1} items", "{1} Elemente"},
        {"NAME", "NAME"},
        {"SIZE", "GR\xC3\x96\xC3\x9F" "E"},
        {"MODIFIED", "GE\xC3\x84NDERT"},
        {"This folder cannot be opened", "Dieser Ordner kann nicht ge\xC3\xB6" "ffnet werden"},
        {"This folder is empty", "Dieser Ordner ist leer"},
        {"Press TRIANGLE for actions such as creating a new folder.",
         "Dr\xC3\xBC" "cke DREIECK f\xC3\xBCr Aktionen wie \"Neuer Ordner\"."},
        {"DETAILS", "DETAILS"},
        {"Type", "Typ"},
        {"Folder", "Ordner"},
        {"PS4 package", "PS4-Paket"},
        {"File", "Datei"},
        {"Size", "Gr\xC3\xB6\xC3\x9F" "e"},
        {"Modified", "Ge\xC3\xA4ndert"},
        {"System location", "Systembereich"},
        {"ACCESS", "ZUGRIFF"},

        // ---- settings
        {"PKG download folder", "PKG-Downloadordner"},
        {"Where .pkg files are saved (default /data/pkg)", "Wo .pkg-Dateien gespeichert werden (Standard /data/pkg)"},
        {"Other downloads folder", "Ordner f\xC3\xBCr andere Downloads"},
        {"Where all non-PKG files are saved", "Wo alle anderen Dateien gespeichert werden"},
        {"Folder for other downloads", "Ordner f\xC3\xBCr andere Downloads"},
        {"Ask before downloading", "Vor dem Download fragen"},
        {"Show a confirmation before a download starts", "Best\xC3\xA4tigung anzeigen, bevor ein Download startet"},
        {"System notifications", "Systembenachrichtigungen"},
        {"Notify when a download finishes or fails", "Benachrichtigen, wenn ein Download fertig ist oder fehlschl\xC3\xA4gt"},
        {"Show files starting with a dot in the file manager", "Dateien mit Punkt am Anfang im Dateimanager zeigen"},
        {"Language", "Sprache"},
        {"Automatic uses the console's system language", "Automatisch nutzt die Systemsprache der Konsole"},
        {"Automatic ({1})", "Automatisch ({1})"},
        {"Reset settings", "Einstellungen zur\xC3\xBC" "cksetzen"},
        {"Restore the default folders and options", "Standardordner und -optionen wiederherstellen"},
        {"Exit application", "App beenden"},
        {"Close OpenWorld and return to the home screen", "OpenWorld schlie\xC3\x9F" "en und zum Startbildschirm zur\xC3\xBC" "ckkehren"},
        {"Changes are saved automatically to {1}", "\xC3\x84nderungen werden automatisch gespeichert in {1}"},
        {"PKG folder set to {1}", "PKG-Ordner gesetzt auf {1}"},
        {"Download folder set to {1}", "Downloadordner gesetzt auf {1}"},
        {"Reset settings?", "Einstellungen zur\xC3\xBC" "cksetzen?"},
        {"All settings return to their defaults. Bookmarks are kept.",
         "Alle Einstellungen werden zur\xC3\xBC" "ckgesetzt. Lesezeichen bleiben erhalten."},
        {"Reset", "Zur\xC3\xBC" "cksetzen"},
        {"Settings reset", "Einstellungen zur\xC3\xBC" "ckgesetzt"},
        {"Exit OpenWorld?", "OpenWorld beenden?"},
        {"Running downloads will be paused and can be resumed next time.",
         "Laufende Downloads werden pausiert und k\xC3\xB6nnen beim n\xC3\xA4" "chsten Mal fortgesetzt werden."},
        {"Exit", "Beenden"},
        {"Language set to {1}", "Sprache: {1}"},

        // ---- about
        {"Version {1}", "Version {1}"},
        {"A web browser for jailbroken PS4 consoles that downloads .pkg files straight into your PKG folder.",
         "Ein Webbrowser f\xC3\xBCr gejailbreakte PS4-Konsolen, der .pkg-Dateien direkt in deinen PKG-Ordner l\xC3\xA4" "dt."},
        {"Includes a full file manager with access to the whole PS4 file system (requires GoldHEN).",
         "Mit vollst\xC3\xA4ndigem Dateimanager f\xC3\xBCr das gesamte PS4-Dateisystem (ben\xC3\xB6tigt GoldHEN)."},
        {"CREDITS", "CREDITS"},
        {"Created by", "Entwickelt von"},
        {"STATUS", "STATUS"},
        {"Built with the OpenOrbis PS4 toolchain.", "Erstellt mit der OpenOrbis-PS4-Toolchain."},
        {"Font: Poppins (SIL Open Font License).", "Schrift: Poppins (SIL Open Font License)."},
    };
    return table;
}

const char* T(const char* english)
{
    if (g_lang != LANG_GERMAN || !english) return english;
    const auto& t = germanTable();
    auto it = t.find(english);
    return it == t.end() ? english : it->second;
}

static void replaceAll(std::string& s, const std::string& from, const std::string& to)
{
    size_t pos = 0;
    while ((pos = s.find(from, pos)) != std::string::npos) {
        s.replace(pos, from.size(), to);
        pos += to.size();
    }
}

std::string TF(const char* english, const std::string& a, const std::string& b)
{
    std::string s = T(english);
    replaceAll(s, "{1}", a);
    replaceAll(s, "{2}", b);
    return s;
}
