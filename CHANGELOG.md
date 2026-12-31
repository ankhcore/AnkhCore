# Changelog

All notable changes to AnkhCore Control Center.

## AnkhCore 5.0.9.0 Beta

**بالعربي باختصار:** أكبر تحديث لعنخ كور لحد دلوقتي. مدير مهام خاص (عنخ تاسك)، واستوديو بتاح لشكل ويندوز كله، وتطبيق للموبايل، وشريط جانبي جديد ببرنامج لوحده، وصياد بيقرا رسايل الأخطاء والأكواد، وأدوات موبايل أكتر، ونور وطقس متحركين، وتحديث آمن بيرجّع القديم لو الجديد ماشتغلش، وداشبورد أسرع وأهدى.

### New: the desktop
- AnkhTask (Ctrl+Alt+S): a task manager of its own. Programs and their child processes, performance, network and ports, which program is holding a file, and Flight Recorder, which shows what the PC was doing before you looked.
- Ptah Studio: taskbar, Start, File Explorer, glass and motion in one place, with mood packs and looks you can save. Nothing changes until you press Apply, and there is an Undo.
- One screen for every mod, with plain names, simple and advanced settings, and a program can be left out of Ptah's effects.
- Sidebar 2.1: a program of its own beside your windows. Six cards with 25 styles, shapes, colours, two-in-one cards, a right-click menu, fans by name with moving blades, and it stays live after AnkhCore's window is closed.
- Light & Motion: one pulse of light through the background with twelve looks and Random, speed and strength, and weather over it: snow in two styles, sand (Khamsin), rain and summer. The weather can follow your city.
- Liquid Glass: one glass in every AnkhCore window, theme packs, mixes of up to three, your own colour and flowing RGB.
- The living circle: the PC's health from its own readings, with Anubis inside it while he works.
- Personalization gathers everything about the look in one page. The main window has seven sections with fewer nested tabs.
- Game, Work, Quiet and Balanced profiles, calmer effects while gaming, and settings for several screens.
- Command Center (Ctrl+Alt+Z), and one place for all the shortcuts around Ctrl+Alt.

### New: Hunter and Anubis
- Hunter (Ctrl+Alt+X) is in the middle of Quick Orbit. Point at a window and pass the same program to AnkhTask or Anubis.
- Hunter reads the error a window shows and gathers it in one card. Searching GitHub or the web happens only when you press.
- Ankh Lens: read a QR code or barcode from the screen and send the result to your phone, or from the phone to the PC.
- "What is this?" (Ctrl+Alt+G) explains the thing under the mouse.
- Anubis looks at evidence before he answers, remembers the last subject and target, keeps his chat after closing, and understands more Egyptian Arabic. Optional live Google search shows its sources.
- Mission Mode: longer jobs in steps you approve, with checkpoints.
- Anubis's notice is real glass that you can drag and resize, and "be quiet" stops only the voice.
- A morning brief and the last hour of the PC.

### New: the phone
- AnkhCore Remote for Android (0.5.5, trial): the PC's readings on the phone, questions to Anubis, a quick scan and locking the PC. Pairing is by a QR code on your own network. Sensitive commands need a PIN or an approval at the PC.
- See the PC's screen on the paired phone, to look only, with a strip on the PC that stops it at one press. Viewing by PIN is off until you allow it.
- Mobile Tools rearranged: one phone bar, clear sections, and a transfer in three steps.
- Phone drivers: find, back up, clean and restore them. Nothing is ticked until you tick it.
- WhatsApp and WhatsApp Business folders, media, apps, contacts and messages between phones, depending on what the phone allows.
- Wireless debugging, and the phone's screen on the PC through scrcpy.

### New: safety and updates
- Safe update: a full copy is kept before every update. If the new version does not start, the old one comes back, and you can go back yourself.
- Safe Mode after repeated crashes, a check at start, and Repair Installation.
- Setup brings the mods up to date on a PC that already has them.

### Improved
- The Dashboard with snow is drawn in about 7-10 ms instead of 26-29 ms, measured on the developer's PC.
- A calmer look: one card leads, the others keep a quiet edge, and the background drawing dims behind text.
- Dialogs open from the place you clicked. Circles and the Sidebar no longer over-bounce.
- Less memory held while minimised, and the Sidebar gives its memory back.
- Fan page in Arabic, a warning when a fan has stopped, and a 40% minimum.
- The Mini Monitor has a right-click menu.
- Thoth: the WhatsApp dark theme and the Facebook text follow your theme.
- PowerToys 0.103 as the optional component.

### Fixed
- Anubis's first spoken sentence could be skipped when Windows was slow to start the sound.
- The light on the cards got stuck or flickered after the mouse left, and the snow disappeared while buttons moved under the mouse.
- The program redrew itself when nothing had changed.
- A lost mouse release held the next slider.
- "Freed memory" now says memory in use before and after.
- The Sidebar slides in the same time when the PC is busy, and moves with the hand from any card.
- The Windows permission settings button opens again.
- The Health Center no longer holds the window while it reads.

