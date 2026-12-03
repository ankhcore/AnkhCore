# AnkhCore Control Center

**Everything you do to look after a Windows PC, and to make it look the way you like, in one program.**
AnkhCore shows you what your computer is doing, controls its fans, cleans and repairs it, restyles Windows from the
icons to the window animations, manages your programs and your backups, and has its own assistant, **Anubis**, that
does these jobs when you simply ask. For Windows 10 and 11, 64-bit.

Current release: **4.0 Beta**

![AnkhCore tour](docs/images/tour.gif)

### [Download AnkhCore 4.0 Beta](https://github.com/ankhcore/AnkhCore/releases/tag/v4.0.0)

> **Beta.** The installer is not code-signed, so Windows may warn before running it. Some features depend on your
> Windows version and hardware. The screenshots and recordings here come from earlier versions.

## What you can do with it

| You want to... | AnkhCore does it with |
|---|---|
| Know why the PC is slow, hot or full | Dashboard, System Detective, Process Hunter, DeepScan, Storage Radar |
| See temperatures and usage all the time | Desktop Sidebar, Mini Monitor, alerts |
| Make a notebook quieter or cooler | Fan Control |
| Free memory and disk space safely | System Care, Smart Cleaner, AutoCare, Duplicate Finder |
| Fix Windows problems | Self Repair, Windows Tools, Health Report |
| Change how Windows looks and moves | Themes, icon themes, wallpapers, cursors, 29 mods, window animations |
| Do everyday actions from the mouse | Quick Orbit, Quick Bar, Clipboard History |
| Tidy, rename, compare and convert files | Ten file utilities |
| Update or remove many programs | Apps Manager |
| Go back if something goes wrong | Recovery points, backups, history with Undo |
| Just ask in your own words | Anubis AI |

## Install

1. Download `AnkhCore_4.0.0_Beta_Release.zip` and extract **all** of it.
2. Keep the `.ankhcore` files beside the installer and run `AnkhCore_Installer.exe` as administrator.
3. Choose what to install. Setup checks every component before installing and never restarts Windows by itself.

The single `AnkhCore_Installer.exe` on the release page is for updating from inside the program; it is not a first
install. Setup can also repair, clean-install or roll back.

- zip SHA-256: `e2077f21eee6022bea21650a4f578ffd81fdccb842f5b4d0dee0a00fbee7409f`
- installer SHA-256: `474d341833342f58eaed60f5d295c7b9600f85018527630bf18d0e211479b435`

## Dashboard: your PC at a glance

![Dashboard](docs/images/dashboard.png)

- One screen answers "is my PC fine?": live processor, graphics, memory, storage, network and fan readings, health
  check result, security state and system summary.
- Build your own: drag cards, resize them, choose what each shows, add or remove them.
- Scan and fix from the Dashboard itself, free memory, or ask Anubis in the chat card.
- Move around with the **navigation circle**, which also shows live readings, or with classic menus.
- Press **Ctrl+K** and type what you want in English or Arabic to jump to it or run it.

## Anubis AI: ask, and it is done

- Talk to it in English or Arabic, including everyday Egyptian Arabic.
- **It acts:** turns effects and mods on or off, changes their settings (and puts them back if the change fails),
  frees memory, scans, cleans after asking you, and checks why the PC is slow.
- **It watches:** warns you when memory or the system drive is nearly full, the processor is too hot, a program
  stops responding or an important Windows service is down. It never closes or changes anything on its own.
- **It investigates:** *System Detective* explains slowness and says how sure it is; *Process Hunter* lets you point
  at any window and learn which program it is, who started it, whether it is signed and what it consumes.
- **It reads the screen when asked:** tells you the buttons and error messages of the window behind it, without
  screenshots and without reading what you typed.
- **It remembers only what you tell it**, never passwords or keys, and you can see, export or erase it.
- Optional extras: quiet hours, tone of voice, spoken-up suggestions, giving the program in front more of the
  processor, keeping Windhawk windows closed.
- Simple commands work offline. The online model is used only after you agree.

## Monitoring and hardware

