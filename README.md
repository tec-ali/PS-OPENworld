# OpenWorld – PKG Browser & File Manager for jailbroken PS4

**Created by tec-ali**

OpenWorld is a homebrew app for jailbroken PlayStation 4 consoles running **GoldHEN**.
It combines three tools in one controller-friendly interface:

- **Browser**: open any web page or local HTTP server and download files. Links to `.pkg` files are saved **straight into your PKG folder** (`/data/pkg` by default).
- **Download manager**: downloads run in the background, and the **current download is always shown in the top-right corner** (progress ring, file name, speed, size and time left).
- **File manager**: **full access to the PS4 file system** (sandbox escape through the GoldHEN SDK). You can browse every folder, delete files and folders, create folders and rename items.
- **Automatic updates**: at start the app checks GitHub for a newer release. If there is one, it asks, downloads the update into the PKG folder and installs it with the console's package installer, then closes so the new version can be started. You can also check by hand in **Settings → Updates**. If the automatic installation is not possible, the update stays in the PKG folder and can be installed with GoldHEN's package installer.
- **English and German**: the app follows the console's system language automatically. You can also pick the language yourself in **Settings → Language** (Deutsch: **Einstellungen → Sprache**).

![Browser](docs/screenshots/browser.png)

> Screenshots are taken from the desktop preview build, which runs the same UI code as the PS4 app.

| Downloads | File manager |
|---|---|
| ![Downloads](docs/screenshots/downloads.png) | ![Files](docs/screenshots/files.png) |

| Start page | Settings |
|---|---|
| ![Home](docs/screenshots/home.png) | ![Settings](docs/screenshots/settings.png) |

| German UI: start page | German UI: settings |
|---|---|
| ![Start (Deutsch)](docs/screenshots/home_de.png) | ![Einstellungen](docs/screenshots/settings_de.png) |

## Features

### Browser
- Enter an address or a search term with the on-screen keyboard (search uses DuckDuckGo Lite).
- Pages are shown in a clean **reader view**: headings, text and links, made for controller navigation. The D-pad jumps from link to link.
- **Show the real website**: press the TOUCHPAD button (or OPTIONS → *Show website in the system browser*) to open the page in the console's own web browser engine, with images, layout and JavaScript.
  - The console's browser cannot save files ("Cannot use this feature"). OpenWorld therefore loads the pages for it through a small local proxy (`127.0.0.1:38080`): **clicking a .pkg or any other file in the website view starts the download in OpenWorld** and shows a confirmation page.
  - When you close the website view, the link view jumps to the last page you visited there.
  - If a site does not work through the proxy, use OPTIONS → *Show website directly (no downloads)*.
  - **Ad blocker** (Settings, on by default): removes scripts and frames from known ad and pop-up networks, hides common ad boxes, ignores clicks on ad links and drops pop-ups to other sites. Ads that a page loads later through its own scripts can still get through. Some sites only allow downloads with ads switched on; turn the ad blocker off for those (it does not get around such locks).
- `.pkg` links are highlighted in green and open a download dialog that shows where the file will be saved.
- **Download all PKG files** on a page with one action (OPTIONS menu).
- HTTP and HTTPS, redirects, file names from `Content-Disposition`.
- Bookmarks, back history and a start page with tips.
- Any link can be downloaded as a file with SQUARE. Non-PKG files go to `/data/downloads`.

### Downloads
- Queue with live progress, speed, size and time left.
- Info panel in the top-right corner on every screen.
- Pause, resume (with HTTP range requests), cancel, retry, remove, and delete finished files.
- Files are written as `name.pkg.part` and renamed when they are complete, so unfinished files never look finished.
- System notification when a download finishes or fails.

### File manager
- Browse the whole file system: `/`, `/data`, `/user`, `/system`, `/mnt/usb0` and more.
- Delete files and whole folders (with confirmation). System locations such as `/system` show an extra warning.
- Create folders, rename, go to a typed path, show/hide hidden files, quick jumps to common places.
- Details panel with type, size, date and full path.

### Settings
- PKG download folder (for example `/data/pkg` or `/mnt/usb0/pkg`).
- Folder for other downloads.
- Ask before downloading, notifications, hidden files.
- Settings are stored in `/data/OpenWorldBrowser/`.

## Controls

| Button | Browser | Downloads | Files |
|---|---|---|---|
| L1 / R1 | Switch tab | Switch tab | Switch tab |
| D-pad / left stick | Move between links | Select download | Select item |
| L2 / R2 | Scroll a page | Scroll a page | Scroll a page |
| ✕ Cross | Open link / download PKG | Pause / resume / retry | Open folder |
| ○ Circle | Back / stop loading | – | Up one level |
| □ Square | Download link as file | Cancel / delete file | Delete |
| △ Triangle | Enter address or search | Remove from list | Actions menu |
| TOUCHPAD | Show the real website (system browser view) | – | – |
| OPTIONS | Page menu (bookmark, download all PKGs …) | Clear finished | Refresh |

