# Changelog

All notable changes to AnkhCore Control Center.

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