### Known limits
- This is a Beta. AnkhCore Remote is a trial app, and the phone tools depend on the phone, its Android version and its maker.
- The full-device Arabization pack is not included in this version.
- Fan control and some sensors depend on the PC.

*Built and tested on an isolated test build and a test installer before release.*

## AnkhCore 4.8.0.0 Beta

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

## AnkhCore 4.7.2.4 Beta

### New
- Anubis: remote replies and a remote screenshot action, understanding of spoken folder/place names and file paths, a rewritten chat text box with a real caret, text selection, mouse drag-select and keyboard shortcuts.
- Anubis: a pooled free-provider cloud router (daily quota, no key needed) alongside your own API keys, a learning library that improved replies get added to and that is now read back into live chat for style, better-formatted replies, a non-repeating identity/personality engine, and smoother voice pacing.
- A first-run Setup Wizard with a pre-recorded Egyptian-Arabic Anubis narration, walking through the app and the Thoth browser extension.
- Process Manager, Recovery History and Software Restore redesigned as full-width cards with glass popups.
- The remaining Utilities pages are now fully in Arabic or English, matching the rest of the app.

### Fixed
- Anubis could fail to find a folder by its Arabic name when it sounded like, but did not share letters with, the real (often Latin) folder name - for example "جيمي" for "Gemini".
- Saying "نسخة احتياطية" (backup) was sometimes understood as a plain file copy, because it shares a root letter sequence with "نسخ" (copy); backup requests now always reach the real backup action.

*Built and sandbox-tested (isolated test build and test installer) before release.*

## AnkhCore 4.7.0.7 Beta

### New
- 13 more of the 100 new engines wired into real buttons: 11 into Optimize & Repair's Tools and Repair rows, 2 placed in their own correct pages instead of a generic list.
- Utilities: two new pages, Folder Icon Badge and Per-App High DPI.
- Anubis: 3 more chat verbs — classify what is on the clipboard, snap a window to a screen half/corner, and tune a Windhawk mod's setting by saying it.
- Optional UI click and toast sounds (Settings, Essentials; off by default).
- Sidebar: it can now slide away by itself while a game or app is fullscreen, on top of the existing pointer-based auto-hide (Sidebar: Behavior, Advanced).
- Sidebar: Temperature can follow the clock (warm in the evening/night, neutral in the day) and Accent can follow the screen's own average colour, as alternatives to a fixed colour (Sidebar: Appearance, Colours).

*Built and sandbox-tested (isolated test build and test installer) before release.*

## AnkhCore 4.7.0.0 Beta

### New
- 100 new engines added under the hood: visuals and quality-of-life (circadian tint, ambient glow, click ripple, scroll physics, and more), Anubis power tools (ETA watcher, OCR screenshot index, media converter, smart file diff, voice macros, an Archive Password Recovery page, and more), security and system-repair tools (DLL injection radar, firewall blocker, AES-256 vault, DISM/SFC runner, Winsock/DNS reset, boot profiler, and more), and hardware tuning (per-app power plans, fan curve, battery health, NIC settings, and more).
- Anubis: 25 further engines for natural multi-step commands, follow-up suggestion chips, an Undo for its last action, file search by name, and finding a spoken folder chain (e.g. a drive letter, then a folder name said in Arabic) even when the names do not match exactly.
- Anubis: a User Gender setting (Settings, Anubis AI) so replies use the right Arabic grammar.
- Anubis: a continuous hands-free mic that listens, sends after a second of silence, and restarts by itself; a button to copy the browser extension's path and reopen chrome://extensions.
- A fresh install now applies the agreed default theme (Neutral Windows Glass) instead of leaving it to chance; an existing installation's theme choice is never touched.
- A compatibility guard: the Start Menu styler mod only turns on for Windows 11 25H2/26H2 (it fails to open on 23H2/24H2); on Windows 10, neither it nor the notification-centre styler, nor any mod that only works through Windows-11-specific options, can be turned on.

### Fixed
- Ptah mods could fail to inject with "windhawk-mod.exe is not excluded" on a PC that never ran the real Windhawk before. AnkhCore now seeds the missing mod-runtime shim files itself before installing mods.
- The website's Quick Install "Copy" button did nothing: a leftover script was waiting for a collapsible box that no longer exists on the page, so the click handler never attached.

*Built and sandbox-tested (isolated test build and test installer, 122+ checks) before release.*

## AnkhCore 4.6.7.11 Beta

### New
- Anubis, the assistant: a large internal rework of how it understands and replies.
- Sidebar: a small snow/frost effect builds up on the sidebar roof over time and melts, and reacts to the mouse.
- Anubis windows: glass panels, popup and window polish.
- A few new actions under the hood for Anubis to use.

*Built and sandbox-tested (isolated test build and test installer) before release.*

## AnkhCore 4.6.7.7

This is the first full release (not a Beta). If you want to try changes early, you can turn on Beta updates in Settings, Updates.

