# Changelog

All notable changes to AnkhCore Control Center.

## 4.0.2.0 Beta

### Anubis AI
- Voice replies no longer stop mid-sentence: a reply trimmed for the card now closes with a short spoken line
  instead of just cutting off, and a reply containing "..." or an ellipsis character no longer makes the speech
  model trail off and stop generating audio partway through.
- In "Always" voice mode, Anubis now speaks proactive notifications too (a finished scan, a recovered
  temperature...), not only direct chat replies.
- Egyptian terms of address ("يا ريس", "يا هندسة", "يا نجم"...) are now picked contextually and never repeat from
  one reply to the next, instead of the same word every time.

### Windhawk
- New mod: Classic Context Menu, restores the full Windows right-click menu instead of the shortened Windows 11
  one. 31 mods in the package.

### Verification
- Installer sandbox test, loose and packed packages: 122/125 (3 known, pre-existing icon-asset gaps unrelated
  to this release: magnum/accessibilitycpl.dll, amy-dark/display.dll, and the cascading "sweet" theme check).
- Unit tests: 2761 passed.

## 4.0.1 Beta

- The first time the window opens, Anubis is asked what AnkhCore is and answers: in Egyptian Arabic when Windows or its regional format is Arabic, in English otherwise. Once only, built in; nothing is sent anywhere.
- Full Setup: the AnkhCore Windhawk mods are required and are put in again by every full setup; the tray-icon choice is removed (the setting is always applied).
- Published as `AnkhCore_Installer.exe` only (an in-program update: no components or mods). First installations use the 4.0.0 full package.

## 4.0.0 Beta

Changes since 3.2.0 Beta (the previous published release). Includes the work of 3.3 to 3.9, which were not published here.

### Anubis AI (new)
- An assistant with its own page, a Dashboard chat card, corner cards and a `Ctrl+K` entry, in Egyptian Arabic and English.
  The online model is asked for first; your own key is stored encrypted for the Windows account.
- Understands plain speech and slang; knows all 29 mods (read from their own source files) and every AnkhCore page.
- Works in the background: mods on and off, mod settings (read back and rolled back on failure), memory status and
  freeing, scan, clean (asks first), slow-PC check, screen read.
- Watch (memory, system drive, CPU temperature, hung programs, critical services), Process Hunter, System Detective,
  Screen Intelligence (UI Automation only, no screenshots, field text never read), Memory of what you tell it.
- One notification queue with priorities and quiet hours, three tones, thermal states with per-model limits, PC advisor.

### Dashboard and navigation
- Navigation circle with live readings (movable, resizable, configurable); Classic theme keeps the left menu.
- Free widget board: drag, resize, choose, add and remove cards; new card looks; System Care and memory freeing on the Dashboard.
- Work profiles; full page search in Arabic and English from `Ctrl+K`.

### Power tools
- Quick Orbit radial launcher (new actions, smarter paste and copy, theme colours), clipboard history, Quick Bar,
  context profiles, workspaces, storage radar, startup watchdog.
- Port Hunter and per-app connections, crash and boot detective, health trends, `.acpreset` bundles, smart rules,
  mod conflict detector, developer helpers.

### Look
- Glass cards with a gradient edge and a hover glow; card tint, card colour and 12/24-hour clock.
- Sidebar: Start-menu-style glass; its cards have their own opacity, tint and colour, with the presets "Glass sidebar"
  and "Solid cards".
- Windhawk page renamed **Magic Mods**, with simpler rows.

### Windhawk, themes and setup
- 29 mods, updated; Anubis - Windows Animations 6.0 (AnkhCore only).
- 17 icon themes. `alienware-eclipse` was withdrawn and Amy Dark's `explorer.exe` icons are now Magnum Dark's,
  because Windows Defender flagged the old files.
- The Anubis wallpapers are applied at the end of setup.

### Fans
- Optional read-only HWiNFO source, "Watch only" mode, smoother speed changes below 88 C, best-match configuration is
  chosen for you (nothing is applied until you press Apply).
- A maximum you set is lifted only after 97 C or more held for 20 seconds, and returns after 30 seconds below 82 C.
  Hand-back to the BIOS at critical heat or with no reading is unchanged. Not tested on every model.

### Fixed
- Setup could wipe saved settings (fan limits, automation and Dashboard choices) during an update.
- A failed fan-controller read is no longer shown as a made-up percentage.
- Removing or moving a Quick Orbit wheel item could close AnkhCore.
- "No release found" is no longer shown as an update failure.

### Verification
- Installer sandbox test 125/125 (plain and packed); unit tests 2722 passed.
- UI self-test: 545 passed, 0 failed, 17 on-screen checks (contrast and blur) skipped.
- Not code-signed. Not tested on every Windows version or hardware.

