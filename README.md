# AnkhCore Control Center 4.0 Beta

**One glass control center for Windows 10 and 11:** monitoring, maintenance, customization, an AI assistant that
speaks Egyptian Arabic and English, window animations, icon themes and recovery. Native C++ (Win32, Direct2D), 64-bit.

![AnkhCore tour](docs/images/tour.gif)

### [Download AnkhCore 4.0 Beta](https://github.com/ankhcore/AnkhCore/releases/tag/v4.0.0)

> **Beta.** The installer is **not code-signed**, so Windows may warn before running it. Some features depend on your
> Windows version, hardware and third-party components. The screenshots and recordings on this page come from earlier
> versions; 4.0 looks different in places.

## Install

1. Download **`AnkhCore_4.0.0_Beta_Release.zip`** from the release page.
2. Extract the **whole** zip. The `.ankhcore` files must stay beside the installer.
3. Run `AnkhCore_Installer.exe` as administrator. It never restarts Windows by itself.

The single `AnkhCore_Installer.exe` on the release page is for the **in-app update**: it renews the program only.
It is not a first install.

## What's inside

### Anubis AI
- Understands plain speech, including Egyptian slang, and knows the bundled Windhawk mods and AnkhCore's pages.
- Acts without opening pages: switches mods on and off, changes a mod setting (read back, rolled back if it fails),
  checks and frees memory, scans, and cleans after asking.
- **Watch, System Detective, Process Hunter and Screen Intelligence:** warns about trouble, explains why the PC is slow
  with its evidence, shows who is behind a window, and reads the controls of the window behind AnkhCore (never the text
  inside a field, no screenshots).
- Memory only of what you tell it, quiet hours, three tones, thermal warnings that never touch the fans.
- The online model is used only after you agree.

### Monitoring and hardware
- Live CPU, graphics, memory, storage, network and fan readings; hardware inventory and reports.
- **Fan control** with 243 built-in notebook configurations. You confirm the one for your model; "Return to automatic"
  hands control back to the BIOS. Not every notebook exposes its fans.
- **Glass desktop Sidebar** and Mini-Monitor, with the opacity, tint and colour of the Sidebar and of its cards in your hands.

### Dashboard and navigation
- A free widget board, a navigation circle with live readings, `Ctrl+K` search over every page (Arabic and English),
  and **Quick Orbit**, a radial launcher on a mouse button or key.
- Classic and glass themes.

### Look of Windows
- **Anubis - Windows Animations:** AnkhCore's own Windhawk mod for minimize, restore, open, close and Alt+Tab.
  It is a derivative of *Windows Animations* by ReDrag (MIT).
- **Magic Mods:** 29 Windhawk mods managed from inside AnkhCore.
- **17 icon themes**, switched without restarting and without patching system files (Icon Resource Redirect by m417z).
- Themes, wallpapers, cursors, PowerToys controls, After Dark for Windows 10.

### Care, apps and recovery
- Read-only smart scan before anything is cleaned; 29 reversible tweaks; process manager; disk health; repair tools.
- Port Hunter, crash and boot detective, health trends, mod conflict detector.
- App updates and uninstall manager; software backup and restore; `.acbackup` settings archives; `.acpreset` look
  bundles; recovery points and a history with Undo.

![Start menu](docs/images/start-menu.jpg)

![Window effects](docs/images/effects-dissolve-flip-swirl.gif)

![Opening and closing windows](docs/images/window-open-close.gif)

<details>
<summary>More screenshots (earlier versions)</summary>

![Dashboard](docs/images/dashboard.png)
![Sidebar](docs/images/sidebar.png)
![Fan Control](docs/images/fan-control.png)
![Windows Studio](docs/images/windows-studio.png)
![Windhawk](docs/images/windhawk.png)
![Optimize and Repair](docs/images/optimize-repair.png)
![Apps Manager](docs/images/apps-manager.png)
![Recovery](docs/images/recovery.png)
![Portal, ankh and rainbow border](docs/images/effects-portal-ankh-border.gif)
![Minimize and restore](docs/images/app-minimize-restore.gif)

</details>

## Safety and privacy

- It reads first and changes only what you choose; reversible changes have an undo or a recovery point.
- No registry cleaning. Documents, photos, passwords and browser sessions are never touched.
- No automatic Windows Update installation or restart. No telemetry, no location access.
- AnkhCore checks this repository for new versions and requires an update when one exists.
- No Windows Defender exclusions are added. If your antivirus flags a file, please report it.

## Requirements

- 64-bit Windows 10 (1607 or later) or Windows 11. Theme application is Windows 11 only.
- Administrator rights for Setup, about 1.1 GB of disk space.
- Internet access for updates, the online assistant and downloads.

## About this repository

It holds documentation, releases and an **older snapshot** of the application source. The current source, the mods,
themes, artwork and bundled tools are not here, so the 4.0 installer cannot be built from this repository.
See [CHANGELOG.md](CHANGELOG.md) for what changed and [docs/FEATURES.md](docs/FEATURES.md) for an older reference.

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
- **m417z** and the **Windhawk** team (Ramen Software) for Windhawk, *Resource Redirect* and the community mods.
- **namazso** for **PawnIO**, its hardware modules and **SecureUxTheme**.
- **The LibreHardwareMonitor contributors**, **Florian K. (Blacktempel)** and **James F. Bellinger** (HidSharp).
- **The NoteBook FanControl (NBFC) authors and contributors** for the notebook fan configurations.
- **The theme, cursor and icon-pack creators:** niivu, Mr GRiM, Moonnique, Dark Knight, Mr Blade, Razorsedge and
  everyone behind BIB, HUD Evolution, Tech Icons, Magnum Dark, Sweet Paranoia and Big Sur 2.

Every component stays under its own licence.