![Monitor](docs/images/monitor.png)

- **System Monitor:** live values with history graphs.
- **Hardware Information:** a full inventory of your computer and its sensors, ready to copy or save as a report.
- **Network Monitor:** live speed, totals for the session, day and lifetime, Wi-Fi signal, and which program is
  using which port.
- **Fan Control:** makes the fans follow the temperature between a minimum and a maximum you set. Picks the best
  match among 243 notebook configurations (you confirm it), changes speed smoothly, takes over when the machine gets
  very hot, and hands control back to the BIOS with one button. Not every notebook allows control.
- **Alerts** for high temperature and usage that ignore momentary spikes.
- **Startup & Background:** starts with Windows, stays in the tray and keeps monitoring.

![Fan Control](docs/images/fan-control.png)

## Desktop Sidebar and Mini Monitor

![Sidebar](docs/images/sidebar.png)

- Your readings stay on the desktop even when AnkhCore is closed.
- Choose the sections, their order, the detail and the drawing style: indicators, gauges, numbers or graphs.
- Make it glass: set the bar's background and, separately, the opacity and colour of its cards.
- Put it on any screen and edge, on the desktop or on top, auto-hide it or let clicks pass through.
- Save whole looks as profiles. The Mini Monitor is a small floating version with its own look.

## Change how Windows looks

![Windows Studio](docs/images/windows-studio.png)

- **Themes:** dark glass Windows 11 themes, with the patch they need checked and repaired for you.
- **Icon themes:** change every Windows icon in seconds, without a restart and without modifying system files.
  17 themes: 3D Purple, Alienware Invader, Amy Dark, Big Sur (three), Candy, Coloration, HAL Green,
  HUD Machine Blue, macOS Elegance, Magnum Dark, Pear Blue Dark, Sweet, Tech, Tela Black and Windows 23.
  One button brings the Windows icons back.
- **Wallpapers** that change by themselves, and **cursor sets** with preview and restore.
- **PowerToys** switches, and After Dark packs for Windows 10.
- AnkhCore's own look: acrylic, frosted, wallpaper glass, solid or clear, with tint, blur, glow and motion.

![Start menu](docs/images/start-menu.jpg)

![File Explorer](docs/images/explorer-open.jpg)

![Quick settings](docs/images/quick-settings.jpg)

## Window animations: Anubis

Windows open, close, minimize, restore and switch with real effects:

- 20 numbered effects and 78 Reality Effects: Egyptian signatures, light, 3D, material, space, electric and mirror.
- A different effect every time if you like, or one chosen per program. A window can return with the mirror of the
  effect it left with.
- Works with modern apps too.

![Window effects](docs/images/effects-dissolve-flip-swirl.gif)

![Portal, ankh and rainbow border](docs/images/effects-portal-ankh-border.gif)

![Opening and closing windows](docs/images/window-open-close.gif)

![Minimize and restore](docs/images/app-minimize-restore.gif)

## Magic Mods: 29 extras for Windows

Switch each on or off and adjust it inside AnkhCore; conflicts between mods are pointed out.

| Area | What you get |
|---|---|
| Animations | Window animations, wobbly windows, smooth File Explorer pages, animated context menus, macOS-style taskbar dock, mouse trail |
| Glass and shape | Translucent windows, softer or stronger acrylic, corner radius, accent window borders |
| Start and notifications | Restyled Start menu, extra power buttons, restyled notification centre and quick settings |
| File Explorer | New styles, a new look for copy and delete progress, a better folder picker, tidier navigation tree and "Open with" menu |
| Taskbar | Custom clock, tray spacing or grid, coloured Start button, middle-click to close |
| Comfort | Dynamic Island for media and downloads, modern Alt+Tab, smoother window arranging, on-screen Caps Lock and copy tips, lock screen clock |
| Foundations | Icon replacement without touching system files, support for custom themes |

![Windhawk mods](docs/images/windhawk.png)

## Quick tools at your fingertips

- **Quick Orbit:** hold a mouse button or key and a wheel appears around the pointer: screenshots, copy and paste,
  window actions, Task Manager, calculator, emoji, AnkhCore pages and any program you add.
