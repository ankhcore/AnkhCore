# AnkhCore Control Center

**Windows 10 & 11 x64 · 5.0.9.0 Beta · AnkhCore Remote for Android 0.5.5 (trial)**

When a window freezes, press **Ctrl+Alt+X** and point at it. Hunter identifies the process. Ask Anubis what the error means, open the same process in AnkhTask, and compare its activity with the rest of the PC. If the window contains a support QR code, you can send the decoded text straight to your phone.

AnkhCore brings hardware monitoring, Windows repair, desktop customization, app management, recovery and phone tools into one native C++20 application. The desktop interface uses Win32 and Direct2D and supports English and Arabic.

[Download for Windows](https://github.com/ankhcore/AnkhCore/releases) · [Install](#install) · [Anubis](#anubis) · [Phone pairing](#ankhcore-remote) · [Scan a code](#hunter-and-ankh-lens) · [Privacy](#privacy-and-permissions)

![AnkhCore dashboard](docs/images/dashboard.jpg)

## What is new in 5.0

- **Hunter and Ankh Lens** read codes on either device and exchange results over a paired local connection. You choose which result to send and when to open a link.
- **AnkhCore Remote** brings PC readings, Anubis questions and permitted controls to Android. Optional account monitoring shows a recent snapshot away from home.
- **Sidebar 2.1** groups readings and shortcuts into six configurable cards. The main window groups navigation into seven sections with fewer nested tabs.
- **Light & Motion** combines six circuit effects with weather. When drawing falls behind, the effects can use fewer particles and slower pulses while keeping your selection.
- **Hunter follow-ups** keep the selected target and recognized error codes available for the next question.

### New in 5.0.9.0

- **A calmer look.** One card leads, the others keep a quiet edge, and the background drawing dims behind text.
- **A faster Dashboard.** With snow it is drawn in about 7-10 ms instead of 26-29 ms on the developer's PC.
- **Dialogs open from the place you clicked**, and circles no longer over-bounce.
- **Anubis's first sentence** is no longer skipped when Windows is slow to start the sound.
- **PowerToys 0.103** as the optional component.

The complete list is in the [changelog](CHANGELOG.md).

### Also in 5.0

- **Light & Motion** has six more looks (aurora, plasma, solar corona, vortex, digital rain, water light) and Random, with sliders for speed (25-200 %) and strength (50-150 %).
- **Snow** has two styles: frost on the cards alone, or continuous falling snow. It keeps falling when a page draws slowly.
- **The Sidebar stays live** after AnkhCore's window is closed: the reading engine goes on for it.
- **Remote mouse** reaches ordinary windows through a helper without administrator rights. Windows protects its lock screen, and AnkhCore says so.
- **View Only from the phone** can be allowed on the PC. It is off by default and needs the command PIN each time; the notice on the PC's screen stays.
- **New installations** start with a complete look of their own. Existing settings are kept.

## Find a tool

| I want to… | Start here |
|---|---|
| Identify a window or explain a Windows error | [Hunter and Anubis](#anubis) |
| See what happened before a slowdown or find a locked file | [AnkhTask](#ankhtask-and-flight-recorder) |
| Track heat, fans, battery or network use | [Monitor](#monitor) · [Sidebar](#sidebar-and-mini-monitor) |
| Change lighting, icons, animations or Windows behavior | [Light & Motion](#light-and-motion) · [Windows Studio](#windows-studio) · [Tweaks](#tweaks) |
| Review cleanup candidates, drivers or Windows updates | [Optimize & Repair](#optimize--repair) |
| Manage software or reverse a change | [Apps Manager](#apps-manager) · [Recovery](#recovery) · [Activity](#activity) |
| Back up Android files or mirror the phone on Windows | [Mobile Tools](#mobile-tools) |
| See PC readings on Android or send a barcode | [Remote](#ankhcore-remote) · [Lens](#hunter-and-ankh-lens) |
| Check compatibility or update an installation | [Requirements](#requirements) · [Installer and updates](#installer-and-updates) |

## Install

1. Download the Windows installer from [Releases](https://github.com/ankhcore/AnkhCore/releases). Extract the archive first if you downloaded a ZIP.
2. Run `AnkhCore_Installer.exe`, approve the Windows administrator prompt and choose the components you need.
3. Open the Dashboard to check which sensors Windows exposes. Run System Care to review recommendations before choosing changes. You can start here without pairing a phone or adding an AI key.

## Keyboard shortcuts

These are the default bindings. Check Hotkeys if a saved customization or another application uses the same combination.

| Keys | Action | Keys | Action |
|---|---|---|---|
| Ctrl+Alt+A | Ask Anubis | Ctrl+Alt+Z | Command Center |
| Ctrl+Alt+S | AnkhTask | Ctrl+Alt+X | Process Hunter |
| Ctrl+Alt+C | Screen capture | Ctrl+Alt+G | What is this? |
| Ctrl+Alt+Shift+S | Desktop Sidebar | Ctrl+Alt+Shift+M | Mini Monitor |

## Anubis

Anubis combines local Windows tools with optional language models. The local tools supply measurements and run supported actions. A model can explain the evidence in conversation. You can use the dashboard, the Anubis page or the floating assistant.

### Try it on a real problem

| Ask | What Anubis can use | What to check next |
|---|---|---|
| “What is slowing this PC down?” | System Snapshot, process activity, memory pressure, startup entries and available thermal readings | Compare the busiest process with the graphs in AnkhTask. |
| “What does 0x80070005 mean?” | Error Atlas recognizes the access-denied code. Hunter can add the window title and readable dialog text. | Check which operation and path failed before changing permissions. |
| “Why did that happen?” or “إيه سبب المشكلة؟” | A recent Hunter target stays available for matching follow-ups for up to ten minutes. Naming another target changes the context. | Pick the window again if it restarted or the context expired. |
| “Is the CPU throttling?” | Osiris compares available sensor readings and thermal limits for the detected hardware. | A missing temperature is unknown. A high temperature alone does not prove throttling. |
| “What changed last?” | Recent Action Context and local action records | Inspect Activity and available undo options. |

### Which engine does what?

| Engine or integration | Role |
|---|---|
| **Intent Router, Egyptian Language Pack and Skills** | Interpret the request, recognize common Egyptian Arabic phrasing and match supported actions or follow-up questions. |
| **Hunter, System Snapshot and Amon** | Connect a selected window to its process and gather diagnostic context such as startup load, storage and running applications. |
| **Error Atlas and Evidence Guard** | Decode recognized codes, assess available evidence before a model reply and distinguish missing readings from measured zeroes. |
| **Osiris and Hapi** | Interpret heat and cooling information. Hardware control requires a supported device and its own settings. |
| **Ptah** | Handles appearance and mod requests. The Windows animation effect also named Anubis is a separate component. |
| **Thoth, Bastet and Seshat** | Thoth connects the browser extension. Bastet and Seshat use eligible Chrome and Edge browser models respectively. |
| **Response Memory and Response Validator** | Detect repeated answers and check claims such as the current temperature against available readings. These checks cannot guarantee every answer. |
| **Knowledge Bridge, Recent Action Context and Experience Ledger** | Use curated answers, recent actions and recorded before-and-after evidence when available. |
| **Provider Gateway and Action Pipeline** | Route language requests to configured providers. Supported PC actions go through permission, target and confirmation checks. |

### Choose how Anubis answers

| Route | Setup and capabilities |
|---|---|
| **Local diagnostics** | Built-in checks, known error descriptions and supported commands work without downloading a language model. |
| **Ollama** | Run Ollama locally and enter the tag of an installed model. Model size, speed and language quality depend on your PC and model. |
| **Chrome or Edge** | Open Browsers and configure the relevant integration. Browser support, model availability and a first-time download may be required. |
| **Google Gemini** | Add a personal API key for chat and supported microphone and Egyptian Arabic voice features. Optional live Google search can provide source links. |
| **Groq** | Use a personal key for chat or select Saudi Arabic voice after accepting the voice terms. |
| **OpenRouter** | Enter a key and a `provider/model` identifier to choose a hosted model. |
| **AnkhCore Cloud** | Availability depends on account, service configuration and plan. Check Connections for the routes available on this PC. |

Use **Connections** to check which providers are ready. A provider name describes a connection option. Hosted models may have usage limits or charges. Check the selected provider before sharing private error text. Voice input, spoken replies and text chat have separate requirements.

## Desktop guide

### Dashboard

Use the System Health dial to review the last scan. Compare live CPU, graphics, memory, storage, network and fan tiles with the recent activity graph. The security summary covers antivirus, firewall, UAC and Secure Boot where available. Customize the navigation wheel with the readings and shortcuts you use most.

![Navigation wheel](docs/images/quick-orbit-nav.jpg)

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
- Built-in notebook profiles are available. The best match is suggested and you confirm the configuration for your computer model. Nothing is applied until you press Apply.
- **Minimum fan-speed control** that increases with temperature, with smooth changes.
- Optional read-only **HWiNFO** source and a "Watch only" mode.
- **Thermal override** can lift a configured fan limit when the system gets too hot.
- **Return to automatic** hands control back to the BIOS, also at critical heat or with no reading.
- Limits: actual fan writes depend on the notebook's embedded controller. Some Lenovo Legion, ASUS, MSI and Acer models may not expose a supported driverless reader; unsupported hardware is reported as "not exposed" with the reason.

![Fan Control](docs/images/fan-control.jpg)

#### Startup & Background
Start with Windows (scheduled task, no service), start minimized to the system tray, and a
background monitoring engine that keeps the Sidebar and Mini-Monitor running while the window is closed.

#### Monitoring Preferences
Sampling frequency, history length, alerts and thresholds, toast and tray notifications, network adapter selection.
### Sidebar and Mini-Monitor

Choose **Sidebar 2.1** for six cards with 25 styles. Show, hide or reorder **Thermal Core**, **Eye of Horus**, **Memory**, **Storage**, **Network & system** and **Anubis & Links**. Use the last card to ask Anubis directly.

Choose the display, edge, width, opacity and layer. Enable auto-hide to reclaim space or click-through to work with windows underneath. Switch click-through off to interact with cards. Manage layout, appearance, cards, interaction, profiles and Mini Monitor from the Sidebar settings. Mini Monitor is a separate floating readout.

### Light and Motion

Open **Personalization → Light & Motion**. Choose a dark base tint and opacity, then select a circuit pattern. The active theme supplies the colors. Weather has its own control, so turning weather off leaves the light settings available.

| Pattern | Appearance |
|---|---|
| Radial Out | Light travels from the center toward the edges. |
| Inward Charge | Pulses collect around the central dial. |
| Orbit Sweep | A rotating highlight moves across the traces. |
| Breathing | The traces brighten and fade together. |
| Data Streams | Separate points move along different paths. |
| Reactive Health | The effect responds to scanning and thermal state. |

Try snow, rain, sand or Summer Heat. Brush snow off a card or shake the window to scatter it. Reduced motion and window visibility affect animation. The clock targets 30 FPS where conditions allow. Actual frame rate varies with load.

### HeatGuard and cooling

Choose a CPU temperature target on supported hardware. HeatGuard adjusts the frequency cap as the processor warms up and relaxes it when conditions improve. The helper uses a renewable lease so a lost connection can release the cap. A target is a control setting, not a guaranteed temperature. Check sustained load and fan behavior in Monitor.

### AnkhTask and Flight Recorder

Open **Ctrl+Alt+S** to compare processes by CPU, memory, disk, GPU and available network activity. Check parent PID and start time when two processes share a name.

- **Flight Recorder** shows the local history collected before you opened the graphs. It can only show periods that were recorded.
- **Locked Files** identifies applications holding a file or folder. Try closing the application normally before ending a process.
- **Network & Ports** lists TCP and UDP endpoints, listeners and connections, with search and CSV export. Per-app metering may require elevation.
- Optional **Ctrl+Shift+Esc** integration lets you choose AnkhTask as your task manager.

### Everyday tools

- **Screen OCR** uses Windows recognition to extract text from an image. **Clipboard history** helps find earlier copied items.
- **Workspace snapshots** save window positions and monitor assignments for later use.
- **SMART diagnostics** read drive-health information where the drive and helper expose it. **RAM trim** reports the measured change after Windows trims working sets.
- **Time Machine** shows recorded recovery points on the Platform timeline. **Software backup** can include selected application settings.
- **Ptah Studio** previews appearance changes, applies a selection and saves looks as `.ankhpack` files. Game, Work, Quiet and Balanced profiles adjust AnkhCore effects and sampling.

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

### More tools to look for

| Task | Where to look |
|---|---|
| Review background tasks and reasons for administrator access | AnkhCore Platform → Trust & Privacy Panel |
| Find what keeps launching at sign-in | Startup & Background and Startup Watchdog |
| Investigate a disk filling up | Storage Radar, Space Analyzer, Duplicate Finder and Folder Compare |
| Prepare a system check | Smart Cleaner, AutoCare, DeepScan, Self Repair and Health Report |
| Fix a blurry application or mark a folder | Per-App High DPI and Folder Icon Badge |
| Move software settings to another installation | Software Backup and Restore Software |
| Manage Android applications or language settings | Apps & APK, Phone Manager, ADB Tools and Arabic & Locale |

## AnkhCore Remote

**Android 8.0 or later · 0.5.5-trial**. Use Remote when you want the phone to show PC information. Use [Mobile Tools](#mobile-tools) for the opposite direction, such as viewing Android on the PC or copying phone files.

### Pair the phone

1. Open the phone remote page in AnkhCore on Windows and enable the local connection. Put both devices on the same trusted network.
2. Install the companion APK supplied by that PC. In Remote, choose pairing and scan the **pairing QR** with the camera, or use the manual pairing field. The general Lens scanner is for reading content.
3. Check the PC and phone identities before approving the pairing. Keep Android screen security enabled for protected actions.
4. Check that the live dashboard updates. If pairing fails, check local network isolation, camera permission, system clocks and whether the pairing invitation is still valid.

### What works where

| Connection | What you can do | Limits |
|---|---|---|
| Paired local network | View PC telemetry, ask Anubis about performance or an error, exchange scans and use permitted controls. | The PC must be reachable with Remote enabled. Hardware readings depend on available sensors. |
| Local screen session | Review screen snapshots and use pointer controls for an approved foreground window. | Session and target checks apply. A phone unlock does not grant control over every window. |
| Account monitoring away from home | Read the latest CPU, GPU and memory snapshot when cloud monitoring is enabled. | Updates are periodic. Check the timestamp. Old readings do not describe the current load. This channel carries no desktop input or screen stream. |

Basic controls include quick scan and PC lock. Advanced actions can include freeing memory, changing a power plan, sleep, shutdown, ending a process, disabling a startup entry or toggling a mod. Availability depends on plan, PC permissions and the current target. Confirmations may still appear on the PC. If the target changed, refresh it before retrying.

## Hunter and Ankh Lens

**From a Windows screen to Android**

1. In Hunter, choose **Read a QR or barcode on the screen** and draw a rectangle around the code. Windows decodes the selected area locally.
2. Inspect the format, value and full domain where applicable. Copy the result, save a text file, ask Anubis about it or select a paired phone.
3. Bring Remote to the foreground within **two minutes**. A delivered result has reached the temporary inbox. It does not mean the recipient opened it. If the request expires, send it again.

**From Android to Windows**

Open **Ankh Lens**, point the camera at the code or import a picture from the gallery, clipboard or Android share menu. Choose the result you want if the image contains several codes. Review it and send it to the paired PC. The PC receives the decoded result without requiring you to paste the text.

| Content | What you can do |
|---|---|
| QR, EAN-13, EAN-8, UPC-A, Code 128 and Code 39 | Inspect the detected format and value. A product number alone does not identify its owner or prove authenticity. |
| HTTP or HTTPS link | Inspect the full host before choosing Open. A familiar word in the address does not establish trust. |
| Blocked scheme such as javascript, file or data | Copy only. There is no Open action. |
| Wi-Fi details, phone number or contact | Review the data before copying or sharing it. Scanning never joins a network or places a call. |

Lens also generates QR codes from text including Arabic, reads **Latin-script** text from images offline, and can export a session report as PDF. Arabic QR content and recognition of printed Arabic are separate capabilities. Optional local history uses Android Keystore protection. Treat copied values and exported reports as sensitive, especially when a code includes credentials.

## Mobile Tools

Use the Windows connection hub to select a source and target, switch devices and check what each connected phone allows. Approve Android debugging only on a trusted PC.

- **Backup and migration** copy accessible media, APKs, split APKs and shared files. Timestamp preservation and SHA-256 checks help verify copied data. Android app-private data may be inaccessible.
- **WhatsApp and WhatsApp Business** archive accessible Android folders and check local copies. An archive alone cannot guarantee chat restoration, account activation or iPhone-to-Android conversion.
- **Contacts, files and device information** depend on Android permissions, vendor restrictions and the selected helper. The USB migration helper has a different purpose from Remote.
- **Wireless debugging** pairs Android 11+ over the LAN. **Screen Mirror** uses scrcpy for phone display, screenshots and supported audio forwarding.
- **Phone Drivers** identifies phone-related drivers, supports backup and restore, local INF import and selective cleanup.
- **Offline ROM tools** inspect or extract supported Android sparse and Super images, OTA payloads, Samsung TAR.MD5 and LZ4, GPT and Scatter layouts, PAC, KDZ and Huawei UPDATE.APP files.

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

Manage startup, notifications, updates, privacy, shortcuts and performance in Settings. Use Personalization for the application's own appearance and Windows Studio for changes to the desktop.

Appearance controls: window material (**Acrylic, Frosted, Wallpaper Glass, Solid, Clear Glass**), tint, blur,
glow, motion, card tint and colour, 12/24-hour clock, and battery behavior.
- Acrylic / frosted use Windows 11 22H2 or later; older Windows versions get a simulated wallpaper glass.
- Solid is used when transparency is disabled, high contrast is on, or Battery Saver requires it.
- Clear Glass makes the window itself see-through and applies a light wallpaper blur inside cards.

### About
Version, update check, and links to the developer, support and GitHub - reachable from Quick Orbit too:

![About page](docs/images/about.jpg)

## Installer and updates

Setup offers installation, update, repair and rollback options. A normal update preserves your preferences. Back up important data before a clean installation. In-app updates check the download against its signature and expected hash. Choose the Beta channel to receive preview releases.

## Privacy and permissions

| Feature | What to consider |
|---|---|
| Local diagnostics and support | Reports can contain process names, paths and hardware details. Review exports before sharing. |
| Online chat, search and voice | The selected service processes relevant requests. Voice input needs microphone access. Shared Gemini voice allowance is optional and can consume your provider quota. |
| Camera and Lens | Camera access is used for live scanning. Import an image instead if you prefer. Opening a link, sending a result and exporting a report are separate choices. |
| Phone Remote | Local pairing uses signed requests and a pinned TLS connection. Review paired devices and remove access for a lost phone. Cloud monitoring separately sends selected readings to the account service when enabled. |
| Windows changes | Review the target and requested administrator rights. Check Recovery for supported undo operations. Uninstalling software and deleting files can have permanent effects. |

## Requirements

- Windows 10 x64 (1607 or later) or Windows 11 x64. Windows theme application requires Windows 11. Materials, sensor visibility, fan writes and mods depend on hardware and OS support.
- Administrator rights for setup and certain system tools. Optional components, browser models and backups need additional disk space.
- Internet access for downloads, online providers, updates and cloud monitoring. Android 8+ for Remote and Android 11+ for the wireless debugging workflow.

## Release history

See [GitHub Releases](https://github.com/ankhcore/AnkhCore/releases) for individual builds and earlier versions. Screenshots illustrate the tools and may show earlier layouts.

## About this repository

The public repository contains selected Windows sources, tests and documentation. Some Anubis components, server code, mods, artwork and third-party packages are distributed separately. Building the full installer requires additional assets.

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

- **ZXing-C++ and ZXing contributors** for barcode decoding and QR support.

Every component stays under its own licence; see
[installer/THIRD-PARTY-NOTICES.txt](installer/THIRD-PARTY-NOTICES.txt).
