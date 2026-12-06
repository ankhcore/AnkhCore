# AnkhCore Control Center

A Windows desktop application that combines **system monitoring, maintenance, customization,
application management and recovery** in one place. Native C++ (Win32), built for 64-bit
Windows 10 and Windows 11.

> **Status:** Beta. Some features depend on your Windows version, hardware and third-party
> components; those dependencies are stated next to each feature below.

## Anubis - the window-animation engine

**Anubis - Windows Animations** (version 3.6) is AnkhCore's own Windhawk mod. It animates the four things
a window does - **minimize, restore, open and close** - and the Alt+Tab switch, and it goes far beyond a
fade or a slide:

- **20 numbered effects**, written for Anubis: Thanos Snap, Shatter, Pixel Collapse and Rebuild, Vortex
  (a window that twists into a spiral galaxy), Singularity, Pixel Implosion, Side Collapse, Digital Glitch
  in three flavours (RGB Split, Spectrum, Signal Corruption), Horizontal and Vertical Disintegration,
  Pixel Wave, Radial Burst, Digital Evaporation and more.
- **56 Reality Effects in five families** - the family is part of the name:
  - **(ANKH)** - the signature family, 20 effects (see below).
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
  shatters it. As far as the author knows, this is the first time Windows windows have been animated with
  a branded signature library like this.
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

The recordings further down show these effects on a real desktop.

> **Credit.** Anubis is an independently maintained derivative of *Windows Animations* by ReDrag (MIT
> licence). The original licence and attribution are preserved; the effects, the Reality and Signature
> families and the engine above were added by As3aD Elbahary.

## Anubis-ai - the built-in assistant

**Anubis-ai** is a chat and voice assistant built into the Dashboard and its own Anubis page. It is a
separate system from the Anubis window-animation mod above; they share a name and a mascot, not code.

- **Talk or type**, in natural Egyptian Arabic, Arabic or English. Typos and slang are understood - you do
  not need to know a feature's technical name ("the thing that follows the mouse" finds the mouse-trail mod
  on its own).
- **Three-tier smart routing**, tried in order so the assistant always answers something: your own free
  Google Gemini key (`aistudio.google.com/apikey`) - a keyless pooled proxy - a free keyless online
  fallback - and, with no internet at all, a fully offline local parser that still understands a wide
  vocabulary of direct commands (close/minimize a window, clean the RAM, run a scan, open a page, toggle a
  mod) with zero network request.