- **Clipboard History and Quick Bar** (Ctrl+Shift+Space): find what you copied earlier; stored encrypted.
- **Workspaces:** save the programs you are working in and reopen them together.
- **Context Profiles:** gaming, battery, focus and work setups that switch for you and never touch the fans.

## Tweaks

![Tweaks](docs/images/tweaks.png)

Speed up and quiet down Windows: performance, privacy and behaviour tweaks, optional services and startup programs.
Each one explains itself, shows its real state and can be undone.

## Care and repair

![Optimize & Repair](docs/images/optimize-repair.png)

- **System Care:** one scan finds junk, application caches, broken shortcuts and pending updates; you choose what goes.
- **Smart Cleaner:** separates what is safe to remove from what deserves a look and what is protected.
- **AutoCare:** cleans the safe kinds you allowed, on a schedule.
- **Registry Care:** clears leftovers of removed programs, with backups.
- **DeepScan and Health Report:** checks Windows files, disks, drivers, services, startup, security and speed, gives
  a score and shows what changed since last time.
- **Self Repair:** fixes confirmed problems and verifies the result.
- **Process Manager:** priority, processor cores, efficiency mode, pause and resume, automatic rules.
- **Windows Updates, Drivers, disk health, DISM, SFC, check disk, DNS and network tools.**
- **Storage Radar:** shows which folders grew and filled your drive.
- **Crash, boot and health-trend diagnostics.**

## File utilities

| Tool | What it does for you |
|---|---|
| File Architect | Sorts a messy folder into categories, with preview and undo |
| Bulk Renamer | Renames hundreds of files by rules, previewed first |
| Duplicate Finder | Finds identical files and moves the copies you choose to quarantine |
| Folder Compare | Shows differences between two folders and adds what is missing |
| Space Analyzer | Shows what takes up space |
| File Unlocker | Tells you which program is holding a file |
| Access Control | Gets you back into your own files |
| Image Converter | Converts pictures and strips private details |
| Metadata Inspector | Shows what a file reveals about you, including location |
| Archive Manager | Handles compressed files |

## Programs

![Apps Manager](docs/images/apps-manager.png)

- See all desktop and Store apps.
- Uninstall several in a row, then clean what they left behind, with undo.
- Update your programs all at once or one by one, with a recovery point first and a check afterwards; skip versions
  you do not want.

## Backup and recovery

![Recovery](docs/images/recovery.png)

- Move your AnkhCore settings and looks to another PC.
- Back up chosen programs with their data and restore them after a fresh Windows.
- Save the list of installed programs and get them back in one click.
- Restore points, and a history of every change with Undo.
- Activity log, error log, support bundle, and a watchdog that shows new startup entries.

## Safety and privacy

- It looks first and changes only what you choose. Anything that can be undone has an undo.
- Your documents, photos, passwords and browser sessions are never cleaned.
- It does not install Windows updates or restart your PC by itself.
- No telemetry and no location access. Nothing goes to an AI service without your consent.
- It checks this repository for new versions and asks you to update when one exists.

## Requirements

- Windows 10 (1607 or later) or Windows 11, 64-bit. Themes and several mods need Windows 11.
- Administrator rights for Setup, about 1.1 GB of disk space.
- Internet for updates, downloads and the online assistant.

## Support the project

- Patreon: https://www.patreon.com/As3aDelbahary
- PayPal: https://www.paypal.com/paypalme/as3adelbahary

## Links

- Project page: https://www.facebook.com/AnkhCore.Pts
- Developer (As3aD): https://www.facebook.com/As3aD.Elba7ary

## About this repository and license

This repository holds the documentation, the releases and an older snapshot of the source; the current installer
cannot be built from it. All rights reserved; the source is published for viewing only. What changed in each version
is in [CHANGELOG.md](CHANGELOG.md). Credits for third-party components are on the program's **About** page and in
[installer/THIRD-PARTY-NOTICES.txt](installer/THIRD-PARTY-NOTICES.txt).
