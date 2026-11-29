# The rooms package

## One standard menu (2026-11-29)

The owner, while five prototypes were being promoted to the public Samples
gallery: "polish some of the menus to make it clear how to play or use the
lobby", then "we should maybe standardize the menus so they all look the same
(makes it easy to pickup and test)", "we should have the copy invite link
thing, this is on the web" and "could we make these games mobile friendly?".
So the package's pages are the one menu of every game that lists it, and say
enough for a stranger with nobody to ask. That the menus are one and the same
is the owner's; the pages' layout, words and look, and the names below, are
Claude's picks. It replaces what the sections below say of the pages' look
("in whatever theme the game sets"), of the title's **Play** and of the Menu
button's corner.

- **What a game says of itself is functions it overrides,** beside `Title()`
  and `Tagline()`: `Players()` ("1 to 4 players"; nothing by default),
  `PlaysAlone()` (true; false leaves **Play alone** out, makes **Host a room**
  the filled button and has the title's last line say it takes friends) and
  `HowToPlay()` (lines with `\n` between them, the goal first, then a control a
  line; "" by default, and then nothing offers How to play).
- **The title** is the name at 36 px, the tagline, who it's for, then **Play
  alone** (filled with the look's accent), **Host a room**, **Join a room**,
  **Settings**, and a quiet line on playing with friends, which gives way to
  `lobby.message`. How to play is beside the buttons where the screen is at
  least 800 by 560, under its own heading, and behind a **How to play** button
  otherwise (`Page.Help`, `HelpPage`, `ShowHelp`, `LeaveHelp`,
  `Lobby.helpFrom`). The room's page always has the button, so it's a press
  away during a match.
- **The room's page** has "Room code" over the code at 34 px, the copy button
  (**Copy the invite link** where `session.invite` is a link, as on the web,
  **Copy the code** elsewhere, as before), a quiet line on what to do with it
  ("Send the link to a friend: opening it joins this room." / "Send the code to
  a friend: they type it under Join a room."), who has each seat ("Player 2:
  waiting for a friend" for an open seat of an open room; one line, "1 of 8
  players here", past four seats), **Play** or **Resume** filled, then New
  game, Bots, How to play, Settings and Leave.
- **A screen under 600 px high** (`TIGHT`, a phone on its side) gets each
  page's shortest form: no players line or friends line on the title, a 26 px
  name; on the room's page no caption or sentence, the seats in one line, and
  the lesser buttons side by side. Measured at 780 by 390: both fit.
- **Sentences wrap** (`Words(text, quiet, width)`, `Wrapped`): broken at
  spaces to `min(screen - 72, 340)`, drawn with `GUI.Draw` into a
  `GUILayout.Reserve` at 1.45 line height, as a label a line was twice as
  airy. Quiet text is the look's text at 62% alpha. `Words` and `HelpLines`
  measure with the look's size and font.
- **Every page is one width** (`Wide()`: a zero-height `Reserve` of
  `min(screen - 72, 340)` under its heading; the owner, of the "Playing alone"
  page, which was as wide as its longest button: "very thin, maybe we need a
  min width to avoid it looking comically thin?").
- **Inside the safe area** (2026-11-29, later): the pages are modals, which the GUI places inside
  `Screen.safeArea`; their text's width, the title's two columns and the short form go by the safe area's size, and
  the Menu button's default is its top right corner.
- **One look,** `Look()` (radius 8, padding 20, spacing 8, text 17): `Pages`
  wraps every page and the Menu button in `GUI.Theme(Look())`, so a theme a
  game sets for its own widgets no longer reaches them, and a game that wants
  another look overrides `Look()`. `Primary()` is that look with the accent as
  the button's fill.
- **The Menu button's default place is the top right corner**
  (`Rect(screen.x - 92, 8, 84, 36)`): the bottom of a screen is a game's hints'
  and a phone's thumbs', and four of the five demos had moved it there
  themselves. Towers and Sumo override it back to the bottom left, which
  their HUDs are laid out around.
- **A gamepad's Start opens the menu in a match,** as Escape does: a player
  with a pad alone had no way to it (found moving GRAVEWAKE onto the menu).
- **`ShowRoom(lobby)`** is what the Menu button does, as a call: a game that
  claims the keyboard in play reads Escape itself (Inside Out set `lobby.page`
  and `lobby.resume` by hand).
- **A game that needs friends** (`PlaysAlone()` false) keeps its title up at
  Escape, which went into its closed match, and its room's page with no room
  is headed "No room yet", not "Playing alone".
- **The Menu button in a match is the pointer's alone** (`MenuPressed`: a
  control that takes no focus, `GUI.Control(rect, false)`, drawn in the look;
  until the GUI had those it called `GUI.ClearFocus()` when Tab handed it the
  focus). As a `GUI.Button` it took the focus at Tab, and a widget
  with the focus has the keyboard: in FOLDLINE, whose Tab is the other body,
  Escape then only dropped the focus. Checked in Two Forks with a script: Tab
  changes chef, no focus shows, Escape opens the room's page.
  Its target is 44 px high at the least, around the 36 px that's drawn.
  It answers any finger since the GUI does (`notes/gui.md`, Every finger): a
  tap on it with a thumb resting on the game's stick opens the menu.
- Tag, Towers, Sumo and Two Forks say their tagline, players and how to play;
  Tag and Two Forks lost their own Menu button overrides. The prototypes'
  repository records each of its games' move onto the menu in that game's
  note.
- Not changed: what the buttons do, `Lobby`'s other fields, `Begin`, the
  session events, and `packages/lobby`, whose menu is its own.
- Tests: `tide_rooms_lobby`'s finger test no longer taps a fixed place: it
  takes the mouse down the page to the panel's first line and its first
  button, wherever the page puts them. `tide_rooms_lobby`, `tide_rooms_pages`,
  `tide_lobby_menu`, `tide_lobby_own`, `tide_lobby_beside_rooms`,
  `towers_tests`, `sumo_tests` and `two_forks_tests` pass on native debug and
  web release. Looked at with no window in Two Forks at 1280 by 720, 390 by
  780 and 780 by 390 (title, room, how to play, play by touch), and the titles
  of Towers, Sumo and Tag at 1280 by 720.

Web invite readiness (2026-10-22): the platform now leaves `Session.invite`
empty until the relay confirms its host's room. `RoomPage` already disables
copying an empty invite, so no package code changed; the early room code can
remain visible. The delayed-registration reproduction and browser regression
are recorded in `notes/webrtc-and-rooms.md`.

Build notes, moved here from `AGENTS.md` as they were: what's built, what code relies on, the tests and the measurements. `AGENTS.md` has the rules every session needs and the index of these files. The headings below are that file's sections as they were, and "see <Section>" names one of them: the index says which files each is in. What a note calls "below" or "above" may be in another of these files now: search `notes/` for its name.

## Packaging and releases

### Rooms

The menu that comes with tide (the owner asked for it 2026-10-07: "a starting menu for games to quickly get up and running", so a game has host and join "but just focus on the game until I need to re-design that part"; that it's a package a game lists, and that Towers, Sumo and the samples use it so an issue is fixed everywhere, are the owner's; the rest is Claude's picks, in the package's `README.md`): `packages/rooms/`, namespace `Rooms`, a page of Tide and no C. A game lists `rooms` in its `tide.packages` and opens on a title page (its name, Play, Host a room, Join a room), has a page to type a room's code into (Enter joins), the room's page (the code and Copy, or Invite friends for a match that's closed; who has each seat, when the game says; Resume, New game and Bots on/off when it says; Leave the room), and a Menu button in the match, which Escape opens too. Its design is the one Towers' and Sumo's lobbies had (see The physics games), and `rooms.tide` says what a game reads of it. What code relies on:

- **It's drawn over a live match:** `Main` stays the match's, and the match runs behind the title. A machine told which match to be in (`--host`, `--join`, `?host`, `?join=`) has no page in its way (`Begin` decides once, `lobby.started`); `Disconnected` puts a machine back on the title, in a match of its own, with a line that says why; `Connected` closes a page for a machine that was joining.
- **The pages are modals of the GUI's own widgets** (`GUILayout.Modal`), in whatever theme the game sets, with no drawing of the package's: so they're over everything the game draws whatever its layers (a package's view can't name the game's `Layers`, and its views run first, as a package's files compile first), and the devices are the GUI's while a page is up, which hides them from the input's `Sample` and the game's views with no claim. Back (Escape, a gamepad's east button) closes the modal on top, which the view reads as its page's own way out (`open`, a local set true each frame: Join goes to the title, and the title and the room into the match); a page that follows another in the same frame is drawn then, so nothing flickers. `Lobby.playing` says the player's hands are on the game: no page is up, the match is here, and the pointer that pressed the last page's button is let go (a key that clicked it is the GUI's until it's let go, by the GUI's own rule).
- **What a game says and hears is fields of `Lobby`:** `seats`, `manned`, `mine`, `bots`, `offersNewGame` and `offersBots`, which a view of the game's writes each frame (the game's views run after the package's), and `newGame` and `toggleBots`, true for the frame a button was pressed in, which `Begin` clears the frame after: a game sends its own commands from them, as the package knows none of a game's commands. Nothing of a game's match is in the package.
- **Three functions are `virtual`,** for the game to `override`: `Rooms.Title()` (`Application.title`), `Rooms.Tagline()` and `Rooms.MenuButton(screen)` (the bottom left corner: the stats' is the bottom right).
- **Two things the engine gained for it** (2026-10-07), as a package can name nothing of the game's: `Session.Start()` with no scene starts a match in `Main` with its defaults (`check_session_call`, an error where `Main` is local), and `Application.title` is the game's `title` setting, or the program's name (`tide_game_title` in the generated `.c`, only in a game that reads it: `program.uses_title`). Both are documented (`docs/multiplayer/matches.md`, `docs/spec.md`) and tested (`tidec_e2e_session_main`, `compiler/tests/errors/session_start_local_main.tide`).
- **Each page is a `virtual` function** (the owner, 2026-10-11, of customizing a package's UI: "i think the `override on page` idea is good and I like it"; the names and shapes are Claude's picks): `TitlePage(session, lobby)`, `JoinPage(session, lobby)`, `RoomPage(session, room, lobby)` and `SettingsPage(lobby)`, which the `Pages` view calls for the page that's up, in the order the pages' blocks had (Settings, Join, Title, Room: a page that follows another in a frame is drawn then). `Pages` keeps its name, as games order their views by it (`[Before(Rooms.Pages)]`). What code relies on:
  - **What a button does is a function each** (`Play`, `Resume`, `Host`, `Invite`, `ShowJoin`, `Join`, `LeaveJoin`, `ShowSettings`, `LeaveSettings`, `CopyInvite`, `CopyCode`, `Leave`), which the package's own pages call, so a game's page keeps the flow without knowing `Lobby`'s fields.
  - **The calls ask the session themselves** (`Session.Open`, `Join` and `Start`, `Clipboard.Copy`), as functions can since 2026-10-11 (`notes/language.md`). The first version, the same day, had them set a `Lobby.ask` that `Pages` did, as functions couldn't yet: that's gone. `RoomPage`, `CopyInvite` and `CopyCode` are still handed the room's code and invite, as a function can't read `session.room` or `session.invite`.
  - **An override has the parameters of what it replaces,** so a page of the game's gets `Session` and `Lobby` and nothing else. One that needs the game's own state or `Devices` is a view of the game's that draws when `lobby.page` is that page, with the package's page overridden by an empty body. Documented so.
  - The pages' behavior is what it was: `tide_rooms_lobby` passed unchanged, and every game that lists `rooms` built with no change (none of the new names clashed under `using Rooms;`).
  - Validation on Windows, with `tide eject`: 2,082/2,082 native and 2,054/2,054 web debug tests, and the docs production build.
  - `tide_rooms_pages` (`test/pages.tide`, `pages_test.c`): a game whose title is an override with buttons of its own, and whose settings are its own view; the override is what's drawn (no modal), its buttons take the menu where the package's would and ask the session what they would, its own view's button asks the same way, and the room's page is the package's still.
- **Outgrowing it is `tide eject rooms`** (see `notes/cli-and-packages.md`), which was copying `rooms.tide` out of the installation by hand: it's written with nothing a game can't use.
- Tests: `tide_rooms_lobby` (`packages/rooms/test/`: where the pages leave a machine by how it started, what each button asks of the session, driven by the keyboard as a player would, what the game reads, and a finger's tap on Play with the mouse resting on the title, which was lost: see `notes/gui.md`); Towers' and Sumo's tests of their lobbies, which read `local.Rooms_Lobby`; the docs' page under Matches (A menu that comes with tide).

- **Volume settings (2026-10-09):** Settings on the title and room opens `Page.Settings`, a modal with a Volume slider from 0 (mute) to 1 (full volume). Back or Escape returns to `Lobby.settingsFrom`, the menu that opened it. `Lobby.volume` starts at 1 and belongs to local state, so it survives starting, joining and leaving matches while the game is open; it is not saved between program runs. `Volume` applies it every frame, including play and joining, because audio bus gains reset each frame. `Audio.SetVolume(Sound { }.bus, lobby.volume)` selects the default sound's master bus, with the game's own `[Bus]` enum type when present, so the package declares no buses and needs no runtime API of its own. Games' later views can still set bus gains themselves. The settings page uses the same modal/input rules as the other menus; no match commands are sent by its controls. Integration tests cover keyboard navigation and actual frame gains with a namespaced game bus enum; compiler audio fixtures cover default sounds with and without a bus enum. Full native and web builds passed, with 2,009/2,009 native tests and 1,981/1,981 web tests; the docs production build passed. Scripted Towers captures were inspected at 1280 by 720 and 390 by 780, with the settings modal fitting both sizes.

- **The invite (2026-10-21):** the room's page copies `session.invite` (`CopyInvite(lobby, invite)`, new), so on the web a player hosts, copies a link and sends it, and opening it joins the room (`?join=`, which the package already obeyed: `Begin` leaves a joining machine on the Join page's wait). The button says **Copy the invite link** where the invite is a link (`invite != room`) and **Copy the code** where it's the code (desktop, Android); the label above it still shows `Code K7QF2M`. `RoomPage` is `RoomPage(session, room, invite, lobby)` now, as a function can't read `session.invite` either: a game's override takes the new parameter (Inside Out's empty one in tide-prototypes changed with it). `CopyCode(lobby, room)` stays, for a page that offers both. The local behind "Invite friends" was renamed `asked`, as `invite` is the parameter. Test: `rooms_copies_the_invite` (the code with no link, a host's link, nothing while the room has no code). Engine side: `notes/webrtc-and-rooms.md`, Session.invite.

Confirmed-presentation ABI integration (2026-10-11): the page override fixture supplies NULL/1 for confirmed previous/fraction, preserving its single-world GUI behavior. It is covered by the merged full native/web suites recorded in notes/testing.md.