The table shows the default layout (Cross confirms). On consoles set to **Circle as the confirm button**, OpenWorld swaps Cross and Circle automatically, and the on-screen hints follow. You can also choose the button yourself in **Settings → Confirm button**.

## Installation

1. Your PS4 must be jailbroken with **GoldHEN** (2.3 or newer recommended).
2. Copy `release/OpenWorld-Browser-v1.6.1.pkg` to a USB drive (or send it with a remote package installer).
3. Install it with GoldHEN's **Debug Settings → Game → Package Installer**.
4. Start **OpenWorld Browser** from the home screen.

When the app starts, it asks GoldHEN for full file system access. The status is shown in the bottom-right corner ("Full file system access" or "Sandboxed").

### Where do downloaded PKGs go?
By default to `/data/pkg`. GoldHEN's Package Installer lists that folder, so you can install the downloaded packages right away. You can change the folder in **Settings** (for example to a USB drive).

### Tip: download from your PC
Put your files in a folder on your PC and run:

```bash
python3 -m http.server 8000
```

Then open `http://<your-PC-IP>:8000` in OpenWorld. The folder listing appears as a page, and every `.pkg` link can be downloaded with one press.

## Limitations

- The link view shows pages as a **reader view** (text and links) and does not run JavaScript. To see a page as it really looks, use the website view (TOUCHPAD). In the website view, link clicks and GET forms go through the app; downloads started by a page's own scripts (redirects, countdown buttons) or POST forms can leave the proxy and then cannot be saved. Logins and cookies on the real site are not supported in the website view. Directory listings, file mirrors and normal HTML pages work well.
- Keep the app open while downloads are running. If the console goes into rest mode or the app is closed, paused downloads can be resumed the next time (if the server supports range requests).
- Deleting files in system folders can break your console. The app warns you, but it does not stop you.

## Building

### PS4 package
Requires the [OpenOrbis PS4 Toolchain](https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain) **v0.5.2** (the release archive, not the old Docker image), `clang`, `lld` and Python 3.

```bash
export OO_PS4_TOOLCHAIN=/path/to/OpenOrbisSDK
make
```

This creates `IV0000-OPWB00001_00-OPENWORLDBROWSER.pkg`.
`PkgTool.Core` from the toolchain needs `libssl1.1`. On newer Linux systems, point `LD_LIBRARY_PATH` to a copy of it. The GitHub Actions workflow in `.github/workflows/build.yml` shows the complete setup and builds the PKG on every push.

To regenerate the icon and background images, run `python3 tools/make_artwork.py` (needs Pillow).

### Desktop preview
The UI can be developed on Linux without a PS4 (needs SDL2 and libcurl):

```bash
make -f Makefile.pc
./openworld-preview
```

Keyboard: arrows = D-pad, Enter = ✕, Esc/Backspace = ○, S = □, T = △, Q/E = L1/R1, PgUp/PgDn = L2/R2, Tab = OPTIONS.

## Project layout

```
src/
  app.cpp / app.h        UI, tabs, dialogs, input handling
  gfx.cpp / gfx.h        own 2D drawing into the SDL window surface, text (stb_truetype), icons
  html.cpp / html.h      HTML to reader-view conversion
  downloads.cpp / .h     background download manager (queue, pause/resume)
  fs.cpp / fs.h          file manager helpers (list, delete, rename)
  platform_ps4.cpp       PS4 code: controller, keyboard, HTTP(S), notifications, GoldHEN jailbreak
  platform_pc.cpp        desktop preview code (SDL2 + libcurl)
  i18n.cpp / i18n.h      English and German texts
assets/fonts/            Poppins font (SIL Open Font License)
sce_sys/                 icon0.png, pic0.png, pic1.png
tools/                   gp4 and artwork generators
release/                 prebuilt PKG
```

## Credits and license notes

- App created by **tec-ali**.

- Built with the [OpenOrbis PS4 Toolchain](https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain).
- Sandbox escape through the [GoldHEN SDK](https://github.com/GoldHEN/GoldHEN_Plugins_SDK) syscall interface (MIT).
- Text rendering: [stb_truetype](https://github.com/nothings/stb) by Sean Barrett (public domain / MIT).
- Font: [Poppins](https://fonts.google.com/specimen/Poppins), SIL Open Font License (see `assets/fonts/OFL.txt`).

Only download software you have the right to use. This project does not host or link to any copyrighted content.
