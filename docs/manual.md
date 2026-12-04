# UltraPad user manual

UltraPad is a USB macro pad: **nine keys**, **one rotary knob with a push button** and a **round colour display**. You set it up from a web page, in your browser, with nothing to install. This manual covers everything from the first connection to macros, timers and custom icons.

> **About the web app language.** The web app is in Italian. In this manual its buttons are written in English, with the Italian label in brackets the first time, for example *Save to pad (Salva sul pad)*. The full list is in [Web app labels](#web-app-labels).

## Quick start

1. **Plug the pad into the computer** with a USB cable that carries data (some charging-only cables do not).
2. Open the web app in **Chrome, Edge or Opera on a computer**: <https://wildzer0.github.io/ultrapad/>. Other browsers cannot talk to the pad.
3. Press **Connect the pad (Collega il pad)** and choose the pad in the list.
4. Pick a profile on the left, click a key on the pad drawing, choose what it does, and press **Save to pad (Salva sul pad)**. The pad is ready to use straight away.

No pad at hand? **Try without the pad (Prova senza il pad)** opens a demo with a simulated pad: everything works except that nothing is sent anywhere.

The first time, check **Settings → Operating system and keyboard layout** (see [Settings reference](#settings-reference)). It makes shortcuts like Copy work on both Windows and Mac, and text typed with the right characters on your keyboard.

## The pad at a glance

The keys are numbered row by row:

| | | |
|---|---|---|
| **K1** | **K2** | **K3** |
| **K4** | **K5** | **K6** |
| **K7** | **K8** | **K9** |

Next to them is the **knob**. Turn it, click it (it is also a button), or hold it. The **display** shows the active profile and menus.

### What each key can do

Every key has up to five behaviours, all set in the web app (see [Key behaviours](#key-behaviours)):

- **Tap**: a quick press.
- **Double tap** and **triple tap**: two or three quick presses.
- **Hold**: press and keep pressed.
- **With knob (Fn)**: press the key while holding the knob, a second layer of keys.
- **Combos**: two keys pressed together do one thing.

### The knob

| What you do | What happens |
|---|---|
| **Turn** | The profile's *clockwise* or *counter-clockwise* action, one step at a time (volume, scroll, zoom, undo...). |
| **Click** (quick press and release) | The profile's *Click* action, if you set one. |
| **Hold** (about 0.5 s, without turning) | Shows the **map of the keys** (the *peek*) with the profile name, for as long as you hold. The map shows what each key does normally; **press a key meanwhile** and the display lists **everything that key does** (tap, hold, double, triple, Fn, combo) for a few seconds; if the key has an **Fn** action it runs as usual. Letting go does nothing. |
| **Press and turn** | Opens the **selector**: keep the knob down and turn through the profiles and, last, the **gear (Menu)**. Release to activate the profile or to open the menu. |
| **Hold the knob and press a key** | That key's **Fn** action (second layer). |

Turning the knob while a menu is open moves through the menu instead; see [Using the display](#using-the-display).

## Using the display

The display normally shows the **Home** screen: the active profile's icon and name, what the knob does, a ring in the profile colour, and **one dot per profile** (the active one is bigger and in the profile colour, so you always know which one you are on, even when two profiles share a colour). A green dot at the top means the web app is connected. When you press a key, a message appears: the key's name for a plain tap, or the gesture and its action for the others (*x2 Circle*, *hold Rect*).

**Hold the knob** and the Home turns into the **map of the keys** (see [The map of the keys](#the-map-of-the-keys-peek)); let go and you are back.

### Menu

**Press and turn** the knob until the **gear** (the last position of the ring), then release. Turn to choose, click to enter, long press to go back or leave. The menu opens on *Test*.

| Item | What it does |
|---|---|
| **Test** | Press a key or turn the knob to see what it *would* do, **without sending anything** to the computer. Long press to leave. |
| **Timer** | Countdown and Pomodoro. See [Timer and Pomodoro](#timer-and-pomodoro). |
| **Settings** | The most useful settings, on the pad itself. See [Settings on the pad](#settings-on-the-pad). |
| **Exit** | Back to Home. |

### Choosing a profile

**Press and turn the knob**, from Home or from the Timer page, and release to confirm. The profiles are on a ring of icons; the last position is the gear (the menu).

A key with the **Profile** action (*next*, *previous* or a specific profile) is still possible, but the default profiles no longer use one: the knob does it.

From the last profile you go back to the first, and the other way round.

### Automatic return to Home

Any screen other than Home goes back to Home by itself after a while without input (30 seconds by default; set it in the settings, or to *never*). If a **timer is running**, the pad instead goes to the Timer page.

### Screensaver

After the *display off* time the display shows a dark **screensaver** (the module cannot really switch off). Any key or knob movement wakes it, and that input still does what it normally does. You can choose a logo, an icon, a text or a black screen; see [Screensaver and colours](#screensaver-and-colours). While a timer is running the screensaver does not start.

## Profiles

A **profile** is a complete set of settings for the keys and the knob: for example one for your editor, one for video calls, one for media. The pad holds up to **16 profiles** and switches between them in a moment.

Each profile has a **name** (up to 16 characters), an **icon**, a **colour**, nine keys (each with a **label** of up to 10 characters) and the knob.

### Creating and editing

- **New (Nuovo)** creates an empty profile, copies one, or opens one from the **library**.
- Click a key on the pad drawing or the knob to edit it on the right.
- The bar at the bottom shows **Unsaved changes (Modifiche non salvate)**. **Save to pad** sends the profile; **Undo (Annulla)** discards the changes.
- Drag profiles in the list to reorder them: the order is the one used by the selector and by *next/previous*.
- The profile menu (three dots) lets you make it active, duplicate it, export it or delete it. The last profile cannot be deleted.

### Ready-made profiles

The pad comes with five profiles (Eclipse debug, Editing, Media, VS Code debug, Windows). The **library** adds more, installable from *New → From library*: Browser, Git, Presentation, Reader, Terminal, **Focus** (timer and Pomodoro keys) and **Repeat** (auto-click, continuous scroll, repeated keys).

### Sharing, export and backup

- **Backup and restore (Backup e ripristino)**: one file with every profile, your settings and your custom icons. Restore it on the same or another pad.
- **Export profiles**: choose some profiles and download them as a file (custom icons they use are included), or **copy a link** that opens them in the web app on any computer. Links do not carry custom icons: use the file for those.
- **Import**: pick a profile file, a backup, or open a shared link. A window shows what is inside and lets you choose which profiles to import. For profiles that already exist you can *keep both* (the copy gets a new name) or *overwrite*.

## Key behaviours

**Swapping keys.** To move a configuration to another key (name, icon, colour, every action and its name), **drag a key onto another** on the pad drawing, or select it and use **Scambia con…** (*Swap with…*) at the top of the editor. The two keys exchange everything, and combos that use them follow. Press *Salva sul pad* to keep it.

Select a key in the web app and use the tabs at the top of the editor: **Tap** and **Hold**. The less common ones, **Double**, **Triple** and **With knob** (the Fn layer), are *advanced*: they appear when you click *Altre azioni: doppio e triplo tocco, con manopola…*, or as soon as one of them is set. Each tab holds one [action](#actions). Under each of **Hold**, **Double**, **Triple** and **With knob** you can give the action its own **name** (up to 10 characters, optional, e.g. *Rect* instead of *R*): the pad shows it in the key detail (hold the knob and press the key), on the Test screen and in the line under the map. On an empty tab you also get **quick picks** (Copy, Paste, Undo, Save, Play/Pause, Volume...): one click sets the action; for anything else use the type picker below.

### Tap

What happens when you press the key. For a keyboard shortcut, the keys stay pressed **as long as you keep the key down**, exactly like on a real keyboard. So Shift+F11 held works as expected.

### Hold

If you set a **Hold** action, the key waits to see what you do: a quick press does the **Tap** action (when you release), and keeping it pressed for **0.4 s** does the **Hold** action instead. Without a Hold action, Tap starts immediately. The 0.4 s can be changed in the settings.

### Double and triple tap

Press the key two or three times quickly (within **0.2 s** of each other) to run **Double** or **Triple**.

> **What changes for the single tap.** If a key has a Double or Triple action, the pad has to wait 0.2 s to know that no second tap is coming, so the single **Tap** fires with that small delay and does not stay pressed. Keys without Double and Triple are not delayed at all. You can change the time in the settings.

### With knob (Fn) — advanced

**Hold the knob and press the key.** While the knob stays down you can press any number of keys, each runs its **Fn** action. It is a free second layer: nine more actions without more keys. On the display, **holding the knob** shows the map of the keys. Holding the knob and pressing a key cancels the knob's own click.

### Combos

A **combo** makes two keys act as one: press K2 and K3 **together** (within 50 ms) and a single action runs instead of their own actions. Under the pad drawing, **Combos (Combinazioni)** lets you choose two keys and what they do, up to **6 combos** per profile. The action stays pressed while you hold either key.

> Keys that belong to a combo wait up to 50 ms for their partner before acting. A key already held for longer does not form a combo. Fn has priority over combos.

### Run on release

With **Run on release (Esegui al rilascio)** (a switch **per profile**, above the pad drawing in the web app; off by default) every key of that profile shows what it is about to do while you hold it, and **does it when you let go**. Turn the knob while holding a key to **cancel** (the display shows *Cancelled*). Useful to explore or to avoid accidents. In this mode actions are short pulses, so a key held down does not stay pressed on the computer. Double and triple taps run as pulses without a preview.

### The map of the keys (peek)

**Hold the knob** (without turning it) and the Home gives way to the nine keys as drawn on the pad, with the **profile name** above them. It is there only while you hold, so Home stays clean and you still see what each key does when you need it. The map also shows what you are doing:

- A key **lights up** (profile colour) while it is held, and for a moment after you let go, so even a quick tap is seen.
- With the knob held, **press a key** to see its **detail**: its name and one line per action (*tap F10*, *hold Pause*, *x2 …*, *x3 …*, *fn …*, *+K3 …* for a combo). It stays for 2.5 s after you let go; a key with an Fn action also runs it.
- With **Run on release** a held key shows a **border** (it is armed) and the line under the map says what it will do (*F10*, cut with "..." if it is too long). Turn the knob to **cancel**: the key turns **red** and the line says *not sent*.
- Small marks in the corner of a key tell you it has **other actions**: **H** a Hold action, **2** a double tap, **3** a triple tap, **+** a combo with another key (on the held-knob map).
- The line under the map names the **gesture** and what it runs (*x2 F10*, *hold Pause*, *combo …*) and, when nothing is happening, what the knob does (*knob: Volume*).

### The knob's actions

Select the **knob** on the pad drawing: **Clockwise**, **Counter-clockwise** and **Click** each take an action, run for **every step** of rotation. Typical use: volume, scroll, zoom, brush size, undo/redo. If rotation feels backwards, turn on **Invert knob direction** in the settings.

## Actions

Every slot (key behaviour or knob) holds one action. Choose the type with the buttons in the editor.

| Action | What it does |
|---|---|
| **Shortcut (Scorciatoia)** | A key combination such as Ctrl+C. |
| **Text (Testo)** | Types a text. |
| **Sequence (Sequenza)** | Several actions in a row, with pauses; it can repeat. |
| **Media** | Volume, mute, play/pause, next, previous, brightness. |
| **Mouse** | Scroll up, down or sideways, or click a button. |
| **Profile (Profilo)** | Switch to the next, previous or a chosen profile. |
| **Timer** | Start, pause or reset the timer or Pomodoro. |
| **None (Niente)** | The slot does nothing. |

### Shortcuts

Press **Record (Registra)** and type the combination on your keyboard, or write it by hand, for example `PRIMARY+SHIFT+P`.

- **PRIMARY** means Ctrl on Windows and Linux and Cmd on Mac, so the **same profile works on every system**. Recording turns Ctrl/Cmd into PRIMARY for you (switch "Works on Windows, Mac and Linux" off to keep exactly what you type).
- Other modifiers: `CTRL`, `SHIFT`, `ALT`, `GUI` (the Windows key or Cmd).
- Keys are written by name: letters `A`–`Z`, digits `0`–`9`, `F1`–`F24`, `ENTER`, `ESC`, `TAB`, `SPACE`, `BACKSPACE`, `DELETE`, `UP`, `DOWN`, `LEFT`, `RIGHT`, `HOME`, `END`, `PAGEUP`, `PAGEDOWN`, `GRAVE` and so on. See the [cheatsheet](cheatsheet.md).
- Shortcuts send **physical keys**: they do not depend on your keyboard layout.

### Text

Types up to **120 characters**. Unlike shortcuts, text depends on the **keyboard layout** of the computer, because the same character is typed with different keys on different layouts. Set it in **Settings → Keyboard layout** (US, Italian Windows, Italian Mac). A character the selected layout cannot type is skipped (on the Italian Mac layout the characters ~ \ | ` and € are not available).

### Sequences and macros

A sequence runs its **steps** one after the other. Each step is a shortcut, text, media, mouse, profile or timer action, or a **Pause (Pausa)** of 0 to 5000 ms. Up to **24 steps** per sequence and **64 per profile**.

**Repeat** (the *Repetition* menu):

| Option | Behaviour |
|---|---|
| **Once** | Runs one time. |
| **Repeat N times** | Runs the steps 2 to 255 times. |
| **While the key is held** | Repeats until you release the key (it stops straight away, even mid-round). |
| **Start and stop (toggle)** | Starts on the first press and stops on the next press of the same key. |

Rounds are 20 ms apart. Only **one macro runs at a time**: pressing another key meanwhile does nothing.

> **Safety.** A repeating macro never locks the pad. It is stopped by: **pressing the knob**, **any profile change** (including saving that profile from the web app), the live test, and the computer going to sleep. With *Run on release* and with double/triple tap, *While held* runs once, while *toggle* and *repeat* work as usual.

**Recording a macro.** In a sequence, **Record a macro (Registra una macro)** captures what you type on the computer keyboard, pauses included, and turns it into steps: text typed in one go becomes one *Text* step, Enter, arrows and shortcuts become *Shortcut* steps, and pauses of 100 ms or more become *Pause* steps. New steps are added at the end. Some browser shortcuts (like Ctrl+W) may not be captured.

### Media

*Volume up, volume down, mute, play/pause, next track, previous track, brightness up, brightness down.* Works on the computer's media keys.

### Mouse

Scroll up or down, scroll sideways, or click the left, right or middle button. Handy on the knob for scrolling, or on a key for click and repeat.

### Profile

Switch to the **next**, **previous** or a **specific profile**. The switch happens at once, or as soon as a running macro has finished.

### Timer

*Start/pause*, *start*, *pause* or *reset*, on the pad's timer: see [Timer and Pomodoro](#timer-and-pomodoro).

## Timer and Pomodoro

The pad has its own **timer**. It keeps counting while the computer is locked or asleep.

Open it with **Menu → Timer**, or control it from a key with the **Timer** action (the *Focus* profile in the library has ready-made keys).

- **Choose.** On the Timer page, turn the knob to pick **Pomodoro** or a countdown (1, 2, 3, 5, 10, 15, 20, 25, 30, 45, 60 or 90 minutes, plus your own, see below).
- **Start, pause, resume.** Click the knob.
- **Cancel.** With the timer **paused**, turn the knob. Or **long press** at any time: it cancels the timer (a second long press, when idle, goes back to the menu).
- **Leave the page.** With the timer running, turning the knob does nothing (so you cannot cancel it by mistake). **Press and turn** the knob (the selector) and release to go to Home. The timer keeps running.

**Pomodoro** alternates **25 minutes of focus** and **5 minutes of rest**, with a **15-minute break** after four focus phases. It moves from phase to phase by itself and runs until you cancel it.

**While a timer runs**, Home shows a ring around the edge that shrinks (and the time at the bottom). The **screensaver does not start**, and after a while without input the pad returns to the **Timer page**, so you can read it from a distance. Keys keep working on that page.

**When time is up** a countdown shows **Time!** with a red ring, and the display wakes up if it was dark. Press any key or the knob to dismiss it (a key still does its normal action). Pomodoro shows a short *Break* or *Focus* message at each change.

**Your own timers.** Need exactly 4 minutes? In **Settings → Custom timers (Timer personalizzati)** add up to **6 durations** (from 5 seconds to 12 hours, in minutes and seconds). They are added to the knob's list on the Timer page, in order of length, next to the standard ones: with a 4:00 timer saved, turning the knob goes 1:00, 2:00, 3:00, **4:00**, 5:00... You can delete them from the same list.

A key's Timer action can *start/pause*, *start*, *pause* or *reset*, and can use the timer chosen on the pad, the **Pomodoro**, or a **fixed countdown** you set (up to 12 hours). Colours are set in the settings. A power cycle resets the timer.

## Icons and colours

### Built-in icons

Profiles and keys can use any of the **19 built-in icons** (keyboard, bug, play, pause, step over/into/out, stop, breakpoint, media, window, code, home, settings, edit, copy, star, volume, terminal).

### Your own icons

Click a profile's icon (or *Add icon* on a key) and choose **New (Nuova)** to make an icon from:

- an **image** (PNG, JPEG or WebP), an **SVG**, or
- an **emoji** or a few letters of **text**.

The creator shows a live preview on a round display. You can **zoom** and **move** the picture, and choose how the pad draws it:

- **Single colour (A tinta)**: only the shape, painted in the colour of the key or profile, like the built-in icons. Best for logos and symbols. For images you can take the shape from the transparency, the light parts or the dark parts.
- **Full colour (A colori)**: the original colours. Best for emoji and pictures.

Icons are stored on the pad at **48 × 48 pixels**, up to **32 icons**, and are kept when you update the firmware. They are shared between all keys and profiles. Name an icon with letters, digits, `-` and `_` (up to 12). Saving with the same name **replaces** the icon; the bin on an icon removes it (profiles that used it fall back to the keyboard icon). Your files never leave your computer.

### Key icon and colour

Each key can have its own **icon** and **colour** (*Look on the pad's Map*). On the map you see when you **hold the knob**, the key shows the icon above its label and tints its cell in the chosen colour.

### Screensaver and colours

In **Settings** you can personalise what the display shows at rest and the timer's colours:

- **Screensaver**: *Pad logo* (the nine keys, with your text), *Icon* (any icon, or the profile's), *Text* (up to 12 characters) or *Black*. Choose the **colour** and the **intensity** (5–60%): the module has no backlight control, so the screensaver is just drawn dark, and a low value keeps it quiet in the dark.
- **Timer colours**: work and countdown (default: the profile colour), rest (green), time up (red).

## Settings reference

### Settings in the web app

Open **Settings (Impostazioni)** from the pad menu in the top right.

| Setting | What it does |
|---|---|
| **Operating system** | Windows, Mac or Linux: what **PRIMARY** means (Ctrl or Cmd). The web app shows the pad's setting next to *Collegato* at the top (in amber with a warning sign when it differs from the computer you are using) and, when you connect, **offers to switch it** if the two differ. |
| **Keyboard layout** | US, Italian Windows or Italian Mac: used when typing **Text**. |
| **Display rotation** | 0° or 180°, if you mounted the display upside down. |
| **Display off after** | When the screensaver starts: never, 1, 2, 5, 10 or 30 minutes. |
| **Knob long press** | How long to hold the knob to go *back* in menus (default 600 ms). The map on Home appears after about 0.5 s. |
| **Key long press** | How long a key is held before its *Hold* action (default 400 ms). |
| **Combo time** | Window for two keys to count as a combo (default 50 ms). |
| **Time between taps** | Window for double and triple taps (default 200 ms). |
| **Message duration** | How long the display keeps the name of the key you pressed, the key detail (hold the knob and press a key) and the line under the map: 0.5, 1, 2 (default), 3 or 5 seconds. Also on the pad: Menu → Settings → *Messages*. |
| **Return to Home after** | Seconds of inactivity before other screens go back to Home (default 30, or never). |
| **Invert knob direction** | Swaps clockwise and counter-clockwise. |
| **Custom timers** | Your own countdowns for the Timer page (up to 6). |
| **Screensaver**, **Timer colours** | See above. |

The settings are stored on the pad.

### Settings on the pad

**Menu → Settings**: turn to move, click to edit a row, turn to change the value, click to confirm, long press to go back. The rows are: Operating system, Keyboard layout, **Off** (screensaver time), **Rotate**, **Auto home**, **Statistics**, **Update FW** and the firmware information.

**Statistics** has three pages (turn the knob): **Time** (this session, total power-on time, power-ups), **Usage** (key presses, busiest key, knob steps and clicks, profile changes) and **Keys** (a heat map of the nine keys). Numbers are saved every ten minutes or so.

## Firmware update

New versions add features and fix bugs. You can update from the web app, **choosing the version directly from the releases on GitHub**: no download needed.

1. Put the pad in **update mode**, in any of these ways: hold the **knob** while you plug in the USB cable; or **Menu → Settings → Update FW** and click twice ("Sure?"); or press the **BOOTSEL** button on the Pico while plugging in.
2. In the web app open **Firmware** (from the menu at the top right, or from the welcome page) and choose the version. The last five releases are listed.
3. Press **Write to pad (Scrivi sul pad)** and choose the device. When it finishes the pad restarts by itself.

If you prefer, download the `.uf2` file and drag it onto the **RPI-RP2** drive that appears when the pad is in update mode.

Your profiles, settings and icons are kept. If the web app and the firmware speak **different protocol versions**, the web app tells you and offers to put the pad in update mode.

## Troubleshooting

| Problem | What to try |
|---|---|
| The browser cannot connect | Use Chrome, Edge or Opera **on a computer**. Safari and Firefox cannot talk to the pad. |
| The pad is not in the list | Check the cable (it must carry data), try another port, and make sure no other program uses the pad's serial port. |
| "The pad is not responding" | Unplug and plug the pad again, then reconnect. If it keeps happening after an update, note which action triggers it. |
| Shortcuts do the wrong thing on Mac | Set **Operating system → Mac** in the settings, and use **PRIMARY** instead of Ctrl in shortcuts. |
| Text is typed with wrong characters | Set the correct **Keyboard layout**. A character the layout cannot type is skipped. |
| A key keeps pressing by itself | Press the **knob**: it stops every repeating macro. Then check the key's *Repetition* setting. |
| A key seems slow or lags | Keys with **Double/Triple** wait 0.2 s, and keys in a **combo** wait 50 ms. Remove those actions or shorten the times in the settings. |
| Rotation goes the wrong way | **Settings → Invert knob direction**. |
| A custom icon shows as a keyboard | The icon was removed from the pad or never saved. Create it again. |
| I want to start over | **Backup and restore → Restore factory profiles**. This replaces your profiles with the five original ones (icons are kept). |
| The pad shows a storage error when saving | Update to the latest firmware and save again. |

## Limits

| Item | Limit |
|---|---|
| Profiles | 16 |
| Profile name / key label | 16 / 10 characters |
| Combos per profile | 6 |
| Text action | 120 characters (512 in total per profile) |
| Steps in a sequence / per profile | 24 / 64 |
| Pause step | up to 5000 ms |
| Repeat | 2 to 255 times |
| Profile file size | 4 KB |
| Custom icons | 32, each up to 48 × 48 pixels |
| Countdown in a key's Timer action | 1 second to 12 hours |
| Custom timers in the Settings | 6, each 5 seconds to 12 hours |
| Share link | about 8000 characters |

## Web app labels

| Italian | English |
|---|---|
| Collega il pad | Connect the pad |
| Prova senza il pad | Try without the pad (demo) |
| Salva sul pad | Save to pad |
| Modifiche non salvate | Unsaved changes |
| Annulla | Undo (discard changes) |
| Nuovo | New |
| Impostazioni | Settings |
| Backup e ripristino | Backup and restore |
| Firmware | Firmware |
| Scrivi sul pad | Write to pad |
| Test dal vivo | Live test (the pad reports keys but sends nothing) |
| Tocco / Doppio / Triplo | Tap / Double / Triple |
| Lunga | Hold |
| Con manopola | With knob (Fn) |
| Combinazioni | Combos |
| Manopola | Knob |
| Orario / Antiorario / Click | Clockwise / Counter-clockwise / Click |
| Scorciatoia / Testo / Sequenza | Shortcut / Text / Sequence |
| Profilo / Niente | Profile / None |
| Registra / Registra una macro | Record / Record a macro |
| Pausa | Pause (delay) |
| Ripetizione | Repetition |
| Esegui al rilascio | Run on release |
| Durata dei messaggi sul display | Message duration |
| Ritorno alla Home dopo | Return to Home after |
| Inverti il verso della manopola | Invert knob direction |
| Nuova icona / A tinta / A colori | New icon / Single colour / Full colour |
| Aspetto sulla Mappa del pad | Look on the pad's Map |
| Anteprima del display | Display preview |