## 3.2.0 Beta

Changes since 3.1.0 Beta.

### Flexibility
- Apps Manager > Uninstall: "Uninstall selected" is now a sticky bar at the bottom of the window, shown once
  something is ticked, instead of sitting at the end of a possibly long app list.
- Windhawk, a mod's settings: Save / Reset to Default / Back to Windhawk are now one sticky bar at the bottom,
  instead of two separate copies at the top and the bottom of the settings list. Saving or closing now returns to
  the same spot in the mod list, instead of always jumping back to the top.
- Installer, Options page: ticking "After Dark" no longer changes the page's height (its three sub-options are
  always shown, dimmed while it is off), which used to throw the scroll position to the end of the page.
- Undo for "look" changes: switching the theme, restoring default appearance, or applying a Sidebar look now shows
  a floating Undo button (stays up until used or dismissed) that puts the whole look back exactly as it was.

### Mandatory update check
- AnkhCore now checks github.com/ankhcore/AnkhCore automatically (shortly after it starts, then about once an
  hour), not only when you press Check. If a newer release is found, every page is replaced by one "update
  required" screen until you update; background monitoring (sensors, fan safety) keeps running regardless.
  Nothing is downloaded or installed without your confirmation, same as before.

### Windhawk
- Every mod re-synced from the installed Windhawk (not just Anubis): 29 mods again, with current settings.
- `taskbar-dock-animation` was replaced by `taskbar-dock-animation-plus`, an independent fork by incconutwo
  (adds support for every taskbar position and fixes for multiple monitors).
- Anubis - Windows Animations 5.5: Tesla Arc Collapse, Cyber Plasma Cage, EMP Shockwave and Ankh High Voltage now
  carve/hollow the window along the lightning instead of only overlaying it, with thinner, sharper arcs.
- Fixed: Wobbly Windows was filed under "System & Interface" in the Windhawk page instead of "Effects".

## 3.1.0 Beta

Changes since 3.0.4 Beta. Includes the 3.0.5 interface work.

### New interface and themes
- Seven themes that change the layout, not only the colours: Anubis HUD, Aether Glass, Versa Glass, Executive
  Dark, Futuristic Sci-Fi, Neutral Windows Glass and Classic.
- Dashboard monitor customizer: 12 monitors, 6 drawing styles, 3 card shapes, 3 to 6 columns.
- Command palette (Ctrl+K) to jump to any page, theme or quick action.
- Live acrylic on Windows 11 and moving reflections on the navigation bars.

### Utilities (new, under Optimize & Repair > Utilities)
- File Architect, Bulk Renamer, Duplicate Finder, Folder Compare, Space Analyzer.
- File Unlocker, Access Control.
- Image Converter, Metadata Inspector, Archive Manager (with 7-Zip, now part of the installer).
- Changes ask first. File moves are written to a journal and can be undone. Duplicates are never deleted: they
  go to a quarantine.

### System Care (new tools)
- DeepScan: read-only health checks. A check that cannot run is shown as "not checked".
- Health Report: score, what changed since the previous scan, HTML and text export.
- Self Repair: confirms the problem, protects what it can, then checks the result.
- Smart Cleaner: safe, review and protected items. Review items are never ticked for you.
- Registry Care: only leftovers of removed programs, with a verified backup and restore.
- AutoCare: scheduled safe cleaning through a Windows task. Off until you turn it on.

### Fan control
- A maximum speed beside the minimum, to stop short Turbo spikes from making the fans loud. The maximum is
  lifted after 90 degC for 20 seconds and returns only after 30 seconds below 82 degC.

### Fixes
- Software Backup now works with Arabic and other non-English file names. Backups made by 3.0.4 can still be
  restored.
- Drivers page: signed drivers are no longer shown as unsigned.

### Windhawk
- 29 mods in the package (23 before). New: Wobbly Windows, Lock Screen Clock Styler, File Explorer Content
  Animation, Modernize Folder Picker Dialog, Open With without the Microsoft Store item, Windows 11 Accent
  Window Border.

### Installer
- The installer has the look of Aether Glass.
- A short opening before Setup: two AnkhCore pictures joined by a glitch, then a glitch into the Setup window.
  A click or a key skips it. It is not shown when Windows animations are off.
- The mod count on the Options page is read from the package.

### Anubis - Windows Animations 5.4
- The lightning of the electric (VOLT) effects is much lighter to compute, so these effects run smoother.
- Cyber Plasma Cage is new: crackling neon arcs wrap the outside border of the window.
- EMP Shockwave has a jagged lightning ring with spokes; Ankh High Voltage draws sharp lightning along the Ankh
  shape.

## 3.0.4 Beta

- Maintenance and stability release.
