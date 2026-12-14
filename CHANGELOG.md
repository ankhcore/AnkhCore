# Changelog

All notable changes to AnkhCore Control Center.

## AnkhCore 4.5.0.6 Beta

127 changes since 4.3.7.9, in one Beta. Items marked as not yet seen live are tested by code and builds only.

### Stability (new mod guard)
- A mod that keeps crashing Explorer or the window manager is switched off by itself, with the reason and the way back.
- The last working set of mods is saved before every change; restore it from Ptah Mods or from `--recovery`.
- After a new Windows build, mods pause until you turn them back on.
- Each Explorer mod shows whether it is really loaded; known mod conflicts are pointed out.
- An icon theme that leaves Explorer unstable is rolled back to the Windows icons.
- A damaged settings file is completed from the last good copy.
- A crash leaves a local note and dump, and is mentioned once at the next start. Nothing is sent.
- Release gate for idle CPU and memory budgets.
- *The guard has not yet been exercised by a real mod crash or a real Windows feature update.*

### Anubis
- Much better Egyptian Arabic (200 test phrases with typos), follow-ups such as "close it", choices instead of guesses.
- Says what an action will change before doing it, then offers to undo it.
- Step-by-step help for sound, network, slowness, heat and disk space; a local weekly health summary.
- "Why was the PC slow?" from a short local performance history.
- New glass notification bar: three transparency levels, three sizes, drag and pin, grouping, history, "stop reminding me", meeting mode.
- Smoother character animation and clearer state icons.

### Control center
- Change timeline with result and Undo, saved snapshots, before/after comparison.
- Component health, file check, repair preview, targeted reset, per-component usage, privacy page, sanitized support report.
- Setting search with synonyms, favorites, shortcuts, "What is running", effect preview, section restore, restart indicator.
- Start by goal, release tour, "What's new" card, cancel for cleanup tasks, lower background drawing.
- Arabic and right-to-left fixes, keyboard and screen-reader support, no clipped buttons from 100% to 200% scaling.

### Modes, themes and mods
- Profiles for gaming, creation, streaming, cinema, battery, silent and your own, with a before/after comparison and scheduled scans.
- Eight themes (Ankh Original, Pharaoh Gold, Nile Glass, Obsidian, Horus, Cyber Egypt, Pure Windows, Performance), theme import and export.
- Settling snow on the Dashboard buttons, and a more see-through Anubis popup.
- Frost is now on by default in winter.
- Installer: one press installs with the recommended settings, and it says in plain steps what will happen.
- Installer: a check list of the steps while it installs.
- Installer: leftovers of older versions are cleared in every install mode; personal files stay.
- Anubis: while a key or the browser link is missing, his button shows the steps and the buttons for them.
- Safe mod packs (Calm, Egyptian, Performance), Arabic mod descriptions, "stop all", icon theme preview.

### Setup and updates
- The update is shown before it downloads; low space and locked files are found first; an interrupted update resumes.
- Multi-component update with rollback, migration that can resume, rebuildable package.
- The mod engine's "mod tasks in progress" window is no longer shown during setup.

### Components and browser extension
- PowerToys 0.102.3290.
- Thoth: the edge light now draws around Facebook cards even without a background picture.


Versions 4.0.3 to 4.3.7.9 are described in their release notes; this file continues from here.

## AnkhCore 4.0.2.0 Beta

> **Status.** AnkhCore is now **feature-complete**. It keeps the Beta label only because we are waiting for reports from real users on real PCs before calling a release Stable. The **Anubis-ai assistant is still under development**: it works today, but its understanding, voice and microphone input are still growing.

**This release is the difference between 4.0.2.0 and the last published release, 3.2.0.** Versions 3.3 to 4.0.1.3 were never published on their own, so everything they added is listed here.

