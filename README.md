# AnkhCore Control Center

**One glass control center for Windows 10 and 11:** monitoring, hardware and fans, a desktop Sidebar, Windows
customization, window animations, tweaks, cleaning and repair, file utilities, app management, backup and recovery,
and **Anubis AI**, an assistant that speaks Egyptian Arabic and English. Native C++ (Win32, Direct2D), 64-bit.

Current release: **4.0 Beta**

![AnkhCore tour](docs/images/tour.gif)

### [Download AnkhCore 4.0 Beta](https://github.com/ankhcore/AnkhCore/releases/tag/v4.0.0)

> **Beta.** The installer is **not code-signed**, so Windows may warn before running it. Some features depend on your
> Windows version, hardware and third-party components. The screenshots and recordings here come from earlier versions.

## Contents

[نبذة بالعربي](#نبذة-بالعربي) · [Install](#install) · [Dashboard and navigation](#dashboard-and-navigation) ·
[Anubis AI](#anubis-ai) · [Monitor](#monitor) · [Sidebar and Mini Monitor](#sidebar-and-mini-monitor) ·
[Windows Studio](#windows-studio) · [Anubis window animations](#anubis---windows-animations) ·
[Windhawk mods](#magic-mods-the-29-bundled-windhawk-mods) · [Icon themes](#icon-themes) · [Quick Orbit](#quick-orbit) ·
[Tweaks](#tweaks) · [Optimize and Repair](#optimize--repair) · [File utilities](#file-utilities) ·
[Apps Manager](#apps-manager) · [Recovery](#recovery) · [Activity](#activity) · [Settings](#settings) ·
[Installer](#installer) · [Safety and privacy](#safety-and-privacy) · [Requirements](#requirements)

## نبذة بالعربي

**عنخ كور** مركز تحكم واحد لويندوز 10 و11:

- **أنوبيس**: مساعد ذكي بيفهم المصري والإنجليزي، بيشغّل ويقفل المودات، يفحص وينضّف، ويقولك الجهاز بطيء ليه.
- **المراقبة**: المعالج والكارت والرام والتخزين والشبكة والمراوح، مع شريط جانبي زجاجي على سطح المكتب.
- **شكل الويندوز**: ثيمات وخلفيات ومؤشرات ماوس و17 ثيم أيقونات و29 مود Windhawk، منهم مود أنيميشن أنوبيس.
- **العناية بالجهاز**: تنظيف، فحص عميق، إصلاح، تقرير صحة، وتعديلات ويندوز بترجع زي ما كانت.
- **أدوات الملفات**: ترتيب وإعادة تسمية ومكررات ومقارنة ومساحة وفك قفل وصلاحيات وصور وأرشيفات.
- **البرامج والاستعادة**: تحديث وإزالة، نسخ احتياطي للإعدادات والبرامج، ونقاط استعادة وسجل بالتراجع.

**التثبيت:** نزّل `AnkhCore_4.0.0_Beta_Release.zip`، فك الضغط **كله**، وشغّل `AnkhCore_Installer.exe` كمسؤول.

## Install

1. Download **`AnkhCore_4.0.0_Beta_Release.zip`**.
2. Extract the **whole** zip. The `.ankhcore` files must stay beside the installer.
3. Run `AnkhCore_Installer.exe` as administrator.

The single `AnkhCore_Installer.exe` on the release page is for the **in-app update**: it renews the program only.
It is not a first install.

SHA-256 of the zip: `e2077f21eee6022bea21650a4f578ffd81fdccb842f5b4d0dee0a00fbee7409f`
SHA-256 of the installer: `474d341833342f58eaed60f5d295c7b9600f85018527630bf18d0e211479b435`

## Dashboard and navigation

![Dashboard](docs/images/dashboard.png)

- A free **widget board**: live telemetry, scan circle, connected devices, studio and security, quick workspace,
  navigation circle, monitor cards, Anubis chat, "Why is my PC slow?" and work profile. Drag, resize, choose, add,
  remove and reset.
- **Navigation circle** with live readings; movable, resizable and configurable. The Classic theme keeps a left menu.
- **Ctrl+K** searches every page and many jobs, in Arabic (including slang) and English.
- A System Care card that scans and fixes without leaving the Dashboard.

Sections: Dashboard, Monitor, Sidebar, Windows Studio, Tweaks, Optimize & Repair, Apps Manager, Recovery, Activity,
About, Anubis AI, plus Settings from the top bar.

## Anubis AI

- A chat page, a Dashboard chat card, cards at the screen corner and a shortcut. Arabic and English.
- Understands plain speech and knows AnkhCore's pages and the bundled mods (read from the mods' own source files).
- **Acts for you:** switches mods on or off, changes a mod setting (checked and rolled back if it fails), shows and
  frees memory, scans, cleans after asking, runs the slow-PC check, reads the screen.
- **Watch:** memory, system drive space, CPU temperature, programs that stop responding, critical Windows services.
- **System Detective:** why the PC is slow, with each finding marked Confirmed, Probable or Unverified.
- **Process Hunter:** pick a window and see the program behind it, who started it, its signature and what it uses.
- **Screen Intelligence:** names the buttons and error messages of the window behind AnkhCore through Windows UI
  Automation. No screenshots; text inside fields is not read.
- **Memory:** only what you tell it to remember; it refuses passwords and keys; you can view, export or erase it.
- Thermal warnings, a PC advisor, quiet hours, three tones, notification position.
- The online model is used only after you agree; your own key is stored encrypted for your Windows account.

## Monitor

![Monitor](docs/images/monitor.png)

- **System Monitor:** live readings, graphs and history.
- **Hardware Information:** system, processor, graphics, memory, drives, adapters, fans and which sensors can be
  read; copyable summary and report.
- **Network Monitor:** adapters, live speed, history, totals, Wi-Fi signal. Port Hunter shows which program uses a port.
- **Fan Control:** 243 built-in notebook configurations; a best match is suggested and nothing is applied until you
  press Apply. Minimum and maximum speed, smooth changes, thermal override, "Return to automatic", a watch-only mode
  and an optional read-only HWiNFO source. Some notebooks do not expose their fans.
- **Startup & Background:** start with Windows, start in the tray, background monitoring engine.

![Fan Control](docs/images/fan-control.png)

## Sidebar and Mini Monitor

![Sidebar](docs/images/sidebar.png)

- Sections for CPU, graphics, memory, storage, network and fans; Minimal, Standard, Detailed or custom.
- Indicators, gauges, numbers or graphs; order, width, height, edge, monitor, layer, auto-hide, click-through.
- Glass background and **its own card opacity, tint and colour**; presets "Glass sidebar" and "Solid cards";
  saved appearance profiles.
- **Mini Monitor:** a small floating readout.
- Monitoring preferences: sampling, history, alerts and thresholds.

## Windows Studio

![Windows Studio](docs/images/windows-studio.png)

- **Theme Manager:** AnkhCore's Windows 11 theme families, with theme-patch check and repair.
- **Wallpaper Manager:** Anubis / AnkhCore wallpapers with shuffle.
- **Cursor Manager:** cursor schemes with preview and restore.
- **Icon Manager:** whole-system icon themes with recovery.
- **Magic Mods:** the Windhawk mods, their settings, and a conflict detector.
- **PowerToys:** switches for Microsoft PowerToys utilities, with a backup.
- **Quick Orbit**, **Clipboard History**, **Workspaces** and **Context Profiles** (below).
- **After Dark for Windows 10** packs, matched to the Windows release by Setup.

## Anubis - Windows Animations

AnkhCore's own Windhawk mod (6.0) animates minimize, restore, open, close and Alt+Tab:

- 20 numbered effects and 78 Reality Effects in the families (ANKH), (LIGHT), (3D), (MATERIAL), (SPACE), (VOLT)
  and (MIRROR).
- Random pools, shuffle, paired restore, per-program animations.
- Works with Electron, WinUI 3 and UWP windows through its compatibility engine.
- A derivative of *Windows Animations* by ReDrag (MIT).

![Window effects](docs/images/effects-dissolve-flip-swirl.gif)

![Portal, ankh and rainbow border](docs/images/effects-portal-ankh-border.gif)

![Opening and closing windows](docs/images/window-open-close.gif)

![Minimize and restore](docs/images/app-minimize-restore.gif)

## Magic Mods: the 29 bundled Windhawk mods

| Mod | What it does | Author |
|---|---|---|
| Anubis - Windows Animations | Window animations (above) | As3aD Elbahary, from ReDrag's work |
| AnkhCore Global Acrylic Tuner | Reduces Windows 11 acrylic blur strength | AnkhCore |
| Resource Redirect | Loads alternative icons and resources without changing system files | m417z |
| Translucent Windows | Native translucent effects | Undisputed00x |
| Wobbly Windows | Compiz / KDE style wobbly windows | lalimatyus |
| Dynamic Island for Windows | A live pill overlay: media, downloads, clipboard, battery | Himanshu |
| Taskbar Dock Animation Plus | macOS-like hover animation on the taskbar | incconutwo |
| File Operation Styler | A new look for copy / move / delete dialogs | digART |
| File Explorer WinUI-Like Content Animation | Page transitions in File Explorer | crazyboyybs |
| WinUI Context Menu Animation | Animated context menus | crazyboyybs |
| Windows 11 Start Menu Styler | Restyles the Start menu | m417z |
| Windows 11 Notification Center Styler | Restyles notifications and quick settings | m417z |
| Windows 11 File Explorer Styler | Restyles File Explorer | m417z |
| Taskbar Clock Customization | Custom taskbar clock | m417z |
| Taskbar tray icon spacing and grid | Tray spacing or a tray grid | m417z |
| Start button colorizer | Colour and size of the Start button | m417z |
| Middle click to close on the taskbar | Close programs with the middle button | m417z |
| Slick Window Arrangement | Smoother window snapping and arranging | m417z |
| Custom Window Corner Radius | Window corner roundness | m417z |
| OverhauldedWin Alt+Tab | A modern Alt+Tab switcher | IMiloDev |
| Windows 11 Accent Window Border | Accent colour on window borders | Guerra24 |
| Windows 11 Start Menu Power Buttons | Power buttons in the Start menu | Hakuuyosei |
| Lock Screen Clock Styler | Lock screen clock styles | ali0zdas |
| Mouse Trail | A trail that follows the pointer | MCheng404 |
| WinTips OSD | On-screen tips for Caps Lock, copy and paste | DoYouNatureQ |
| Explorer TreeItem Tweaker | Tweaks the Explorer navigation tree | Languster |
| Modernize Folder Picker Dialog | Replaces the old "Browse For Folder" | aubymori |
| Open With - Remove Microsoft Store item | Cleans the "Open with" menu | aubymori |
| UXTheme hook | Allows custom Windows themes | rounk-ctrl |

Each mod keeps its author's licence. Windhawk is by Ramen Software.

![Windhawk](docs/images/windhawk.png)

## Icon themes

17 themes, switched without a restart and without patching system files (through Resource Redirect), with a recovery
point and "Restore default icons": 3D Purple, Alienware Invader, Amy Dark, Big Sur, Big Sur Dark, Big Sur Light,
Candy, Coloration, HAL Green, HUD Machine Blue, macOS Elegance, Magnum Dark, Pear Blue Dark, Sweet, Tech,
Tela Black and Windows 23.

![Start menu](docs/images/start-menu.jpg)

![File Explorer](docs/images/explorer-open.jpg)

![Quick settings](docs/images/quick-settings.jpg)

## Quick Orbit

A radial launcher on a mouse button or key, with profiles, submenus and your own programs:

- **Capture:** region to clipboard or PNG, full screen, active window, Snipping Tool.
- **Editing:** copy, paste, cut, undo, redo, select all, find, clear clipboard, recent clips.
- **Windows:** show desktop, minimize, maximize, close, task view, Task Manager, Explorer, lock, Settings.
- **Productivity:** emoji panel, calculator, Notepad.
- **AnkhCore:** Dashboard, Monitor, System Care, Quick Bar, clipboard history, Process Hunter, next profile,
  workspaces, Storage Radar.

Programs it opens never run as administrator.

## Power tools (off until you turn them on)

- **Clipboard History** with **Quick Bar** (Ctrl+Shift+Space): encrypted for your Windows account; programs that mark
  content as private are skipped, which cannot cover every sensitive text.
- **Context Profiles:** Gaming, Battery Saver, Focus and work profiles; fan settings are never changed.
- **Workspaces:** save the open programs and reopen them in one click.

## Tweaks

![Tweaks](docs/images/tweaks.png)

- Categorized Windows performance, privacy and behaviour tweaks, each with state verification and rollback.
- Optional Windows services (updates, security, network and audio services are not listed).
- Startup apps: turn programs off without uninstalling them.

## Optimize & Repair

![Optimize & Repair](docs/images/optimize-repair.png)

- **System Care:** a read-only smart scan (junk, application caches, broken shortcuts, app and Windows updates);
  nothing is cleaned until you choose. Memory freeing with before and after figures.
- **Smart Cleaner:** items sorted as Safe, Review (never ticked for you) and Protected (only measured).
- **AutoCare:** scheduled cleaning of Safe categories you allow; off until you turn it on.
- **Registry Care:** looks only for leftovers of removed programs, keeps backups, and promises no speed-up.
- **DeepScan:** read-only checks of integrity, storage, drivers, services, startup, security and performance.
- **Self Repair:** confirms the problem, protects what it can, and says "Fixed" only when a check confirms it.
- **Health Report:** a score from the latest DeepScan, with what changed since the one before.
- **Process Manager:** priority, cores, efficiency mode, suspend and resume, rules; protected processes are refused.
- **Windows Updates:** detect and download selected updates; AnkhCore does not install them or restart Windows.
- **Drivers**, **Storage** (disk health with smartctl) and **Windows Tools** (DISM, SFC, check disk, DNS and more).
- **Storage Radar:** which folders grew since the last scan.
- **Diagnostics:** crash and event detective, boot profiler, health trends.

## File utilities

| Tool | What it does |
|---|---|
| File Architect | Sorts a folder into category sub-folders, with preview and undo |
| Bulk Renamer | Rules and patterns, every new name previewed, undo |
| Duplicate Finder | Identical contents only; chosen copies go to a quarantine |
| Folder Compare | What differs between two folders; copying only adds missing files |
| Space Analyzer | Largest folders and files, old large files (read-only) |
| File Unlocker | Shows which programs hold a file; system processes are never closed |
| Access Control | Shows permissions and takes back access to your own files, with backups |
| Image Converter | Converts pictures into new files; can remove photo details |
| Metadata Inspector | What a file stores about itself, including location |
| Archive Manager | Works with compressed archives |

## Apps Manager

![Apps Manager](docs/images/apps-manager.png)

- Installed programs and Store / built-in apps.
- **Uninstall Manager:** several programs one after another with their own uninstallers, leftover cleanup with a
  recovery folder and undo.
- **App Updates** (UniGetUI session): all or one by one, recovery point first, verification, skip rules.

## Recovery

![Recovery](docs/images/recovery.png)

- **Backup & Migration:** `.acbackup` archives with selective restore; automatic backup before major changes.
- **Software Backup and Restore:** program folders, settings and registry keys where possible; each part is checked
  by SHA-256 when restored. Passwords, sign-ins, tokens and drivers are never copied.
- **Recovery Points** and **Recovery History** with undo for supported changes.
- `.acpreset` bundles for your look and settings.

## Activity

Operation history, error log, support bundle export, and **Watchdog**, which shows what was added to Windows startup
since the list you accepted.

## Settings

General, Appearance (window material Acrylic, Frosted, Wallpaper Glass, Solid or Clear Glass; tint, blur, glow,
motion, card colour, 12/24-hour clock), Performance, Notifications, Updates, Privacy and Advanced.

## Installer

Fresh install, update, repair, clean install and rollback. Components are verified against a SHA-256 manifest.
It never restarts Windows by itself. Updates keep your settings.

## Safety and privacy

- It reads first and changes only what you choose; reversible changes have an undo or a recovery point.
- Documents, photos, passwords and browser sessions are never cleaned.
- No automatic Windows Update installation or restart. No telemetry, no location access.
- Anubis goes online only after you agree.
- AnkhCore checks the GitHub repository for new versions and requires an update when one exists.
- No Windows Defender exclusions are added.

## Requirements

- 64-bit Windows 10 (1607 or later) or Windows 11. Theme application and several mods are Windows 11 only.
- Administrator rights for Setup, about 1.1 GB of disk space.
- Internet access for updates, the online assistant and downloads.

## About this repository

It holds documentation, releases and an **older snapshot** of the application source. The current source, the mods,
themes, artwork and bundled tools are not here, so the 4.0 installer cannot be built from this repository.
See [CHANGELOG.md](CHANGELOG.md) for what changed.

## Support the project

- Patreon: https://www.patreon.com/As3aDelbahary
- PayPal: https://www.paypal.com/paypalme/as3adelbahary

## Links

- Project page: https://www.facebook.com/AnkhCore.Pts
- Developer (As3aD): https://www.facebook.com/As3aD.Elba7ary

## License

All rights reserved. The source is published for viewing only; see
[installer/THIRD-PARTY-NOTICES.txt](installer/THIRD-PARTY-NOTICES.txt) for third-party components.

## Special thanks

- **ReDrag** for *Windows Animations*, the foundation Anubis grew from.
- **m417z** and the **Windhawk** team (Ramen Software), and every mod author listed above.
- **namazso** for **PawnIO**, its hardware modules and **SecureUxTheme**.
- **The LibreHardwareMonitor contributors**, **Florian K. (Blacktempel)** and **James F. Bellinger** (HidSharp).
- **The NoteBook FanControl (NBFC) authors and contributors** for the notebook fan configurations.
- **The theme, cursor and icon-pack creators:** niivu, Mr GRiM, Moonnique, Dark Knight, Mr Blade, Razorsedge and
  everyone behind BIB, HUD Evolution, Tech Icons, Magnum Dark, Sweet Paranoia and Big Sur 2.

Every component stays under its own licence.
