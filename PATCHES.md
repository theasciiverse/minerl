# Changes from upstream

This is the Asciiverse edition of [MineRL](https://github.com/Whales/minerl)
by Whales (2014), GPL-2.0 (`LICENSE`). Upstream is the `upstream` remote;
the `asciiverse` branch starts from upstream's `master` (its 28 commits,
last on 2014-03-31) and finishes the game. VISION.md says what Whales
meant and which choices were made without him.

## The game (commit "A whole game", 2026-11-15)

- `tiledata.h`, `globals.cpp`, `map.cpp`: stone (from depth 28, more with
  depth), silver, gold, ruby, diamond, bedrock walls and floor, rope, and
  the Heartstone in a cave at the bottom.
- `player.cpp`: falls of five tiles or more hurt; out of stamina
  underground, effort costs health; `take_damage` records the cause;
  `dead()`. The sword does three damage per level, kills are counted and
  reported.
- `map.cpp`: monsters come out near you, worse the deeper (cockroaches and
  worms, termites below depth 23, goblins below depth 48); boulders landing on you
  hurt; dynamite (`Bomb`, fuse, `explode`); rope let down a shaft
  (`add_rope`); messages drawn without stopping the game (they waited for
  Space); saving and loading the claim.
- `monster.cpp`: goblins (dig with tools, carry off ore); termites eat
  rope; bites are reported.
- `main.cpp`: a title screen, help, the crossbow (f), dynamite (d), rope
  (r), a supply counter for all six supplies, the HUD's health, depth,
  cash and goal lines, winning by bringing the Heartstone up, death and a
  run summary, scores, saving (S, every 25 turns, Continue).
- Fixed: two loops that read an uninitialised key (`ch`) before the
  first input.
- Fixed (`window.cpp`): popups measured their width with the colour tags
  counted, so a long coloured message could open off the screen and never
  show; measured on the plain text now, at most 80 wide.

## Worms' tunnel systems (1.0 work)

- `monster.cpp`, `monster.h`: `Monster::tunnel` and its planning. A worm
  away from you digs galleries out from its nest, winding around ore,
  stone and boulders, keeping out of spots it would drop from, branching
  off earlier galleries and hollowing small chambers, within its home
  ground and a digging budget; then it wanders its own tunnels. It eats a
  cell of dirt in one bite and rests (its `dig_delay`), and leaves a brown
  burrow (`,`); boulders over a burrow come down as they do over yours. A
  walk that goes nowhere (Whales' path rules let worms "climb" where they
  then fall back) is given up after a few turns.
- `map.cpp`: worms go back to tunnelling when they are not after you;
  `generate` places five to seven nests between depths 12 and 58 and lets
  the worms dig for 1,200 turns before the claim opens.
- Saves are version 2 (the worms' nests, budgets, plans and branch
  points); version 1 saves still load.

## The view (1.0 work)

- `main.cpp`: the mine takes the whole terminal beside the 20-column HUD
  (it was 60x24) and follows a resize; the title, shop, supply counter
  and end screens stay 80x24, centred on a bigger terminal and redrawn
  after a resize.
- `map.cpp`: the view stops at the claim's edges instead of showing the
  void beyond them, and a view wider or taller than the claim shows it
  centred. Monsters are drawn only on ground you have seen: a big view
  showed every worm in the claim through solid rock.
- `window.cpp`: `panel_origin` and `blank_screen`; popups and the help
  are centred on the terminal (they assumed 80x25).

## Gamepad (1.0 work)

- `gamepad.cpp`, `gamepad.h` (new): the pad on Linux through the kernel's
  joystick interface (`/dev/input/js0` to `js7`), with no library, so the
  static musl build keeps working (Alpine needs `linux-headers` to build
  it). Only devices with gamepad or joystick buttons are taken, so a
  graphics tablet is left alone; a pad plugged in or out while the game
  runs is noticed; the driver's button and axis maps say which button is
  which. `MINERL_JOYSTICK=path` picks the device by hand (a path that is
  not a device gets the Xbox pad's order, which is how it is tested: a
  FIFO fed recorded events). The stick and the d-pad are the arrow keys
  and repeat while held; the buttons come out as `PAD_` codes. No pad on
  macOS yet.
- `window.cpp`: `input()` waits on the keyboard and the pad together
  (`poll`, no busy loop); popups and the help close with A or B, and the
  help pages with the shoulder buttons.
- `main.cpp`: in the mine A puts down a ladder (on the surface it opens
  the shop), B a support, X fires the crossbow, Y lets down rope, LB or LT
  lights dynamite, RB or RT waits, Start shows the help and Back saves
  and quits. The title screen, the upgrades and the supply counter have a
  cursor for the stick (or the arrow keys) with A or Enter to choose and B
  to go back, X buying five supplies and Y switching between the two shop
  screens; the help lists the pad. Pad events and what they meant are in
  the session log.

## Folders and logging

- The screens (`cuss/`) are read beside the program, wherever it starts;
  the save, scores and log go to `$XDG_STATE_HOME/minerl` (or
  `~/.local/state/minerl`, or Application Support on macOS).
- `MINERL_LOG=1` writes every key with the turn, position, stamina,
  health and cash to `minerl.log` there.

## Windows (x64 and ARM64)

Built in MSYS2 with clang (UCRT64 for x64, CLANGARM64 for ARM64) against
PDCurses 3.9 in the Windows console, linked statically
(`asciiverse/win-pdcurses.sh` pins it), as `minerl.exe` in
`minerl-<target>.zip`. What had to change, all under `_WIN32`:

- `window.h`, `color.cpp`: upstream's Windows branch included
  `catacurse.h`, a GDI window that is not in this tree and not a terminal;
  it is now asked for by `CATA_WINCURSE`, which nothing defines, so Windows
  uses curses like the others.
- `window.cpp`: no gamepad and no `poll()` on Windows, so the key wait is
  a plain curses read there.
- `main.cpp`: the program's folder comes from `GetModuleFileNameA()`
  (declared by hand: `<windows.h>` defines `interface`, a name the game
  uses), folders are made with Windows' one-argument `mkdir()`, and the
  save, scores and log go to `%APPDATA%\minerl`.

## Packaging (new files)

- `asciiverse/win-pdcurses.sh`: PDCurses 3.9 for the Windows build,
  pinned by its commit.
- `asciiverse/build.sh`, `asciiverse/package.sh`, `asciiverse/README.txt`,
  `asciiverse/record.sh` and the preview `asciiverse/minerl.cast`.
- `.github/workflows/release.yml`: static Linux (Alpine, musl, x86-64 and
  ARM64) and macOS (Intel and Apple silicon) archives and SHA256SUMS on a
  tag.

- **A closed terminal ends the game**: every key read goes through
  `checked_getch()` (`window.cpp`, put in place of `getch()` by
  `window.h`). When `getch()` returns ERR and the terminal is gone, it
  restores the screen and exits. Before, a game that lost its terminal
  without a hangup signal (started with setsid or nohup, for example)
  spun at full CPU for ever.