### New: the Anubis-ai service
- An assistant with its own page, a Dashboard chat card, small corner cards and a `Ctrl+K` entry, in Egyptian Arabic, Arabic and English. It understands plain speech and slang, and knows every AnkhCore page and all the mods (read from their own source files).
- **`Ctrl+Alt+A` summons Anubis from anywhere**, without opening AnkhCore: a reply box, command history, mute, copy and "open in AnkhCore".
- **Microphone:** hold `Ctrl+Alt+A` (or press the microphone button), speak, let go. The recording is held in memory only, sent once to become text, and never saved. A command that would change something is put in the reply box to be read first.
- **Spoken replies** in Egyptian Arabic (Off / Quick-Summon / Always), using your own Gemini key. Lists, paths and links are shown, not read. `Esc` or mute stops the voice at once. In "Always" mode he also speaks proactive notices (a finished scan, a recovered temperature...).
- **Works in the background:** mods on and off, mod and app settings (read back and rolled back on failure, with Undo), memory status and freeing, scan, clean (asks first), slow-PC check, screen read. Say "close / minimize / maximize / restore it" or name a program (closing is asked first and only asks the window to close), "why is it slow?", "what is eating the RAM?", "undo", "again".
- **Watches:** memory, system drive, CPU temperature, hung programs, critical services; Process Hunter, System Detective, Screen Intelligence (UI Automation only, no screenshots, field text never read); one notification queue with priorities and quiet hours.
- **Nothing is sent until you opt in.** Online use is optional; your own key is stored encrypted for the Windows account; offline, a local command parser still works. Anubis acts only through the same actions the interface offers.
- Voice replies no longer stop mid-sentence, and Egyptian terms of address are chosen by context and never repeat from one reply to the next.

### Updates and installer
- **One-press updates:** the update downloads (size, speed, resume), installs, closes AnkhCore and reopens it. No Next buttons and no Windows restart.
- Every update must be signed with the developer's key and match GitHub's SHA-256; an unsigned or altered release is ignored. If the new version crashes while starting, the previous one is put back.
- Installing waits while a full-screen game or presentation is in front. Setup keeps your settings, including fan limits, automation and Dashboard choices.

### Dashboard, navigation and look
- Navigation circle with live readings (movable, resizable, configurable); free widget board with drag, resize, add and remove; Work profiles; full-page search from `Ctrl+K`.
- Glass cards with a gradient edge and hover glow; card tint and colour; 12/24-hour clock; Sidebar in Start-menu-style glass with its own card opacity and presets; Windhawk page renamed **Magic Mods**.

### Power tools
- Quick Orbit radial launcher (new actions, smarter paste and copy, theme colours), clipboard history, Quick Bar, context profiles, workspaces, storage radar, startup watchdog, Port Hunter and per-app connections, crash and boot detective, health trends, `.acpreset` bundles, smart rules, mod conflict detector.

### Windhawk mods and icons
- **31 mods.** New in this release: **Explorer Context Menu Classic** (the full right-click menu, no "Show more options") and **Explorer Reveal Glow**. Dynamic Island backdrop and Anubis capture fixes.
- Anubis - Windows Animations 6.0 (AnkhCore only); 17 icon themes (`alienware-eclipse` withdrawn, Amy Dark's `explorer.exe` icons are Magnum Dark's, because Windows Defender flagged the old files).

### Fans
- Optional read-only HWiNFO source, "Watch only" mode, smoother changes, best-match configuration chosen for you (nothing is applied until you press Apply). Not tested on every model.

### Fixed
- Setup could wipe saved settings during an update; a failed fan read was shown as a made-up percentage; removing or moving a Quick Orbit item could close AnkhCore; "No release found" was shown as an update failure; a confirmation could be drawn inside a minimised window; calling Anubis dropped waiting warning cards.

### Verification
- Installer sandbox test, loose and packed packages: 122/125 (3 known, pre-existing icon-asset gaps: magnum/accessibilitycpl.dll, amy-dark/display.dll, and the cascading "sweet" theme check).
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