- **Spoken replies**, with your own Gemini key: Anubis answers out loud in a natural Egyptian Arabic voice
  (Gemini's speech model), in three modes - Off, Quick-Summon only, or Always. In Always mode he also
  speaks up on his own for things he finds worth telling you (a finished scan, a temperature back to
  normal, a cleanup done), not only when you ask him something.
- **Quick-Summon**: a hotkey card at the corner of the screen for a fast question without opening the app.
- **A rotating Egyptian voice, not a recording.** Terms of address (يا ريس / كبير / أسطى / باشا / برنس /
  هندسة...) come and go naturally - about three replies in ten, never the same one twice in a row, and
  never during a real error or a distressed moment.
- **Acts only through the application.** Every action Anubis performs - opening a page, toggling a mod,
  changing a mod setting, cleaning memory, running a scan - is the same action a click in the UI would
  trigger; he never claims something happened unless the application itself reports it, and he never asks
  for a password, a token or a recovery code.
- **Nothing is sent anywhere until you say yes.** Online use is an explicit opt-in; without it, Anubis only
  understands the offline command set on this PC.

## Change your whole icon set in seconds - no restart, no system files touched

The **Icon Manager** (Windows Studio > Appearance & Themes) switches the icons of the entire system - File
Explorer, the Start menu, This PC, drives, folders, system dialogs - from one click:

- **In about three seconds** on the author's PC, from one icon theme to another.
- **No restart** and no sign-out. Windows is told the icons changed and repaints them; the page says plainly
  what was verified and offers *Restart Explorer* if a window still shows the old icons.
- **No system files are modified.** Windows' own `imageres.dll`, `shell32.dll` and the other icon
  libraries stay exactly as Microsoft shipped them. A mod redirects the *loading* of those resources in
  memory to the theme you chose, so **Restore default icons** is instant and nothing can be left broken
  on disk.
- **17 icon themes**, each converted by AnkhCore into the form the redirect needs, validated before it is
  applied, with a recovery point first.
- The older method of swapping the icon files (which needs a restart) is still there as a secondary
  recovery option.

Under the hood this is done by the **Icon Resource Redirect** Windhawk mod, which is third-party work by
m417z (GPL v3) and ships with AnkhCore. What AnkhCore adds is everything around it: the theme catalogue,
the conversion of 7TSP-style packs, validation, one-click apply and switch, restore, recovery points and the
honest status messages. To the author's knowledge, no other tool lets you swap a full Windows icon theme
this quickly without a restart and without patching system files.

## Windows animations in action

With the **Anubis - Windows Animations** mod (managed from Windows Studio > Windhawk), ordinary Windows
windows get their own open, close, minimize and restore effects. Everything below is a real recording or
screenshot of the full desktop: the AnkhCore desktop Sidebar on the right, the taskbar at the bottom, and
the theme applied to the Start menu, File Explorer and the quick settings flyout.

**Start menu** - themed with the same translucent acrylic look

![Start menu](docs/images/start-menu.jpg)

**File Explorer ("This PC")** - open, with the theme and acrylic blur

![File Explorer](docs/images/explorer-open.jpg)

**Quick settings** - Wi-Fi, Bluetooth and the other tiles

![Quick settings](docs/images/quick-settings.jpg)

**Window effects in motion** - the same windows, a different animation each time

![File Explorer effects](docs/images/effects-this-pc.gif)

![Dissolve, 3D flip and ink swirl](docs/images/effects-dissolve-flip-swirl.gif)

![Portal ring, glowing ankh and rainbow border](docs/images/effects-portal-ankh-border.gif)

**Opening and closing windows** - File Explorer ("This PC") and Notepad

![Opening and closing windows](docs/images/window-open-close.gif)

**Minimizing and restoring AnkhCore** - four rounds, each with a different effect

![Minimizing and restoring AnkhCore](docs/images/app-minimize-restore.gif)

## Contents

0. Highlights: [Anubis window animations](#anubis---the-window-animation-engine) ·
   [Anubis-ai assistant](#anubis-ai---the-built-in-assistant) ·
   [Instant icon themes](#change-your-whole-icon-set-in-seconds---no-restart-no-system-files-touched) ·
   [Animations in action](#windows-animations-in-action)

1. [Main navigation](#main-navigation)
2. [Dashboard](#dashboard)
3. [Monitor](#monitor)
4. [Sidebar and Mini-Monitor](#sidebar-and-mini-monitor)
5. [Windows Studio](#windows-studio)
6. [Tweaks](#tweaks)
7. [Optimize & Repair](#optimize--repair)
8. [Apps Manager](#apps-manager)
9. [Recovery](#recovery)
10. [Activity](#activity)
11. [Settings](#settings)
12. [Installer](#installer)
13. [Safety, privacy and reversibility](#safety-privacy-and-reversibility)
14. [Requirements](#requirements)
15. [About this repository](#about-this-repository)

## Main navigation

Dashboard · Monitor · Sidebar · Windows Studio · Tweaks · Optimize & Repair · Apps Manager ·
Recovery · Activity · About. The Settings button opens the configuration categories.

Every page carries its own radial shortcut wheel around the live CPU/GPU dial - hover it to jump
straight to another page:

![The in-app radial navigation wheel](docs/images/quick-orbit-nav.jpg)

## Dashboard

- **Anubis System Health** gauge: reflects the last scan result, a cleanup preview and the first problem found.
- Live tiles for CPU, graphics, memory, storage, network and fans, with a 60-second system pulse graph.
- Security and disk summary (antivirus, firewall, UAC, Secure Boot, system disk, disk health / restore points).
- System summary (Windows version, uptime, theme, theme patch, Windhawk state, icons / cursors).
- Quick actions: Scan & clean, Repair, Apply theme, Open Windhawk. Scan actions route to System Care.
- Anubis-ai chat, Anubis watch status, Live telemetry, Work profiles and the System scan gauge, all on one page.

![Dashboard](docs/images/dashboard.jpg)

## Monitor

File Explorer themed by Windhawk, with the AnkhCore Sidebar always live on the right:

![File Explorer and drives, with the live Sidebar](docs/images/explorer-this-pc-drives.jpg)

### System Monitor
Live system readings, graphs and historical monitoring data.

### Hardware Information
Hardware inventory (system, processor, graphics, memory, drives, network adapters, fans), which
sensors AnkhCore can read, a copyable hardware summary, a hardware report and a device profile.
Read-only: nothing on this page changes the hardware.

### Network Monitor
Adapters, live speed, download / upload history graphs, transfer totals (session, today, since
boot, lifetime), Wi-Fi signal information, and automatic / all / manual adapter selection.

### Fan Control
AnkhCore includes its own fan-control engine.

- Shows which fans are present and distinguishes values that can be **read** from fans that can be **controlled** on the current PC.
- **243 built-in notebook configurations**; you choose and confirm the configuration for your computer model.
- **Minimum fan-speed control** that increases with temperature.
- **Thermal override** at 92 °C for 8 seconds.
- **Return to automatic** hands control back to the BIOS.
- Never lowers fans below the hardware's own behavior.
- Limits: actual fan writes depend on the notebook's embedded controller. Some Lenovo Legion, ASUS, MSI and Acer models may not expose a supported driverless reader; unsupported hardware is reported as "not exposed" with the reason.

![Fan Control](docs/images/fan-control.jpg)

### Startup & Background
Start with Windows (scheduled task, no service), start minimized to the system tray, and a
background monitoring engine that keeps the Sidebar and Mini-Monitor running while the window is closed.

### Monitoring Preferences
Sampling frequency, history length, alerts and thresholds, toast and tray notifications, network adapter selection.

## Sidebar and Mini-Monitor

The Sidebar is a desktop widget docked to a screen edge. It stays part of the desktop without
reserving screen space or taking mouse input.

- **Sections:** CPU, Graphics, Memory, Storage, Network, Fans.
- **Detail levels:** Minimal, Standard, Detailed.
- **Visual styles:** Indicators, Gauges, Numeric values, Graphs. The Network section presents download and upload separately.
- **Layout:** choose visible sections, change their order, width, height, screen edge and target display.
- **Appearance:** opacity, material (Solid, Frosted, Acrylic), tint, accent colors, text size, spacing, glow, animation.
- **Display layer:** Desktop (default), Below windows, Normal, Always on top.
- **Saved appearance profiles.**
- **Mini-Monitor:** a small floating system readout with its own appearance configuration.

## Windows Studio

![Windows Studio](docs/images/windows-studio-hub.jpg)

### Appearance & Themes
- **Theme Manager:** the BIB and BIB3 theme families (theme application is Windows 11 only), theme patch check and repair.
- **Wallpaper Manager:** Anubis / AnkhCore wallpapers, shuffle and interval setting.
- **Cursor Manager:** AnkhCore cursor schemes, preview, apply, and restore the previous scheme or the Windows default.
- **Icon Manager:** icon themes applied through Windhawk Resource Redirect, with icon recovery.

### Windhawk
[Windhawk](https://windhawk.net) is integrated as a tool managed through AnkhCore: mods are listed in
collapsible categories, with per-mod settings and staged application. No automatic Windhawk update and
no extra Windhawk shortcuts.

**Magic Mods** - every mod, grouped by category, toggled on or off from one page:

![Magic Mods](docs/images/magic-mods.jpg)

**Quick Orbit** - a customizable radial command center that opens around the cursor on the desktop,
with quick actions (Snip to Clipboard, Copy, Paste, Calculator, Process Hunter, Active Window, Show
Desktop, File Explorer and more):

![Quick Orbit opening on the desktop](docs/images/quick-orbit.gif)

Its own settings page controls the wheel's geometry, colors, actions and triggers:

![Quick Orbit settings](docs/images/quick-orbit-settings.jpg)

**Context Profiles** - gaming, development, content creation, maintenance and silent work profiles,
switched by hand or automatically:

![Context Profiles](docs/images/context-profiles.jpg)

**Explorer Context Menu Classic** in action - the classic right-click menu, no Shift or "Show more options":

![Classic right-click context menu](docs/images/context-menu-classic.png)

Documented mod catalog (31):
Anubis - Windows Animations · Icon Resource Redirect · Explorer Reveal Glow · Translucent Windows ·
Wobbly Windows · AnkhCore Acrylic Tuner · Dynamic Island for Windows · Taskbar Dock Animation ·
Windows 11 Start Menu Styler · **Explorer Context Menu Classic** (new: always shows the classic
right-click menu, no more holding Shift or picking "Show more options") · Notification Center Styler ·
File Explorer Styler · File Explorer Content Animation · Custom Corner Radius · Win11 Accent Border ·
Taskbar Clock Customization · Taskbar Notification Icon Spacing · Taskbar Start Button Colorizer ·
Taskbar Button Click · WinTips OSD · Overhauled Alt-Tab · Slick Window Arrangement · Mouse Trail ·
UxTheme Hook · File Operation Styler · Explorer Tree Item Tweaker · Win11 Power Buttons ·
WinUI Context Menu Animation · Lock Screen Clock Styler · Modernize Folder Picker Dialog ·
Remove Microsoft Store "Open With".

**Anubis - Windows Animations** includes numbered window animation effects, Reality Effects, a
signature library and random packs. The exact catalog depends on the installed Anubis mod build.

### PowerToys
Setup can install Microsoft PowerToys (skipped when already installed). AnkhCore provides controls for
**16 PowerToys utilities** by changing each utility's `enabled` flag, and keeps a backup.

### After Dark for Windows 10
Setup detects the Windows 10 release (1607 through 22H2) and installs a matching After Dark pack where one exists.

## Tweaks

29 reversible Windows behavior tweaks (for example telemetry, Device Management WAP Push, retail demo,
remote registry, Media Player network sharing). Each tweak describes what it changes, and every change can be undone.

## Optimize & Repair

![Optimize & Repair](docs/images/optimize-repair-hub.jpg)

![System tools and Health and care](docs/images/optimize-repair-tools.jpg)

**Utilities** - ten file and system tools (organize, rename, find duplicates, compare, analyze space,
unlock, permissions, pictures, file details and archives):

![Utilities](docs/images/utilities.jpg)

### System Care (Smart scan)
One **read-only** scan for:
- Cleaner items (caches, temporary files) and eight application caches.
- Broken shortcuts.
- Application updates and Windows updates.

Each finding carries a classification (**Cleanable**, **Review required**, **In use**, **Protected**), evidence, size and an Ignore action.

- Scanning never deletes files. Cleanable items start selected; Review-required items do not.
- Space is counted only after a second measurement.
- **Clean Selected** cleans only what you selected. **Update All / Fix All** performs only supported safe actions.
- Broken shortcuts are moved to a recovery folder and can be undone.

### Windows Updates
Detect updates offered by Windows Update, select individual updates, download only the ones you chose, with
progress, cancel and background download. AnkhCore does **not** install Windows updates, restart Windows,
or change Windows Update settings, policies or services.

### Process Manager
List processes, change priority, select CPU cores, efficiency mode, end an ordinary application, automatic
rules and Restore. Critical and security processes are protected.

### Drivers · Storage · Windows Tools · Repair
- **Drivers:** driver area under Optimize & Repair.
- **Storage:** disk health and SMART information through the bundled smartctl 7.5.
- **Windows Tools:** DISM, SFC and other Windows utilities, plus quick tools such as free up RAM, flush DNS, network tuning, close background apps, disk cleanup and check disk.
- **Repair:** repair actions, including a scheduled repair after restart.

## Apps Manager

![Apps Manager](docs/images/apps-manager.jpg)

![Apps Manager, live stats](docs/images/apps-manager-updates.jpg)

- **Installed Apps** and **Built-in / Store Apps** inventories.
- **Uninstall Manager:** select several programs and run each program's own uninstaller one after another, clean supported leftovers, use a recovery folder, and Undo recoverable cleanup.
- **App Updates** (a private UniGetUI session, separate from Windows Update): Update All or one by one, create a recovery point first, verify afterwards, cancel between programs, Skip this version, Always skip, Restore skip settings.

## Recovery

- **Backup & Migration:** portable `.acbackup` archives with selective restore, settings merge, and automatic pre-change backups.
- **Recovery Points:** create and manage restore points for supported reversible changes.
- **Recovery History:** a journal of every change AnkhCore made, with Undo for supported operations (individually or all).

## Activity

Operation history and error log, with Export log, Export support bundle (.zip) and Open log folder.

## Settings

Seven categories: **General · Appearance · Performance · Notifications · Updates · Privacy · Advanced.**

Appearance controls: window material (**Acrylic, Frosted, Wallpaper Glass, Solid, Clear Glass**), tint, blur,
glow, motion and battery behavior.
- Acrylic / frosted use Windows 11 22H2 or later; older Windows versions get a simulated wallpaper glass.
- Solid is used when transparency is disabled, high contrast is on, or Battery Saver requires it.
- Clear Glass makes the window itself see-through and applies a light wallpaper blur inside cards.

That same acrylic material carries over to system dialogs, such as a file-copy progress window:

![Acrylic blur on a file-copy dialog](docs/images/file-copy-acrylic.jpg)

### About
Version, update check, and links to the developer, support and GitHub - reachable from Quick Orbit too:

![About page](docs/images/about.jpg)

## Installer

Supports fresh install, update, repair, clean install and rollback (`--rollback`).

- Pages: Welcome → Options → Install → Completion (Restart Later is the default, Restart Now, Finish). The installer never restarts Windows automatically.
- Package components (Windhawk, IconThemes, Mods, WindowsAssets, AfterDark, PowerToys, Tools) are verified against a `COMPONENTS.sha256` manifest before installation.
- New installs use the developer-selected default appearance profile; updates keep your own settings.
- Backups and personal files are not deleted by any setup mode.

## Safety, privacy and reversibility

- Read first; change only after you choose. Reversible changes have an undo path or a recovery point.
- No registry cleaning. Documents, Downloads, photos, passwords and browser sessions are never touched.
- No automatic Windows Update installation or restart, and no change to Windows Update policies.
- **No telemetry and no location access.** Logs and support bundles stay on your PC (they may contain folder paths).
- The sensor helper reads hardware information; fan writes happen only after you confirm a configuration.

## Requirements

- 64-bit Windows 10 (1607 or later) or Windows 11. Theme application is Windows 11 only.
- Administrator rights for Setup; about 1.1 GB of disk space for the full package.
- Internet access for application updates, Windows Update detection and downloads, and the optional Windhawk compiler.
- Fan control, After Dark, acrylic materials and some Windhawk operations depend on hardware, Windows version or components.

The full reference is in [docs/FEATURES.md](docs/FEATURES.md).

## About this repository

This repository contains the **application source** only:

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
