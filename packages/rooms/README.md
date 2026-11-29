# Rooms

The menu a game opens on, and the way back to it from a match, so a game is playable with friends before it has a menu of its own, and every game that lists it has the same one: a title page (the game's name, what it is, who it's for, Play alone, Host a room, Join a room, and how it's played), a page to type a friend's code into, the room's page (its code, and the invite to copy: on the web a link that joins the room, elsewhere the code; what to do with it, who's in it, Resume, How to play, Leave), volume settings and a Menu button in the match (Escape and a gamepad's Start open it too). It's a page of Tide, with nothing a game couldn't write itself.

The docs say how it's used: https://tide-engine.dev/packages/rooms

## Using it

A game lists it in its `tide.packages`:

```
rooms
```

That's all a game needs. `Main` stays the match's scene: the match runs behind the title, **Play alone** closes the menu, **Host a room** opens the match to others and **Join a room** leaves it for someone else's. On the web, the room's page copies an invite link (**Copy the invite link**): the page's address with `?join=` and the room's code, which joins the room when a friend opens it. Elsewhere it copies the code (**Copy the code**), which a friend types into **Join a room**. Either way a line under the button says what to do with it. A game started with `--host` or `--join`, or a page opened with `?host` or `?join=`, has no menu in its way. The pages are the GUI's own widgets, in the package's own look whatever theme the game sets for its widgets, and the devices are theirs while a page is up.

The pages have a shorter form on a screen as short as a phone on its side (under 600 pixels high), and how to play goes beside the title's buttons only on a screen at least 800 pixels wide and 560 high.

**Settings** on the title or room's page opens a **Volume** slider for this machine's audio. It starts at full volume (`1`), goes down to mute (`0`) and applies as it changes. **Back** or Escape returns to the page it came from. The volume stays through starting, joining and leaving matches while the game is open; it resets to full volume when the game restarts.

What a game reads of it is the local singleton `Lobby`, through `using Rooms;`:

```csharp
using Rooms;

input Controls
{
    bool jump;

    Sample(Devices devices, Lobby lobby)
    {
        jump = lobby.playing && devices.keyboard.space.down;
    }
}

view Hud(Lobby lobby)
{
    if (lobby.page != Page.Playing) return;
    ...
}
```

- `playing`: the player's hands are on the game. No page is up, the match is here, and the press that closed the last page is let go.
- `page`: `Playing`, `Title`, `Join`, `Room`, `Settings` or `Help`, for a HUD that hides under a page.
- `volume`: this machine's audio volume, from `0` (mute) to `1` (full volume), initially `1`.

What a game may tell the room's page, each frame, from a view that takes `mut Lobby`:

- `seats`, `manned`, `mine`, `bots`: how many seats to list, which have a player (a bit each), this machine's player's, and whether bots have the rest.
- `offersNewGame` and `offersBots` put **New game** and **Bots: on/off** on the page. Pressed, they set `newGame` and `toggleBots` for one frame, for the game to call its commands from. **Play alone** on the title sets `newGame` too: a game of this machine's own, from its start.

What the pages say of a game is functions it replaces with an `override`:

- `Rooms.Title()`: the game's name (its `title` setting, `Application.title`).
- `Rooms.Tagline()`: what it is, in a sentence, under the name.
- `Rooms.Players()`: who it's for, "1 to 4 players". Nothing by default.
- `Rooms.PlaysAlone()`: whether one player has a game. `false` leaves **Play alone** out, and the title says to host a room or join one.
- `Rooms.HowToPlay()`: how it's played, a line each with `\n` between them: what the game asks first, then its controls. It's beside the title's buttons on a wide screen, and behind **How to play** on a narrow one and on the room's page. Nothing by default, and then there's no **How to play**.
- `Rooms.Look()`: the pages' `GUITheme`.
- `Rooms.MenuButton(screen)`: where the Menu button goes (the top right corner of `Screen.safeArea`, clear of a phone's notch, as the bottom of a screen is the game's hints' and a phone's thumbs'). The pages, as modals, keep inside the safe area by themselves.

## Pages of your own

Each page is a function a game overrides to draw it its own way, keeping the others: `Rooms.TitlePage(session, lobby)`, `Rooms.JoinPage(session, lobby)`, `Rooms.RoomPage(session, room, invite, lobby)` (`session.room` and `session.invite`, which a function is handed), `Rooms.HelpPage(lobby)` and `Rooms.SettingsPage(lobby)`. What a page's buttons do is a call each: `Play`, `Resume`, `ShowRoom`, `Host`, `Invite`, `ShowJoin`, `Join`, `LeaveJoin`, `ShowSettings`, `LeaveSettings`, `ShowHelp`, `LeaveHelp`, `CopyInvite`, `CopyCode` and `Leave`.

```csharp
override void Rooms.TitlePage(Session session, mut Lobby lobby)
{
    if (GUI.Button(Rect(40, 200, 200, 48), "Play")) Play(lobby);
    if (GUI.Button(Rect(40, 256, 200, 48), "Play with friends")) Host(lobby);
    if (GUI.Button(Rect(40, 312, 200, 48), "Enter a code")) ShowJoin(lobby);
}
```

A page that needs more than those parameters is a view of the game's: override the package's page with an empty body, and draw yours from a view that returns unless `lobby.page` is that page. The calls work there too.

## Outgrowing it

`tide eject rooms` copies the package into the game, as `packages/rooms`, and points its line in `tide.packages` there. Change what you like: `tide upgrade` no longer updates it.

## Tests

`tide_rooms_lobby` (`test/`) runs the package with a small game, with no window: where the pages leave a machine by how it started, what each page's buttons ask of the session, driven by the keyboard, and what the game reads of it.
