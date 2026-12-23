<div align="center">

# AnkhCore Control Center

**One Windows app for monitoring, maintenance, customization, application management and recovery.**

Native C++ (Win32) · 64-bit Windows 10 and Windows 11 · version **4.8.0.0**

![AnkhCore Dashboard](docs/images/dashboard.jpg)

</div>

> ### Project status
> **AnkhCore is feature-complete.** Everything described on this page is built, wired into the interface and
> shipped in the installer.
>
> 4.6.7.7 is the **first full release** (no longer Beta), with an optional free account at
> [ankhcore.app](https://ankhcore.app) for linking PCs and paid plans; everything else on this page works
> with no account at all. Turn on Beta updates in Settings, Updates, to try changes early.
>
> The **Anubis-ai assistant is still under development.** It works, it is useful today, and it is safe
> (see below), but its understanding, its voice and its microphone input are the part we are still growing.
> Treat it as a preview of where the program is going.
>
> Some features also depend on your Windows version, hardware and third-party components; those
> dependencies are stated next to each feature.

## Contents

1. [What AnkhCore is](#what-ankhcore-is)
2. [Install](#install)
3. [Tour of the application](#tour-of-the-application)
   - [Navigation and Dashboard](#navigation-and-dashboard)
   - [Anubis-ai, the built-in assistant](#anubis-ai---the-built-in-assistant)
   - [Monitor](#monitor)
   - [Sidebar and Mini-Monitor](#sidebar-and-mini-monitor)
   - [Windows Studio](#windows-studio): [Appearance and themes](#appearance--themes) ·
     [Instant icon themes](#change-your-whole-icon-set-in-seconds---no-restart-no-system-files-touched) ·
     [Windhawk and Magic Mods](#windhawk-and-magic-mods) ·
     [Anubis window animations](#anubis---the-window-animation-engine) ·
     [Quick Orbit](#quick-orbit) · [Context Profiles](#context-profiles)
   - [Tweaks](#tweaks)
   - [Optimize & Repair](#optimize--repair)
   - [Mobile Tools](#mobile-tools)
   - [Apps Manager](#apps-manager)
   - [Recovery](#recovery)
   - [Activity](#activity)
   - [Settings and About](#settings)
4. [Installer and updates](#installer-and-updates)
5. [Safety, privacy and reversibility](#safety-privacy-and-reversibility)
6. [Requirements](#requirements)
7. [What is new in 4.8.0.0](#what-is-new-in-4800)
8. [About this repository](#about-this-repository) · [Support](#support-the-project) · [Special thanks](#special-thanks)

## What AnkhCore is

AnkhCore replaces a pile of separate tools with one application that looks after the whole PC:

| You want to... | AnkhCore gives you |
|---|---|
| **See** what the PC is doing | Live dashboard, system / hardware / network monitors, a desktop Sidebar and a floating Mini-Monitor |
| **Keep it cool and quiet** | Its own notebook fan-control engine with 243 built-in configurations and automatic hand-back to the BIOS |
| **Make it yours** | Themes, wallpapers, cursors, an 18-theme icon manager that switches without a restart, 30+ Windhawk mods |
| **Animate Windows** | *Anubis*: 20 effects, 56 Reality Effects and a signature library for open, close, minimize and restore |
| **Clean and repair it** | Read-only smart scan, Windows Update detection, process manager, SFC / DISM, SMART disk health |
| **Manage programs** | Batch uninstall with leftover cleanup, application updates with a recovery point first |
| **Undo anything** | Recovery points, a journal of every change, portable `.acbackup` archives |
| **Just ask** | Anubis-ai, a chat and voice assistant in Egyptian Arabic, Arabic and English |

Everything follows one rule: **read first, change only after you choose, and keep a way back.**

## Install

1. Download `AnkhCore_Installer.zip` from the
   [Releases page](https://github.com/ankhcore/AnkhCore/releases) and extract it.
2. Run `AnkhCore_Installer.exe` (administrator rights are requested).
3. Pick the options you want and press Install. Windows is never restarted automatically.

Later versions are installed from inside AnkhCore in one press (see [Installer and updates](#installer-and-updates)).

## Tour of the application

### Navigation and Dashboard

Dashboard · Monitor · Sidebar · Windows Studio · Tweaks · Optimize & Repair · Apps Manager ·
Mobile Tools · Recovery · Activity · About. The Settings button opens the configuration categories.

Every page carries its own radial shortcut wheel around the live CPU/GPU dial. Hover it to jump straight to
another page (it can be moved, resized and configured; the Classic theme keeps a left menu instead):

![The in-app radial navigation wheel](docs/images/quick-orbit-nav.jpg)

The **Dashboard** is a free widget board: drag, resize, add and remove cards.

- **Anubis System Health** gauge: reflects the last scan result, a cleanup preview and the first problem found.
- Live tiles for CPU, graphics, memory, storage, network and fans, with a 60-second system pulse graph.
- Security and disk summary (antivirus, firewall, UAC, Secure Boot, system disk, disk health / restore points).
- System summary (Windows version, uptime, theme, theme patch, Windhawk state, icons / cursors).
- Quick actions: Scan & clean, Repair, Apply theme, Open Windhawk. Scan actions route to System Care.
- Anubis-ai chat, Anubis watch status, live telemetry, work profiles and the system scan gauge on one page.
- Full page search in Arabic and English from `Ctrl+K`.
- A map of the whole program from the **Tree** button in the header: every page in one picture, one press away.
- Snow and frost on the cards in winter; press the centre circle and its light blows the snow away.

### Anubis-ai - the built-in assistant

**Anubis 2 is a team, not a single assistant.** You talk to Anubis; he hands the job to the colleague who owns it
and tells you the name.

| Colleague | What they do |
|---|---|
| **Amon** (آمون) | Checks and diagnosis of the PC |
| **Ptah** (بتاح) | Mods and looks |
| **Thoth** (تحوت) | The browser extension |
| **Bastet** (باستت) | The AI built into **Chrome** |
| **Seshat** (سشات) | The AI built into **Edge** |
| **Osiris** (أوزوريس) | Temperatures |
| **Hapi** (حابي) | Fans |

**See how he is connected.** The Anubis button at the top carries three small marks: the screen (your API key and
the online roads), the cat (**Bastet**, lit when Chrome is connected) and the scroll (**Seshat**, lit when Edge is
connected). The **Connections** button draws the whole picture: Anubis in the middle, **Chrome → Bastet** and
**Edge → Seshat** on one side, your keys and the AnkhCore proxy on the other. A lit line works now; a dashed one
does not.

**To connect them**, open AnkhCore's Browsers page. For Bastet, install AnkhCore Thoth in Chrome. For Seshat,
press **Set up AI in Edge**: it asks first, closes Edge, switches the feature on (with administrator permission only
if this PC blocks it) and Edge downloads its model, a few gigabytes, once. What a browser's model can do depends on
the browser and your hardware, and its Arabic is much weaker than an online key.

**Anubis-ai** is a chat and voice assistant built into the Dashboard, its own Anubis page and a small card you
can summon from anywhere. It is a separate system from the Anubis window-animation mod further down; they
share a name and a mascot, not code. *(Still under development.)*

- **Talk or type**, in natural Egyptian Arabic, Arabic or English. Typos and slang are understood. You do
  not need to know a feature's technical name ("the thing that follows the mouse" finds the mouse-trail mod
  on its own). He knows every AnkhCore page and every bundled mod.
- **Summon him from anywhere with `Ctrl+Alt+A`.** A small card opens without opening AnkhCore: a reply box,
  command history, mute, copy and "open in AnkhCore".
- **Speak to him.** Hold `Ctrl+Alt+A` (or press the microphone button), speak, and let go. AnkhCore records the
  microphone itself, keeps the recording in memory only, sends it once to be turned into text, and never saves it.
  A command that would change something is placed in the reply box so you read it first.
- **Hear him.** With your own Gemini key, replies are spoken in an Egyptian Arabic voice, in three modes: Off,
  Quick-Summon only, or Always. In Always mode he also speaks up for things worth telling you (a finished
  scan, a temperature back to normal, a cleanup done). Lists, paths and links are shown, not read aloud;
  `Esc` or mute stops the voice at once.
- **All roads at once, first answer wins:** your own free keys (Google Gemini at `aistudio.google.com/apikey`,
  Groq, OpenRouter), the AnkhCore proxy and the browser's own model are asked together; a free keyless service is
  the last resort, and with no internet at all a local parser still understands many direct commands.
- **Things you can say:** close / minimize / maximize / restore a window or a named program (closing is asked
  first and only *asks* the window to close; nothing is force-terminated), "why is the PC slow?", "what is
  eating the RAM?", "undo that", "again", clean the RAM, run a scan, open a page, turn a mod on or off or change
  its settings, change app settings (24-hour clock, quiet hours, tone, theme).
- **He watches, you decide.** Memory, system drive, CPU temperature, hung programs and critical services are
  watched; Process Hunter and System Detective explain what is wrong; Screen Intelligence uses UI Automation
  only (no screenshots, field text never read); one notification queue with priorities and quiet hours.
- **A rotating Egyptian voice, not a recording.** Terms of address (يا ريس / كبير / أسطى / باشا / برنس /
  هندسة...) come and go naturally, never repeat from one reply to the next, and never appear during a real
  error or a distressed moment. No jokes on serious subjects.
- **Acts only through the application.** Every action Anubis performs is the same action a click in the UI
  would trigger; he never claims something happened unless the application itself reports it, and he never
  asks for a password, a token or a recovery code. Settings changes are read back and rolled back on failure,
  and "undo" is always available.
- **Nothing is sent anywhere until you say yes.** Online use is an explicit opt-in; your own key is stored
  encrypted for your Windows account. Without opt-in, Anubis only understands the offline command set on
  this PC.
- **Shared keys is the one exception, and only if you switch it on:** your Gemini key is then kept encrypted on the
  Anubis server and used for other members' spoken replies; nobody is shown it. Sharing a key is not something Google's terms provide for, and Google may limit or close the account it belongs to: use a free key on an account without billing.

### Monitor

File Explorer themed by Windhawk, with the AnkhCore Sidebar always live on the right:

![File Explorer and drives, with the live Sidebar](docs/images/explorer-this-pc-drives.jpg)

#### System Monitor
Live system readings, graphs and historical monitoring data.

#### Hardware Information
Hardware inventory (system, processor, graphics, memory, drives, network adapters, fans), which
sensors AnkhCore can read, a copyable hardware summary, a hardware report and a device profile.
Read-only: nothing on this page changes the hardware.

#### Network Monitor
Adapters, live speed, download / upload history graphs, transfer totals (session, today, since
boot, lifetime), Wi-Fi signal information, and automatic / all / manual adapter selection.

#### Fan Control
AnkhCore includes its own fan-control engine.

- Shows which fans are present and distinguishes values that can be **read** from fans that can be **controlled** on the current PC.
- **243 built-in notebook configurations**; the best match is suggested and you confirm the configuration for your computer model. Nothing is applied until you press Apply.
- **Minimum fan-speed control** that increases with temperature, with smooth changes.
- Optional read-only **HWiNFO** source and a "Watch only" mode.
- **Thermal override** at 92 °C for 8 seconds; a maximum you set is lifted only after 97 °C or more held for 20 seconds.
- **Return to automatic** hands control back to the BIOS, also at critical heat or with no reading.
- Never lowers fans below the hardware's own behavior.
- Limits: actual fan writes depend on the notebook's embedded controller. Some Lenovo Legion, ASUS, MSI and Acer models may not expose a supported driverless reader; unsupported hardware is reported as "not exposed" with the reason.

![Fan Control](docs/images/fan-control.jpg)

#### Startup & Background
Start with Windows (scheduled task, no service), start minimized to the system tray, and a
background monitoring engine that keeps the Sidebar and Mini-Monitor running while the window is closed.

#### Monitoring Preferences
Sampling frequency, history length, alerts and thresholds, toast and tray notifications, network adapter selection.

### Sidebar and Mini-Monitor

The Sidebar is a desktop widget docked to a screen edge, with a Start-menu-style glass look. It stays part of
the desktop without reserving screen space or taking mouse input. It is visible on the right of every
desktop screenshot on this page.

- **Sections:** CPU, Graphics, Memory, Storage, Network, Fans.
- **Detail levels:** Minimal, Standard, Detailed.
- **Visual styles:** Indicators, Gauges, Numeric values, Graphs. The Network section presents download and upload separately.
- **Layout:** choose visible sections, change their order, width, height, screen edge and target display.
- **Appearance:** opacity, material (Solid, Frosted, Acrylic), tint, accent colors, text size, spacing, glow that follows the mouse, animation; each card has its own opacity, tint and colour.
- **Display layer:** Desktop (default), Below windows, Normal, Always on top.
- **Saved appearance profiles**, including the presets "Glass sidebar" and "Solid cards".
- **Mini-Monitor:** a small floating system readout with its own appearance configuration.

### Windows Studio

![Windows Studio](docs/images/windows-studio-hub.jpg)

#### Appearance & Themes
- **Theme Manager:** the BIB and BIB3 theme families (theme application is Windows 11 only), theme patch check and repair.
- **Wallpaper Manager:** Anubis / AnkhCore wallpapers, shuffle and interval setting.
- **Cursor Manager:** AnkhCore cursor schemes, preview, apply, and restore the previous scheme or the Windows default.
- **Icon Manager:** icon themes applied through Windhawk Resource Redirect, with icon recovery (next section).
- **Window material:** the same acrylic carries over to system dialogs, such as a file-copy progress window.

![Acrylic blur on a file-copy dialog](docs/images/file-copy-acrylic.jpg)

The theme applied to the Start menu, File Explorer and the quick settings flyout:

![Start menu](docs/images/start-menu.jpg)

![File Explorer](docs/images/explorer-open.jpg)

![Quick settings](docs/images/quick-settings.jpg)

#### Change your whole icon set in seconds - no restart, no system files touched

The **Icon Manager** (Windows Studio > Appearance & Themes) switches the icons of the entire system - File
Explorer, the Start menu, This PC, drives, folders, system dialogs - from one click:

- **In about three seconds** on the author's PC, from one icon theme to another.
- **No restart** and no sign-out. Windows is told the icons changed and repaints them; the page says plainly
  what was verified and offers *Restart Explorer* if a window still shows the old icons.
- **No system files are modified.** Windows' own `imageres.dll`, `shell32.dll` and the other icon
  libraries stay exactly as Microsoft shipped them. A mod redirects the *loading* of those resources in
  memory to the theme you chose, so **Restore default icons** is instant and nothing can be left broken
  on disk.
- **18 icon themes**, each converted by AnkhCore into the form the redirect needs, validated before it is
  applied, with a recovery point first.
- The older method of swapping the icon files (which needs a restart) is still there as a secondary
  recovery option.

Under the hood this is done by the **Icon Resource Redirect** Windhawk mod, which is third-party work by
m417z (GPL v3) and ships with AnkhCore. What AnkhCore adds is everything around it: the theme catalogue,
the conversion of 7TSP-style packs, validation, one-click apply and switch, restore, recovery points and the
honest status messages.

#### Windhawk and Magic Mods

[Windhawk](https://windhawk.net) is integrated as a tool managed through AnkhCore: mods are listed in
collapsible categories, with per-mod settings and staged application. No automatic Windhawk update and
no extra Windhawk shortcuts. The page is called **Magic Mods** - every mod, grouped by category, toggled on
or off from one page:

![Magic Mods](docs/images/magic-mods.jpg)

**Documented mod catalog:**
Anubis - Windows Animations · Icon Resource Redirect · Explorer Reveal Glow · Translucent Windows ·
Wobbly Windows · AnkhCore Acrylic Tuner · Dynamic Island for Windows · Taskbar Dock Animation ·
Windows 11 Start Menu Styler · **Explorer Context Menu Classic** (always shows the classic right-click menu,
no more holding Shift or picking "Show more options") · Notification Center Styler ·
File Explorer Styler · File Explorer Content Animation · Custom Corner Radius · Win11 Accent Border ·
Taskbar Clock Customization · Taskbar Notification Icon Spacing · Taskbar Start Button Colorizer ·
Taskbar Button Click · WinTips OSD · Overhauled Alt-Tab · Slick Window Arrangement · Mouse Trail ·
UxTheme Hook · File Operation Styler · Explorer Tree Item Tweaker · Win11 Power Buttons ·
WinUI Context Menu Animation · Lock Screen Clock Styler · Modernize Folder Picker Dialog ·
Remove Microsoft Store "Open With".

The classic right-click menu in action:

![Classic right-click context menu](docs/images/context-menu-classic.png)

#### Anubis - the window-animation engine

**Anubis - Windows Animations** (version 6.0) is AnkhCore's own Windhawk mod. It animates the four things
a window does - **minimize, restore, open and close** - and the Alt+Tab switch, and it goes far beyond a
fade or a slide:

- **20 numbered effects**, written for Anubis: Thanos Snap, Shatter, Pixel Collapse and Rebuild, Vortex
  (a window that twists into a spiral galaxy), Singularity, Pixel Implosion, Side Collapse, Digital Glitch
  in three flavours (RGB Split, Spectrum, Signal Corruption), Horizontal and Vertical Disintegration,
  Pixel Wave, Radial Burst, Digital Evaporation and more.
- **56 Reality Effects in five families** - the family is part of the name:
  - **(ANKH)** - the signature family, 20 effects.
  - **(LIGHT)** - Prism Burst, Rainbow Dispersion, Hologram, VHS Tracking, Glitch Burst and others.
  - **(3D)** - genuine 3D facet rendering: Tile Flip (the window splits into cards that flip one after
    another) and Split Spin (strips spinning about their own axes while flying apart into depth).
  - **(MATERIAL)** - Spectral Ripple, Color Bleed, Datamosh, Pixel Sort, Chromatic Wave, Spectrum Slice,
    Liquid Glass, Glass Morph.
  - **(SPACE)** - Prism Vortex, Portal Transition, Plasma Transition and more.
- **The AnkhCore Signature Library** - eight embedded Egyptian and cyber symbols (Cyber Anubis, Royal Winged
  Anubis, Anubis Ring Guardian, Horus Emblem, Cyber Ankh, Solar Winged Scarab, Eye Pyramid and Pharaoh
  Mask) that appear *inside* the window's own animation, each with its own 3D Shatter, Glitch, RGB,
  Hologram, Portal or Prism effect. Open a window and an Anubis seal forms; minimize it and a glowing ankh
  shatters it.
- **Every effect works for every event.** Any effect can be the fixed style, can be ticked into a random
  pool, and can be chosen per program.
- **Smart randomness.** Four independent random engines (one per event), *Shuffle* (every effect plays once
  before any repeats) or *Pure random* (never the same effect twice in a row), "vary each time" (a new
  direction, focus point and noise pattern for every animation), and **paired restore** - a window comes
  back with the mirror of the effect it left with.
- **Per-program identity.** Add `explorer.exe`, Notepad or any program and give it its own animation, or
  none at all.
- **Safe and smooth.** The effect is drawn on a ghost window while the real window is never touched, and
  Reality frames are rendered on all your CPU cores.

> **Credit.** Anubis is an independently maintained derivative of *Windows Animations* by ReDrag (MIT
> licence). The original licence and attribution are preserved; the effects, the Reality and Signature
> families and the engine above were added by As3aD Elbahary.

Real recordings of the full desktop (Sidebar on the right, taskbar at the bottom):

**Window effects in motion** - the same windows, a different animation each time

![File Explorer effects](docs/images/effects-this-pc.gif)

![Dissolve, 3D flip and ink swirl](docs/images/effects-dissolve-flip-swirl.gif)

![Portal ring, glowing ankh and rainbow border](docs/images/effects-portal-ankh-border.gif)

**Opening and closing windows** - File Explorer ("This PC") and Notepad

![Opening and closing windows](docs/images/window-open-close.gif)

**Minimizing and restoring AnkhCore** - four rounds, each with a different effect

![Minimizing and restoring AnkhCore](docs/images/app-minimize-restore.gif)

#### Quick Orbit

A customizable radial command center that opens around the cursor on the desktop, with quick actions
(Snip to Clipboard, Copy, Paste, Calculator, Process Hunter, Active Window, Show Desktop, File Explorer and
more), smarter paste and copy, and theme colours:

![Quick Orbit opening on the desktop](docs/images/quick-orbit.gif)

Its own settings page controls the wheel's geometry, colors, actions and triggers:

![Quick Orbit settings](docs/images/quick-orbit-settings.jpg)

#### Context Profiles

Gaming, development, content creation, maintenance and silent work profiles, switched by hand or automatically:

![Context Profiles](docs/images/context-profiles.jpg)

#### PowerToys and After Dark
- **PowerToys:** Setup can install Microsoft PowerToys (skipped when already installed). AnkhCore provides controls for
  **16 PowerToys utilities** by changing each utility's `enabled` flag, and keeps a backup.
- **After Dark for Windows 10:** Setup detects the Windows 10 release (1607 through 22H2) and installs a matching After Dark pack where one exists.

### Tweaks

29 reversible Windows behavior tweaks (for example telemetry, Device Management WAP Push, retail demo,
remote registry, Media Player network sharing). Each tweak describes what it changes, and every change can be undone.

### Optimize & Repair

![Optimize & Repair](docs/images/optimize-repair-hub.jpg)

![System tools and Health and care](docs/images/optimize-repair-tools.jpg)

#### System Care (Smart scan)
One **read-only** scan for:
- Cleaner items (caches, temporary files) and eight application caches.
- Broken shortcuts.
- Application updates and Windows updates.

Each finding carries a classification (**Cleanable**, **Review required**, **In use**, **Protected**), evidence, size and an Ignore action.

- Scanning never deletes files. Cleanable items start selected; Review-required items do not.
- Space is counted only after a second measurement.
- **Clean Selected** cleans only what you selected. **Update All / Fix All** performs only supported safe actions.
- Broken shortcuts are moved to a recovery folder and can be undone.

#### Windows Updates
Detect updates offered by Windows Update, select individual updates, download only the ones you chose, with
progress, cancel and background download. AnkhCore does **not** install Windows updates, restart Windows,
or change Windows Update settings, policies or services.

#### Process Manager
List processes, change priority, select CPU cores, efficiency mode, end an ordinary application, automatic
rules and Restore. Critical and security processes are protected.

#### Drivers · Storage · Windows Tools · Repair
- **Drivers:** driver area under Optimize & Repair.
- **Storage:** disk health and SMART information through the bundled smartctl 7.5.
- **Windows Tools:** DISM, SFC and other Windows utilities, plus quick tools such as free up RAM, flush DNS, network tuning, close background apps, disk cleanup and check disk.
- **Repair:** repair actions, including a scheduled repair after restart.

#### Utilities
Ten file and system tools: organize, rename, find duplicates, compare, analyze space, unlock, permissions,
pictures, file details and archives.

![Utilities](docs/images/utilities.jpg)

### Mobile Tools

Tools for phones, working on your own PC.

- **Firmware reader:** opens Samsung, PAC, KDZ, MTK, payload and GPT files and shows what is inside; the original file is never changed.
- **Backup and restore:** media and apps with SHA-256 checks; nothing is erased from the phone.
- **WhatsApp folders and contacts:** copy the folders, export contacts to the PC.
- **Android over USB:** device information, file transfer, language tools and restart options. It needs USB debugging, and what works depends on the phone and its Android version.

### Apps Manager

![Apps Manager](docs/images/apps-manager.jpg)

![Apps Manager, live stats](docs/images/apps-manager-updates.jpg)

- **Installed Apps** and **Built-in / Store Apps** inventories.
- **Uninstall Manager:** select several programs and run each program's own uninstaller one after another, clean supported leftovers, use a recovery folder, and Undo recoverable cleanup.
- **App Updates** (a private UniGetUI session, separate from Windows Update): Update All or one by one, create a recovery point first, verify afterwards, cancel between programs, Skip this version, Always skip, Restore skip settings.

### Recovery

- **Backup & Migration:** portable `.acbackup` archives with selective restore, settings merge, and automatic pre-change backups.
- **Recovery Points:** create and manage restore points for supported reversible changes.
- **Recovery History:** a journal of every change AnkhCore made, with Undo for supported operations (individually or all).

### Activity

Operation history and error log, with Export log, Export support bundle (.zip) and Open log folder.

### Settings

Seven categories: **General · Appearance · Performance · Notifications · Updates · Privacy · Advanced**, plus
the Anubis AI settings (voice mode, key, shortcut).

Appearance controls: window material (**Acrylic, Frosted, Wallpaper Glass, Solid, Clear Glass**), tint, blur,
glow, motion, card tint and colour, 12/24-hour clock, and battery behavior.
- Acrylic / frosted use Windows 11 22H2 or later; older Windows versions get a simulated wallpaper glass.
- Solid is used when transparency is disabled, high contrast is on, or Battery Saver requires it.
- Clear Glass makes the window itself see-through and applies a light wallpaper blur inside cards.

#### About
Version, update check, and links to the developer, support and GitHub - reachable from Quick Orbit too:

![About page](docs/images/about.jpg)

## Installer and updates

Supports fresh install, update, repair, clean install and rollback (`--rollback`).

- Pages: Welcome → Options → Install → Completion (Restart Later is the default, Restart Now, Finish). The installer never restarts Windows automatically.
- Package components (Windhawk, IconThemes, Mods, WindowsAssets, AfterDark, PowerToys, Tools) are verified against a `COMPONENTS.sha256` manifest before installation.
- New installs use the developer-selected default appearance profile; updates keep your own settings.
- Backups and personal files are not deleted by any setup mode.
- **One-press updates from inside AnkhCore:** the update downloads (with size, speed and resume), installs, closes
  AnkhCore and opens it again. Every update must be signed with the developer's key and match GitHub's SHA-256;
  an unsigned or altered release is ignored. If the new version crashes while starting, the previous one is put
  back. Installing waits while a full-screen game or presentation is in front.

## Safety, privacy and reversibility

- Read first; change only after you choose. Reversible changes have an undo path or a recovery point.
- No registry cleaning. Documents, Downloads, photos, passwords and browser sessions are never touched.
- No automatic Windows Update installation or restart, and no change to Windows Update policies.
- **No telemetry and no location access.** Logs and support bundles stay on your PC (they may contain folder paths).
- The sensor helper reads hardware information; fan writes happen only after you confirm a configuration.
- The assistant sends nothing online until you opt in, and acts only through the same actions the interface offers.
- Your API keys stay on your PC, unless you switch **Shared keys** on (see above).

## Requirements

- 64-bit Windows 10 (1607 or later) or Windows 11. Theme application is Windows 11 only.
- Administrator rights for Setup; about 1.1 GB of disk space for the full package.
- Internet access for application updates, Windows Update detection and downloads, the optional Windhawk compiler, and the optional online assistant.
- Fan control, After Dark, acrylic materials and some Windhawk operations depend on hardware, Windows version or components.

The full reference is in [docs/FEATURES.md](docs/FEATURES.md); the version history is in [CHANGELOG.md](CHANGELOG.md).

## What is new in 4.8.0.0

### New
- Mobile Tools: a new section for phones on your own PC. It reads firmware files (Samsung, PAC, KDZ, MTK, payload and GPT) and shows what is inside, backs up and restores media and apps with SHA-256 checks, copies WhatsApp folders, exports contacts, and works with Android phones over USB (USB debugging is needed, and what works depends on the phone). The original firmware file is never changed.
- A map of the whole program: open it from the Tree button in the header and jump to any page from one picture.
- Connect Anubis: a short guided ring, spoken and written in Egyptian Arabic or English, that helps you choose how Anubis thinks: on your PC, with your own free Gemini key, or with a second key as a backup. Every step can be skipped.
- Anubis: seven Egyptian dictionaries, live readings for more ways of asking about heat and processor load, and one new attempt when an online answer repeats an earlier one.
- Anubis: a button beside Settings turns his spoken replies on or off, and the choice is kept after a restart.
- Winter on the Dashboard: snow and frost on the cards in December, January and February. Press the centre circle and its light blows the snow away. It can be turned off.
- Activity has a Platform page: restore history and AnkhCore's current rights, read live. Sections with nothing to show say so instead of inventing a number.
- The setup tour has new Egyptian-Arabic voice takes.
- 40 Anubis wallpapers for Windows, and new backgrounds inside the Thoth browser extension.

### Improved
- The Dashboard is smoother while snow is moving: each redraw during the circle's light takes about 5-6 ms of processor time instead of 18-28 ms, measured on the developer's PC.
- Thoth 0.9.1: the glow stays under WhatsApp's panels and dialogs and hides while a picture is open, and the WhatsApp theme does less work in the background.
- Apps Manager, Optimize & Repair and Ptah Mods use one style of cards, lit by your theme under the mouse.

### Changed
- Without the internet, a paid plan now works for up to 7 days and the free trial for 24 hours; connecting once renews it.

### Fixed
- A long spoken reply was cut into pieces at full stops, and the voice could change in the middle. It is now read in one go.
- The memory figure after a cleanup is now the real difference between before and after.
- "CPU usage" sometimes answered 0%.
- Icons on the program map moved away from the mouse or flickered in two places.
- The program's animation dropped to about 10 frames a second when its window lost focus.
- A description bubble covered the card beside it in Mobile Tools and other card pages.
- Frost was drawn as square corners on Anubis's chat bubbles.
- Setup starts the mod engine again when it could not be replaced.

### Coming in AnkhCore 5.0.0.0
- The AnkhCore mobile app, AnkhCore Guardian and ANUBIS Omega. قريباً في AnkhCore 5.0.0.0 — الموبايل وAnkhCore Guardian وANUBIS Ω.

*Built and sandbox-tested (isolated test build and test installer) before release.*

## What is new in 4.7.2.4

### New
- Anubis: remote replies and a remote screenshot action, understanding of spoken folder/place names and file paths, and a rewritten chat text box with a real caret, text selection, mouse drag-select and keyboard shortcuts.
- Anubis: a pooled free-provider cloud router (no key needed, daily quota), a learning library that is now read back into live chat for style, better-formatted replies, a non-repeating identity engine, and smoother voice pacing.
- A first-run Setup Wizard with a pre-recorded Egyptian-Arabic Anubis narration.
- Process Manager, Recovery History and Software Restore redesigned as full-width cards with glass popups.
- The remaining Utilities pages are now fully in Arabic or English. Full list in [CHANGELOG.md](CHANGELOG.md).

*Built and sandbox-tested (isolated test build and test installer) before release.*

## What is new in 4.7.0.0

### New
- 100 new engines added under the hood: visuals and quality-of-life, Anubis power tools (including an Archive Password Recovery page), security and system-repair tools, and hardware tuning. Full list in [CHANGELOG.md](CHANGELOG.md).
- Anubis: 25 further engines for multi-step commands, follow-up suggestion chips, an Undo for its last action, and finding a spoken folder chain by name even when it does not match exactly.
- Anubis: a User Gender setting, and a continuous hands-free mic.
- A fresh install now applies the agreed default theme (Neutral Windows Glass).
- A compatibility guard keeps the Start Menu styler mod off on Windows 11 23H2/24H2 and on Windows 10 (it only works on 25H2/26H2), and keeps Windows-11-only mods off on Windows 10.

### Fixed
- Ptah mods could fail to inject ("windhawk-mod.exe is not excluded") on a PC that never ran the real Windhawk before; AnkhCore now seeds the missing mod-runtime files itself.
- The website's Quick Install "Copy" button now works.

*Built and sandbox-tested (isolated test build and test installer, 122+ checks) before release.*

## What is new in 4.6.7.7

### New
- Accounts: sign in at [ankhcore.app](https://ankhcore.app), press "Generate Link Code", and paste the code in the "Log in" button at the top of AnkhCore. The button then shows your name and plan.
- Every new PC gets all the paid features free for 30 days (Anubis Cloud is not part of the trial). It counts once per PC, not per Windows install or per account.
- Paid features: App backup, Auto Installer, CPU heat guard, the browser extension features (Facebook theme, hiding, WhatsApp privacy; linking Anubis stays free), and your own name and picture for Anubis.
- Winter frost now sits on the cards of every page, not only the Dashboard.
- The browser extension guide shows the steps in Arabic or English and checks that the link worked.
- The "Last update / Live" sensor mark moved to the bottom-left of the Dashboard, which leaves room for the account button.

*Built and checked by code and on pictures of the test build. The 30-day trial and the plan button were not yet seen on a PC that installed this version.*

## What is new in 4.6.1.5

### New
- Window darkness: a slider in Settings, Appearance (also in the lamp's right-click menu) darkens the window. It is separate from the blur, the tint and the background picture, and is off by default.
- Reveal glow mod: the "AnkhCore only" button on its row in Ptah Mods keeps the light on AnkhCore and removes it from Windows. "Windows too" brings it back.

*Built and tested by code, and the slider and the button were checked on pictures of the test build. The new version of the glow mod has not yet been tried on a running system.*

## What is new in 4.6.1.3

### Fixed
- The Thoth browser extension installs again. Its files could not be written because of the new icons, so Install did nothing and Load unpacked reported an error.
- After adding an API key, Anubis asks to allow online answers if they are not on yet. Without that the key was saved but the voice kept asking for one.

### Anubis
- Settings is also beside the chat buttons.
- The key rows follow your choice: Gemini, Groq, or both on Automatic.
- With the program in English, these settings show English text.

*Built and tested by code, and the extension files were written into an empty folder. Not yet tried on a second PC.*

## What is new in 4.6.0.8

### Anubis settings
- The Voice tab shows the Google Gemini keys row again beside the voice choice, so keys for Shared keys can be added there.

*Built and tested by code; replies were spoken through the shared server from one PC. Not yet tried: sharing between two devices.*

## What is new in 4.6.0.7

### Shared keys (opt-in)
- A **Shared keys** switch in Anubis settings: people who switch it on use each other's Gemini voice allowance through the Anubis server. It is off until you switch it on and accept what it does.
- A shared key is checked with Google first, works from one device only, and is removed when you switch off.
- The settings row counts the keys connected, and the connections drawing has a road for them.

### Anubis
- The connections drawing is in English.
- An apology is read by meaning: a refusal, a question or a quoted apology no longer counts.
- After an insult he offers apology buttons, and you can always write your own.

*Built and tested by code; the server was checked with a fake key only. Not yet tried: sharing with a real key, and hearing a reply spoken through the server. Sharing a key is not something Google's terms provide for, and Google may limit or close the account it belongs to: use a free key on an account without billing.*

## What is new in 4.5.9.9

### Anubis
- His replies and notices follow the language you type in, so an Arabic user gets Arabic.
- Fan speed by command: ask him to read it or change it. He applies only a configuration that matches this device or one you chose; otherwise he says so and offers the fan page.
- Processor heat guard by command: on, off, or a limit from 70 to 90 °C.
- With a key of your own, only your key answers; AnkhCore's proxy is used when you have none or it fails.
- With several Google keys, each model is now asked with every key before a slower voice model is used.
- "احا" is ordinary Egyptian slang to him, not an insult.
- Recording a voice message answers in seconds again: the retired voice model was replaced and one time limit covers all keys.
- The connections drawing opens in a window from his picture on the title bar.
- His notification card shows his name in hieroglyphs, and the voice bar moves while he speaks.

### Mods
- Wobbly Windows 0.115.4.3: a new **Jelly** shape and a larger deformation range.

### Dashboard
- Snow gathers on the cards, and the pointer knocks it to the card below and then to the floor.
- The pile at the bottom has a smooth edge instead of blocks.

### Looks
- Export a picture of your look, and share or receive it as a short code.

### Safety
- A list of mods that break a Windows build can switch them off. It is used only when signed with AnkhCore's key.

*Built and tested by code; the card, the connections window and the snow were checked on a test build picture. Not yet tried on a real PC: the fan and heat guard commands, the voice with several keys, a recorded message, the Jelly shape from the new package, the moving voice bar, the snow falling under the pointer, and the look picture and share code.*

## What is new in 4.5.8.2

### Anubis 2 and the browsers
- Anubis works as a team and names who is answering; **Seshat** (Edge) joins **Bastet** (Chrome).
- The connections drawing, and Bastet and Seshat marks on the top button.
- One button sets up Edge's AI; the browser is woken with no window while you use Anubis.
- Invisible characters that browser models put inside answers are removed.
- Witty is the default tone.
- Anubis says who has joined him: Bastet, Seshat, and when your API key is linked for spoken replies.
- **Three faces** (Gamer, Customization, Work) in the looks page: each arranges the Dashboard and wears its look, after you agree.
- A short vague complaint gets choices; cleaning temporary files now warns that it cannot be undone; a cancelled
  request never reports success; keys and tokens are blanked in the local action history.

### Also
- Thoth has a new blue ankh icon.
- Readable Office mod 1.2, with a dark page mode *(not yet tried on a real accounting program)*.
- Settings, Store and Task Manager glass no longer stops the mouse in Task Manager.

*Built and tested by code, and the connections drawing was checked on screen in English. Not yet tried: the Edge setup button, the three faces, the arrival messages and the drawing in Arabic.*

## Since 4.0.2.0

Everything that changed from 4.0.2.0 to 4.5.0.8, in one place. The version-by-version list is in [CHANGELOG.md](https://github.com/ankhcore/AnkhCore/blob/main/CHANGELOG.md). This is a Beta: items marked as not yet seen live are tested by code and builds only. Please report what does not work.

**Once after updating:** restart Windows, then open your browser's extensions page (`chrome://extensions`, `edge://extensions` or `brave://extensions`) and press **Reload** on AnkhCore Thoth.

### Fixed in this version
- The taskbar Dock no longer stops after a click (it moved once and then stayed still until the mod was reloaded). Dock 2.0.5.
- After an in-app update, Anubis no longer reports mods as missing when they are installed under their new names, and a full uninstall removes them too.

### Ptah, the mod engine
- AnkhCore now has its own mod engine, **AnkhCore Ptah** (built on the Windhawk engine, GPL-3.0). Setup removes an installed Windhawk after asking, and keeps your mod settings.
- **Magic Mods is now Ptah Mods**, with a new icon for every mod, search, a "running only" filter, a preview of what a mod does, and an active count that stops the engine.
- Each Explorer mod shows whether it is really loaded, and known conflicts are pointed out.
- A mod that keeps crashing Explorer or the window manager is switched off by itself, with the reason and the way back. The last working set is saved before every change and can be restored, also from `AnkhCore.exe --recovery`.
- After a new Windows build, mods pause until you turn them back on. *(The guard has not yet been exercised by a real mod crash or a real Windows feature update.)*
- Safe mod packs (Calm, Egyptian, Performance), mod descriptions in Arabic, and "stop all".
- Restarting Ptah waits for every mod host to close first, which fixes "Running the wintips-osd mod failed" and Ptah staying stopped.
- Duplicate mods are removed and your settings move to the new copy.

### Mods
- **New:** Readable Excel and Office, glass for Settings, Microsoft Store and Task Manager, updated Translucent Windows, a glass terminal switch for CMD and PowerShell.
- **Taskbar Dock 2.0.5:** icons no longer shift or hide while dragging.
- **Anubis Windows Animations 6.0.3:** Egyptian emblems, an Egyptian Matrix effect and hieroglyph rain.
- **Explorer light 1.0.2 and later:** the light stays on the items under the mouse, no dark squares around menus, no click effect on the Desktop.
- **Dynamic Island:** AnkhCore's live numbers, a moving ring of colours that also shows charging and low battery, and it takes the top back from the taskbar.
- Lit edges on notifications, quick settings, the calendar and the Start right-click menu.
- Explorer opens with its animation from a desktop double-click, and full-screen detection no longer treats the plain desktop as a game.

### Anubis
- Far better understanding of Arabic and Egyptian, including typing mistakes; he asks when two things could be meant instead of guessing, follows up ("close it"), and keeps your latest message in long talks.
- Answers at once from your PC: processor, graphics, memory, free space, uptime, sums and percentages, and "what can you do?".
- Says what an action will change before doing it, then offers to undo it.
- Step-by-step help for sound, network, slowness, heat and disk space, "why was the PC slow?", and a local weekly health summary.
- In the chat: stop, say again, copy, shorter, translate, Retry, edit and resend a message, Up arrow for your last message, Esc to stop, Ctrl+L for a new chat, time under every reply.
- A redesigned floating window with a reply panel and a writing box, Listen and Copy under every reply, a profile card, and a bar that shows when he listens, thinks or speaks.
- **A new notification bar:** three transparency levels, three sizes, drag and pin, grouping, history, "stop reminding me" and meeting mode.
- **Voice:** with a browser running AnkhCore Thoth he speaks without a key (English); an Arabic voice needs your own key (Gemini for Egyptian, Groq for Saudi). Several keys can be added and he moves to the next when one fails.
- Three ways to connect: your API key, the AI built into Chrome or Edge, or **Bastet**, who keeps Chrome ready in the background.
- While a key or the browser link is missing, his button shows the steps and the buttons for them.
- Insults: the first one stops the Sidebar and the effects, the second stops AnkhCore until you apologise.

### Dashboard and app
- A new dashboard with a large Scan circle, topic circles around it, live readings while scanning, and a Simple or Full choice.
- A compact Anubis chat header, the **Eye of Horus** watch card, shortcuts from CPU and memory readings to the Process Manager, and from "slow PC" findings to the page that fixes them.
- Change timeline with result and Undo, saved snapshots and before/after comparison.
- Component health, file check, repair preview, targeted reset, per-component usage, a privacy page and a sanitized support report.
- Setting search with synonyms, favorites, shortcuts, "What is running", effect preview, section restore and a restart indicator.
- Start by goal, a welcome guide, a release tour and a "What's new" card. **Home, Back and Forward** under the menu.
- Trying a layout for 30 seconds, then keeping it or going back. Cancel for cleanup tasks.
- More of the app in Arabic with mirrored layout (not complete yet), keyboard and screen reader support, no clipped buttons from 100% to 200% scaling.
- Fan Control shows target, applied and measured speed separately. The CPU heat guard is on by default at 85°C.
- A damaged settings file is recovered instead of resetting everything; a crash leaves a local note that is mentioned once. Nothing is sent.

### Looks and performance
- Eight looks (Ankh Original, Pharaoh Gold, Nile Glass, Obsidian, Horus, Cyber Egypt, Pure Windows, Performance), saved to a file, imported, and compared in history.
- **Lamp button:** off, on, or on with click effects; strength, style, and it drives the Explorer light too. A **Refresh** button refreshes Windows and restarts Explorer.
- **Winter frost and snow** (December to February, on by default): ice grows from card edges and snow settles on the buttons.
- Smoother animation, cheaper drawing, sharper text on high-DPI screens, lower background use, a "Light" effects option for slower PCs.
- A theme gallery with search, icon packs with real samples before applying, and an icon theme that leaves Explorer unstable is rolled back.

### Game Mode and profiles
- One button: closes the Sidebar and heavy background programs, pauses background services and effects, uses High performance, silences pop-ups, and restores everything exactly afterwards.
- Profiles for gaming, creation, streaming, cinema, battery, silence and your own, with a daily schedule and a before/after comparison.

### Thoth (تحوت), the browser extension
- WhatsApp and Facebook themes, glass menus and edge light (with distance, strength, thickness and preview), dark mode with exceptions and a schedule.
- Screen privacy mode, quick replies, scheduled messages, export and statistics for WhatsApp; dark glass menus in Gmail.
- Page reader with Arabic support, saved snippets and excerpts, explain or proofread a selection, translate or summarise with the browser's own model.
- Tabs: search, sleep, find duplicates, save sessions.
- The edge light now draws around Facebook cards even without a background picture. *(Not yet seen live on Facebook in this build.)*

### Setup and updates
- Setup is one file that downloads what it needs and checks it against a signed list; icon themes, PowerToys and After Dark download only when needed.
- One press installs the recommended settings, the plan is said in plain steps, a check list shows progress, and leftovers of older versions are cleared while your files stay.
- Effects, icons and agreement pages: switch off any mod or animation, look inside icon packs, read the full terms.
- The update is shown before it downloads, low space and locked files are found first, an interrupted update resumes, and a failed one rolls back.
- AnkhCore checks for updates by itself and updates from inside the app, without the wizard.
- PowerToys 0.102.3290.

## About this repository

This repository contains the **application source** only. **Anubis** (his character, his commands and everything that makes him who he is), the **mods** and the server side are deliberately **not** here: the base and the idea are, but part of it is missing on purpose.

- `src/` - application and installer source (UI and engines)
- `tests/` - unit tests and benchmarks
- `tools/` - build and test scripts (MSVC)
- `docs/` - feature reference, requirements, decisions, screenshots
- `installer/` - third-party notices

Visual effects, Windhawk mods, cursor sets, themes, icon packs, brand artwork and bundled third-party
tools are **not** included, so a full installer cannot be built from this repository alone.

## Support the project

- Patreon: https://www.patreon.com/As3aDelbahary
- PayPal: https://www.paypal.com/paypalme/as3adelbahary

## Links

- Project page: https://www.facebook.com/AnkhCore.Pts
- Developer (As3aD): https://www.facebook.com/As3aD.Elba7ary

## License

All rights reserved. The source is published for viewing only; see
`installer/THIRD-PARTY-NOTICES.txt` for third-party components.

## Special thanks

AnkhCore is built on top of the work of these projects and their authors. Thank you to:

- **ReDrag** - for *Windows Animations*, the foundation Anubis grew from.
- **m417z** and the **Windhawk** team (Ramen Software) - for Windhawk and the *Resource Redirect* mod that
  makes instant icon themes possible, and for the community mods AnkhCore manages.
- **namazso** - for **PawnIO**, its hardware modules and **SecureUxTheme**.
- **The LibreHardwareMonitor contributors**, **Florian K. (Blacktempel)** and **James F. Bellinger** (HidSharp) -
  for the sensor libraries behind the hardware readings.
- **The NoteBook FanControl (NBFC) authors and contributors** - for the notebook fan configurations.
- **The community theme, cursor and icon-pack creators** - niivu, Mr GRiM, Moonnique, Dark Knight, Mr Blade,
  Razorsedge and everyone behind BIB, HUD Evolution, Tech Icons, Magnum Dark, Sweet Paranoia and Big Sur 2.

Every component stays under its own licence; see
[installer/THIRD-PARTY-NOTICES.txt](installer/THIRD-PARTY-NOTICES.txt).