### New
- Accounts: sign in at ankhcore.app, press "Generate Link Code", and paste the code in the "Log in" button at the top of AnkhCore. The button then shows your name and plan.
- Every new PC gets all the paid features free for 30 days (Anubis Cloud is not part of the trial). It counts once per PC, not per Windows install or per account.
- Paid features: App backup, Auto Installer, CPU heat guard, the browser extension features (Facebook theme, hiding, WhatsApp privacy; linking Anubis stays free), and your own name and picture for Anubis.
- Winter frost now sits on the cards of every page, not only the Dashboard.
- The browser extension guide shows the steps in Arabic or English and checks that the link worked.
- The "Last update / Live" sensor mark moved to the bottom-left of the Dashboard, which leaves room for the account button.

*Built and checked by code and on pictures of the test build. The 30-day trial and the plan button were not yet seen on a PC that installed this version.*

## AnkhCore 4.6.1.5 Beta

Changes since 4.6.1.3. Built and tested by code, and the slider and the button were checked on pictures of the test build. The new version of the glow mod has not yet been tried on a running system.

### New
- Window darkness: a slider in Settings, Appearance (also in the lamp's right-click menu) darkens the window. It is separate from the blur, the tint and the background picture, and is off by default.
- Reveal glow mod: the "AnkhCore only" button on its row in Ptah Mods keeps the light on AnkhCore and removes it from Windows. "Windows too" brings it back.

## AnkhCore 4.6.1.3 Beta

Changes since 4.6.0.8. Built and tested by code, and the extension files were written into an empty folder. Not yet tried on a second PC.

### Fixed
- The Thoth browser extension installs again. Its files could not be written because of the new icons, so Install did nothing and Load unpacked reported an error.
- After adding an API key, Anubis asks to allow online answers if they are not on yet. Without that the key was saved but the voice kept asking for one.

### Anubis
- Settings is also beside the chat buttons.
- The key rows follow your choice: Gemini, Groq, or both on Automatic.
- With the program in English, these settings show English text.

## AnkhCore 4.6.0.8 Beta

Changes since 4.6.0.7. Built and tested by code; replies were spoken through the shared server from one PC. Not yet tried: sharing between two devices.

### Anubis settings
- The Voice tab shows the Google Gemini keys row again beside the voice choice, so keys for Shared keys can be added there.

## AnkhCore 4.6.0.7 Beta

Changes since 4.5.9.9. Built and tested by code; the server was checked with a fake key only. Not yet tried: sharing with a real key, and hearing a reply spoken through the server. Sharing a key is not something Google's terms provide for, and Google may limit or close the account it belongs to: use a free key on an account without billing.

### Shared keys (opt-in)
- A **Shared keys** switch in Anubis settings: people who switch it on use each other's Gemini voice allowance through the Anubis server. It is off until you switch it on and accept what it does.
- A shared key is checked with Google first, works from one device only, and is removed when you switch off.
- The settings row counts the keys connected, and the connections drawing has a road for them.

### Anubis
- The connections drawing is in English.
- An apology is read by meaning: a refusal, a question or a quoted apology no longer counts.
- After an insult he offers apology buttons, and you can always write your own.

## AnkhCore 4.5.9.9 Beta

Changes since 4.5.8.2. Built and tested by code; the card, the connections window and the snow were checked on a test build picture. Not yet tried on a real PC: the fan and heat guard commands, the voice with several keys, a recorded message, the Jelly shape from the new package, the moving voice bar, the snow falling under the pointer, and the look picture and share code.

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

## AnkhCore 4.5.8.2 Beta

Changes since 4.5.0.8. Built and tested by code; not installed and not all seen on screen.

### Anubis
- Anubis 2 works as a team and says who is answering. New colleague: **Seshat**, the AI inside Edge; Bastet is Chrome's.
- A connections drawing on the Anubis page (Chrome to Bastet, Edge to Seshat, your keys, the proxy) and a mark for each on the top button.
- All online roads and the browser model are asked at once; the first good answer wins.
- "Set up AI in Edge": one button. The browser downloads its model and is woken with no window.
- Invisible characters in browser answers are removed.
- Witty is the default tone.
- Anubis says who has joined him: Bastet, Seshat, and when your API key is linked for spoken replies.
- **Three faces** (Gamer, Customization, Work) in the looks page: each arranges the Dashboard and wears its look, after you agree.
- A short vague complaint gets choices; cleaning temporary files says it cannot be undone; a cancelled request never reports success.
- The self-check now reports sensors, the mod engine and the knowledge pack. Keys and tokens are blanked in the action history.

### Browser extension
- New blue ankh icon for Thoth.

### Mods
- Readable Office 1.2: light or enhanced dark page, Office and classic accounting programs found by themselves *(not yet tried on a real accounting program)*.
- Task Manager responds to the mouse again under the system apps glass.

## AnkhCore 4.5.0.8 Beta

Changes since 4.3.7.9. Items marked as not yet seen live are tested by code and builds only.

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
- The taskbar Dock no longer stops after a click (it moved once and then stayed still until the mod was reloaded). Mod 2.0.5.
- After an in-app update, Anubis no longer reports mods as missing when they are installed under their new names; a full uninstall removes them too.
- Safe mod packs (Calm, Egyptian, Performance), Arabic mod descriptions, "stop all", icon theme preview.

### Setup and updates
- The update is shown before it downloads; low space and locked files are found first; an interrupted update resumes.
- Multi-component update with rollback, migration that can resume, rebuildable package.
- The mod engine's "mod tasks in progress" window is no longer shown during setup.

### Components and browser extension
- PowerToys 0.102.3290.
- Thoth: the edge light now draws around Facebook cards even without a background picture.

## AnkhCore 4.3.7.9 Beta

This is a Beta with many first editions of new features. Please report what does not work.

### Start and settings
1. A three-step welcome guide: language, dashboard and motion (reopen it in Settings > Essentials).
2. A short tour of what is new, in Settings > Updates.
3. Choose Simple or Full dashboard. Simple warns about high memory and a nearly full drive.
4. Try a layout for 30 seconds, then keep it or go back.
5. Recovery mode: `AnkhCore.exe --recovery` resets the look after a backup.
6. Choose Stable only, or Stable and Beta updates.
7. More of the app in Arabic, with mirrored buttons (not complete yet).

### Looks and profiles
8. Eight ready looks: Ankh Original, Pharaoh Gold, Nile Glass, Obsidian, Horus, Cyber Egypt, Pure Windows, Performance.
9. Save your look to a file and import it.
10. Look history in Activity: compare and restore an earlier look.
11. Profiles for gaming, battery, creative work, streaming, cinema, silence and your own, with a daily schedule.
12. Command search keeps pinned and recent commands.

### Thoth (browser extension)
13. Put a tab to sleep, or let idle tabs sleep after a time you choose.
14. Find duplicate tabs.
15. Save tab sessions on your PC and open them again.
16. The edge light sits on its box, and the WhatsApp info page is solid.

### Fixes
17. Explorer opens with its animation when you double-click on the desktop.
18. No stray light lines in Explorer.
19. Full-screen detection no longer treats the plain desktop as a game.
20. A new install starts with Windows.
21. The dashboard centre circle returns after an upgrade.
22. Ptah Mods icons stay inside their card.
23. The Dynamic Island takes the top back from the taskbar, and retries its blur after start.
24. A dock animation fault is fixed.
25. New hieroglyph rain animation in Anubis Window Animations.
26. The "Anubis watch" card is now **Eye of Horus**.
27. Safer moving of your mod settings during setup.
28. Anubis no longer warns that a mod's own process (`windhawk-mod.exe`) stopped responding.

## AnkhCore 4.3.0.7 Beta

58 improvements since 4.2.4.9.

### Anubis answers at once, from your PC
1. Processor load and temperature.
2. Graphics load and temperature.
3. Memory in use.
4. Free space on the Windows drive.
5. How long the PC has been on.
6. Sums, percentages and brackets, in Arabic or English digits.
7. "What can you do?"

### Anubis in the chat
8. "اسكت" / "quiet" stops him.
9. "قول تاني" / "say again".
10. "انسخ" / "copy".
11. "اختصر" / "shorter".
12. "ترجم" / "translate".
13. Up arrow brings back your last message.
14. Esc stops speaking or thinking.
15. Ctrl+L starts a new chat.
16. The time under every reply.
17. The characters left, near the limit.
18. Seconds counted while he thinks.
19. A Retry button.
20. Press your own message to change it and send again.

### Faster and smoother
21. With your own key the online service is asked first.
22. The quick text model leads.
23. The voice models that answer in seconds lead.
24. Five round buttons on the chat card: open, settings, voice on, voice off, play.
25. Each of them is explained on the Scan circle.
26. The dashboard badge is gone.
27. A ring of light leaves the Scan circle when AnkhCore comes to the front.
28. Cheaper glow drawing.
29. Text layouts are kept, so a frame takes less than half the time.
30. Fast animations follow the screen's refresh (about 60 frames a second).
31. A new install starts with Anubis witty.
32. A new install starts with him always speaking, in Gemini's voice.
33. The glass terminal switch moved to the Ptah Mods page.
34. The "disk space low" alert shows % instead of °C.

### Thoth (تحوت), the browser extension
35. It has its name: Thoth.
36. Explain a selection from the right-click menu.
37. Proofread a selection from the right-click menu.
38. An "ON" badge while privacy blur is on.
39. Copy the text of a result.
40. Word count and reading time on results.
41. Copy an excerpt.
42. Save all excerpts as a text file.
43. Tab search shows the website.
44. Tab search by keyboard: Enter opens, Esc clears.
45. Open panels are remembered.
46. Fixes: a caption can no longer unblur a photo, each blur switch touches its own kind, the WhatsApp background shows, and diagnostics receive their results.

### Ptah Mods
47. The package now carries the mods and settings as they run on the developer's PC.
48. Duplicate mods are removed: your settings move to the new copy.
49. The quick settings tiles light up under the pointer.
50. Split tiles are one shape, with an outline when on.
51. Notifications have a lit edge.
52. The calendar day lights up.
53. A lit edge on the notification menu.
54. A lit edge on the Start right-click menu.
55. A moving ring of cyber colours round the Dynamic Island in the taskbar.
56. The ring shows charging and low battery.
57. The ring rests while battery saver is on.
58. A new install's clock shows seconds, with the date and weekday number under it (an update keeps your own clock settings).

## AnkhCore 4.2.4.9 Beta

31 improvements since 4.2.1.8. Ptah Mods are the same as in 4.2.1.8.

### New look
1. New dashboard with a large Scan circle in the middle.
2. The floating navigation circle stays off the dashboard and sits at the top on other pages.
3. A compact Anubis chat header with a new intro.
4. A redesigned floating Anubis window, with a reply panel and a separate writing box.
5. Listen/Stop and Copy under every reply.
6. The window menu: pin, mute, full chat, profile, new chat. Tab and Enter work in it.
7. Suggested actions are laid out more clearly.
8. Settings are grouped by topic, and Anubis has tabs.
9. Fan Control shows target, applied and measured speed separately.
10. Ptah: the active count stops the engine, and the mod list has search and a "running only" filter.
11. Theme gallery with search.
12. Icon packs show real samples before you apply them.
13. The browser toolkit can show diagnostics and clear its data.

### Anubis
14. The browser voice is male.
15. The browser speaks English only. An Arabic reply without a key is translated on your PC and spoken in English.
16. Arabic voice needs your own API key: **Gemini for Egyptian, Groq for Saudi**. Add more than one key, from different accounts, so the voice stays steady.
17. He no longer jumps back into the chat card when you point at the icon row.
18. A punishment is always said aloud, even with the voice off or without a key.
19. A new AnkhCore version is always said aloud.
20. Browser commands (WhatsApp privacy, Facebook light) are understood in your own words.

### Point at it and the circle tells you
21. Anubis and his API: online or not, which browsers are connected, how many keys.
22. Bastet (the new cat mark at the top): connected or not, and whether browser AI is ready.
23. The status lines are written round the circle's edge.
24. YouTube, GitHub and Support.
25. Work profiles.

### Fixes and reliability
26. Browser edge light no longer boxes chat rows; menus and pictures keep their round shape.
27. "The mod was switched off" appears only after it really was.
28. Browser connection status can no longer be read half-written.
29. After a crash, a small note (version and place, no personal data) is kept in the log folder.
30. A very slow screen frame is noted in the log.
31. The browser says when a long selection was cut to 6,000 characters.

## AnkhCore 4.2.1.8 Beta

### Anubis
- **Fixed: he was silent.** An old browser extension is no longer asked to speak or think, and AnkhCore tells you which browser needs a Reload.
- When no browser makes a sound within a few seconds, or none is available, Windows' own voice speaks (Arabic voice included).
- Mute and Voice are now two buttons and the chosen one is lit. A new Play button beside the settings gear reads the latest reply.
- Two small marks under his picture show whether the browser and the AI are connected.

### Dashboard
- **Magic Mods is now Ptah Mods**, with a new icon for every mod.
- Fixed: the circles around Scan kept replaying their entrance while AnkhCore was in the background.
- Snow settles along the top of the buttons so icons and words stay readable, in three different shapes.

### Browser extension 0.8.1
- Edge light lines are twice as wide, with a new "Edge light lines" choice in AnkhCore (Thin, Normal, Thick, Very thick).

### Updating
- The Update button is now at the top, in the middle, above the change log.

## AnkhCore 4.2.1.7 Beta

### Dashboard and app
- When you are not using the Dashboard, the circle says "Ready" and the icons around it stand still.
- Smoother animation timing (less stutter).
- One snow drift on the pill buttons instead of repeated clumps.
- A damaged settings file no longer resets everything: the readable settings are recovered.
- Appearance page: "Light" effects for slower PCs, and a switch to stop the automatic lightening.

### Anubis and Bastet
- Chrome running, bridge connection and model readiness are tracked separately and checked regularly.
- Optional priority for Bastet, with an independent fallback for text and voice.
- A replaced or stopped request is cancelled, and late replies are not shown.
- If the voice stops half way, the other browser continues from the first unfinished part.
- The log records the time to first text and first sound.

### Browser extension 0.8.0
- Edge light: distance, strength and thickness per site, preview before applying, correct at any zoom, smoother, clipped under menus.
- Theme editor with save, import and export; clearer secondary text.
- Per-site exceptions for dark mode, and a schedule for dark mode or screen privacy.
- Screen privacy mode for WhatsApp and Facebook; blurred items can be revealed with the keyboard.
- Simple page reader with Arabic support, saved snippets, and search in open tabs.
- Summarise or translate selected text with the browser's local model.
- Anubis can turn WhatsApp privacy and the Facebook light on and off.

## AnkhCore 4.2.1.6 Beta

### New
- **Frost and snow**: the Sidebar freezes like the cards (on by default), snow settles on every raised button (Edit dashboard, the round buttons, the window buttons, Settings, Anubis), new snow fades in smoothly, and it stays on the buttons while you scroll.
- **Anubis**: the "speaking" pill now sits under the Support button, and his picture, state and the two voice buttons moved into the free space of the Dashboard's button row, so they no longer cover the chat.
- The mouse light on the edge of cards and buttons is now round and follows the mouse, so the middle of a wide button lights up too.
- The Dashboard fits the window without scrolling.
- The Magic Mods circles: the last short row lines up under the row above.
- The update page shows the whole change log.
- The installer's agreement now contains the full terms (what you may do, administrator rights, fans and hardware, backups, privacy, third-party services, updates, antivirus, removal, no warranty).
- New installs start with the author's own look settings.

### Also changed since 4.1.5.6
- Anubis understands Arabic and Egyptian requests better, asks you when two pages could match instead of guessing, and no longer opens the Dashboard for an unknown page. He keeps your latest message when a conversation gets long, and replies that arrive out of order are still spoken.
- Safer slowdown handling: effects are reduced only after sustained slow frames. Game Mode and service settings are rolled back or restored correctly when something fails.
- Smoother frost edges, sharper icons and text on high-DPI screens, better text contrast in every theme, and the file version Windows shows now matches the app.
- **Fixed (4.1.5.6):** updating from inside the app no longer fails with "AnkhCore is still running". Anubis's "speaking" card no longer stays on screen forever, two Anubis cards no longer overlap, and the light around the Scan circle no longer jumps away from the mouse.
- **Game Mode** also pauses the Explorer light, window animations, wobbly windows and the mouse trail, and brings them back after the game (can be turned off on the Context profiles page).
- **Lamp button with three states** (off, on, on with click effects); right-click or hold it for strength, style, click effects and frost.
- **Refresh button** next to the lamp: refreshes Windows (settings, icons, file types) and restarts Explorer.
- **Anubis buttons**: stop talking, and read his last reply aloud. He also catches insults however they are written; the first stops the Sidebar and effects, the second stops AnkhCore until you apologise.
- **Explorer light 1.0.2**: no click effect on the Desktop.

## AnkhCore 4.2.1.5 Beta

### Changed
- Anubis understands Arabic and Egyptian requests better, asks you when two pages could match instead of guessing, and no longer opens the Dashboard for an unknown page.
- Anubis keeps your latest message when a conversation gets long.
- Safer slowdown handling: effects are reduced only after sustained slow frames.
- Game Mode and service settings are rolled back or restored correctly when something fails.
- Chat replies that arrive out of order are still spoken while streaming.
- Smoother frost edges on the dashboard, sharper icons and text on high-DPI screens, and better text contrast in every theme.
- The file version shown by Windows now matches the version shown in the app.

## AnkhCore 4.1.5.6 Beta

### Fixed
- **Updating from inside the app failed** with "AnkhCore is still running": the browser toolkit kept starting AnkhCore again as its bridge. The installer now takes the bridge out of the browsers first (AnkhCore puts it back when it starts).
- Anubis's "speaking" card no longer stays on screen forever when the browser never says it has finished. This also stops the window slowing down while it waited.
- Two Anubis cards can no longer sit on top of each other.
- The light around the Scan circle and the cards no longer jumps away from the mouse.

### New
- **Game Mode** also pauses the Explorer light, the window animations, wobbly windows and the mouse trail, and brings them back after the game. You can turn this off on the Context profiles page (right-click or hold the Game Mode circle).
- **Lamp button with three states**: off, on, or on with click effects. Right-click or hold it to set the strength, the style, the click effects and the **frost**: where it shows (top bar, cards, Scan circle, Sidebar) and how much.
- Frost on the desktop Sidebar is off by default, because it is heavy to draw.
- **Explorer light 1.0.2**: no click effect on the Desktop.
- **Refresh button** next to the lamp: refreshes Windows (settings, icons, file types) and restarts Explorer.
- **Anubis**:
  - Two buttons on his card: stop talking, and read his last reply aloud.
  - He catches insults however they are written: stretched letters, split or joined words, Franco spellings.
  - The first insult stops the Sidebar and the effects. The second stops AnkhCore until you apologise.
- The installer's agreement now explains what AnkhCore is and how it changes Windows. For example, the mods run in the memory of programs through the Ptah engine, and Windows' own files are not changed.

## AnkhCore 4.1.5.5 Beta

### New
- **Anubis voice**: when a browser with the AnkhCore toolkit is connected, Anubis speaks through it first; otherwise Gemini (with a key). Groq voice is a manual choice. Anubis starts speaking the first sentence before the whole answer is ready.
- **Game Mode** saves your settings and power plan before it changes anything and puts them back exactly after the game.
- **Anubis Windows Animations 6.0.1**: new Egyptian emblems and an Egyptian Matrix effect.
- **Taskbar Dock 2.0.3**: icons no longer shift, and a dragged icon no longer hides behind its neighbour.
- **Explorer light 1.0.1**: the light stays on the items under the mouse; no more outlines in empty places and no huge ring on click.
- Browser toolkit 0.7.12.

### Fixed
- **"Running the wintips-osd mod failed"**: restarting AnkhCore Ptah now waits until every mod host has closed before starting again. This also fixes Ptah sometimes staying stopped (all mods off) after a restart.
- The installer now says "AnkhCore Ptah" instead of "Windhawk".
- Speech stops properly when you cancel or ask something new; a failing AI provider waits before it is tried again.
- Background update status shows correctly; backups check the new file before replacing the old one; restore tells you what could not be restored.

## AnkhCore 4.1.0.8 Beta

### New
- **Anubis speaks without an API key**: when Edge or Chrome has the AnkhCore toolkit, the browser speaks for him with its own voices (Edge's natural Arabic voices first). Update the toolkit in your browser to 0.7.1.
- **The lamp controls the light mod too**: its strength (Full, Medium, Low, Off) and its style (AnkhCore, Pharaoh, Cyber, Crystal) now change the light that follows the mouse in Windows, and AnkhCore's colours follow it.
- **Respect for Anubis**: insulting Anubis gets a warning; a second insult stops AnkhCore and the Ptah engine on this PC until you apologise to him in the chat.

### Fixed
- The winter frost no longer shows outside the cards on other screens (Windows Studio and the like).
- The light on the cards no longer jumps to a spot away from the mouse.
- "Open Chrome" and Bastet open the Chrome profile that has the toolkit, not Chrome's profile picker.
- WhatsApp: the messages now pass under the see-through header.

## AnkhCore 4.1.0.7 Beta

### New
- **Anubis profile**: press his face to see who he is, who made him, how he is connected (API, browser or both) and which model he uses, with his contact buttons.
- **Anubis is always visible**: while he listens, speaks or thinks, a small bar shows it on every page, with a stop button.
- **A better Anubis window**: live microphone bars, the words he heard ("سمعتك"), thinking dots, and a new order replaces the one still running.
- **Bastet**: a third way to connect the browser AI. She keeps Chrome running quietly in the background (no window), so Anubis's bridge to the browser AI is always ready.
- **Lamp button** next to "Edit dashboard": click to turn the light on the cards off (faster on a slow PC). Right-click or hold for Full / Medium / Low light and a style (AnkhCore ice, Pharaoh gold, Cyber neon, Crystal).
- **AnkhCore's colours follow the light mod**: Cyber in the mod gives Cyber colours here too (you can switch this off in the lamp menu).
- **Home, Back and Forward** under the top-left menu; Home starts the way again.
- **Mouse Orbit**: the middle mouse button by default, several shortcuts, and it does not open over the taskbar.
- **About page**: the update box sits in the logo card; the developer's links on one side, sponsors on the other.
- **Header**: YouTube, GitHub and a Support menu.
- **Browser toolkit**: choose Automatic, Manual or Bastet, and see for each browser if the toolkit is connected.
- **Apps updater** closes the app it is updating first, so the update installs safely.
- **Dynamic Island**: the small island shows AnkhCore's live numbers (CPU, GPU, RAM, temperatures, network).
- **High-performance graphics** switch.

### Improved
- Winter frost on the Dashboard: soft joins between the pieces. It shows only from December to February and goes away by itself.
- The page now scrolls under the header up to the top of the window.
- The light on the cards and the icons glides smoothly instead of jumping.
- The lit lines around the Scan circle glow.
- Live telemetry: an empty spot in the last row is filled with more readings.
- Anubis no longer waits forever for the browser AI (12 seconds at most).
- Browser AI: each browser has its own status, and "Open Chrome" shows when Chrome is installed.
- WhatsApp: rounded light on the chat rows, a smoother light, a see-through header, and reactions stay visible when messages are blurred.

## AnkhCore 4.1.0.6 Beta

- Smoother window: the Dashboard animations (Scan ring, Anubis) run at their full speed again, and the frost is no longer redrawn every frame.
- Winter frost: the ice now grows in from the card edges as connected crystals, thinning toward the middle.
- Updates are found by themselves: AnkhCore checks shortly after it starts and every 30 minutes, even while something else is running, and tells you (in the window, from the tray, and through Anubis) with an Update now button.
- The header shows a Contact Developer button with its links, and sponsors under it.

## AnkhCore 4.1.0.5 Beta

- New installer: components as cards, an Effects page (switch off any mod or animation), an Icons page (Amy Dark by default, look inside any pack before installing), and an agreement page that says what AnkhCore does (Copy, or ask Gemini to explain it).
- The As3aD theme is checked after it is applied at sign-in, and AnkhCore tells you the result.
- Browser toolkit is now set from AnkhCore (Browsers page). WhatsApp: themes, glass menus, blur behind the messages, blur for pictures, and an AnkhCore button with quick replies, scheduled messages, export and statistics. Gmail menus are dark and glass.
- Anubis: understands more without internet (topic rooms, typing mistakes), shows his notices offline, can think with the AI built into Chrome or Edge, and stops Mouse Trail when the graphics card is overloaded. He warns you when a mod crashes a program.
- Dashboard: the circles around Scan open topics with a Back circle; Scan shows a reading every few seconds.
- Mouse Trail has levels (hold its circle): Ultra, High, Medium (default), Low.
- Explorer light: the click ring starts where you click, and the title bar no longer lights up.

## AnkhCore 4.1.0.4 Beta

- Browser toolkit (WhatsApp, Facebook, dark mode) from Appearance.
- Glass terminal switch: CMD and PowerShell in Windows Terminal; tab row and Terminal left out of Translucent Windows.
- Readable Office 1.1 (type your program's name in its settings) and fixed mod ids.
- Setup is now one file: it downloads the packs it needs, checks them against a signed list, and removes an old Windhawk by itself (folders kept as .old, registry saved). Remove-Windhawk.cmd does the same by hand.
- Updating from inside the program closes AnkhCore, installs and opens it again.

## AnkhCore 4.1.0.3 Beta

### New

- **Game Mode:** press the game button to turn it on, press again to go back. It closes the Sidebar and heavy background programs, pauses background services, uses High performance and silences pop-ups, then restores them. Choose programs to keep open on the Context profiles page. Save your work first.
- **Header link:** a button beside search for featured pages.
- **Glass for Settings, Microsoft Store and Task Manager**, and an updated Translucent Windows mod.

### Improved

- **Shortcuts:** CPU and memory readings open the Process Manager, and slow-PC findings open the page that fixes them.
- **Mod previews** stay inside the scan circle.

## AnkhCore 4.1.0.2 Beta

### New

- **Readable Excel:** a new mod keeps Excel and Access rows readable under a dark theme, with an on/off button under Appearance.
- **Mod previews:** rest the mouse on a Magic Mod and the scan circle shows what it does.
- **Several Gemini and Groq keys:** add more than one, and Anubis moves on to the next when one fails.

### Fixed

- **In-app update:** AnkhCore opens again after updating, and the updated mods are applied.
- **CPU temperature and fans** retry when the sensor helper is not ready after an update.
- **CPU heat guard** keeps working in the background.
- **Sidebar** is rebuilt after Explorer restarts.
- **Explorer Reveal Glow:** fixes the square shadows over the light.
- **Anubis errors** no longer blame the internet when the service refused the request.

### Improved

- **Mouse light:** softer, picked up from farther away, fades out more gently, and lights the outer ring too.
- **Fan control:** when profiles match your PC, only those are listed, and Apply works from the list.
- **Anubis:** services that just failed are tried last; the OpenAI and ElevenLabs key rows are gone.

## AnkhCore 4.1.0.1 Beta

### Fixed

- **Scan stuck near 96%:** the update checks now have their own share of the progress bar, and the scan circle shows the current step.
- **Dashboard:** the Anubis chat box and its suggestion buttons no longer slide under the scan circle.
- **Explorer Reveal Glow:** no more dark squares around menus and tooltips.
- **Theme and wallpaper:** applying the AnkhCore theme no longer fails because of a wallpaper file name, and the wallpaper slideshow is detected correctly.
- **Cursors:** a new install applies the AnkhCore pointers even if a custom scheme was already set.
- **Setup:** an icon theme folder without its theme file is skipped.
- **Anubis shortcut and Listen:** the shortcut is on by default, and Listen now explains when it needs your own API key.
- **Groq voice:** moved to Groq's Orpheus voices (the old model was shut down). Groq may ask you to accept the model's terms in its console first.
- **Anubis no longer reports AnkhCore's own files.**

### Improved

- **Process Hunter:** reads the window under the mouse and answers in the Anubis card without opening AnkhCore. A new report replaces the old one in the open card.
- **Mouse light:** cards fade out smoothly, and the scan circle catches the light.
- **Window buttons:** new round glass minimize, maximize and close buttons.
- **CPU heat guard:** on by default at 85°C if you never changed it.
- **Explorer light controls:** colour preset, click shape and edge strength under Appearance.
- **Defaults for new installs:** new Sidebar look and Quick Orbit layout.

## AnkhCore 4.1.0.0 Beta

- AnkhCore Ptah: AnkhCore's own mod engine (built on the Windhawk engine, GPL-3.0, https://github.com/ramensoftware/windhawk). If Windhawk is installed, Setup asks to remove it first and keeps your mod settings.
- Much smaller download: icon themes, PowerToys and the Windows 10 After Dark theme are downloaded when needed.
- The desktop sidebar comes back after Explorer restarts.
- Buttons and the scan circle catch the mouse light.
- Mod fixes: Explorer reveal glow, Dynamic Island after startup, taskbar animation, acrylic blur, wobbly windows.
- magnum and amy-dark icon themes install correctly.

## AnkhCore 4.0.3.6 to 4.0.3.10 Beta

- Anubis answers aloud from the floating reply card and from the Dashboard card; a Listen button on reply toasts; greetings that change.
- Better text routing and neural voice with several providers and fallbacks; full replies are read; voice and key settings on his card.
- Winter frost and snowflakes, previews of the tools inside the Scan circle, and Magic Mods icons that tell mods apart.
- Self-update runs the installer silently. Release builds always carry the Beta channel, so the app finds its own updates.
- Applying an icon theme no longer fails when its mod source file is missing or the theme is locked by Explorer.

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
