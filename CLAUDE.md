# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Goal of this working copy

This is **not** a general Lords of Midnight development fork. The purpose of work in this checkout is to build a **screen-reader / TTS-accessible version** of the game. The graphical game uses a stylized bitmap font that defeats OCR, so accessibility is achieved *upstream of rendering*: tap the engine's prose strings (`TME_GetCharacterText`, `TME_LastActionMsg`, the `Describe*` family) and speak them, never scraping the screen. The chosen approach reuses the real `moonring` controller + engine and replaces the Axmol view with a text/speech `panelmanager` (see "Architecture — the model/view seam" below). Treat the model/view boundary as the thing to preserve and build against; the existing `panels/`/`ui/`/`landscaping/` view is what we are replacing, not extending.

## Current status of the accessibility work

A headless, windowless **proof + first building block** exists and works: `Source/skeleton_main.cpp`, built with `-DSKELETON=ON`. It boots `TME_Init` with no Director/GLView and runs an interactive "look" loop — announces the scenario ("The Lords of Midnight") and lord ("Luxor the Moonprince"), then takes stdin commands `l`/`r` (look left/right), `f` (move forward), `i` (repeat), `q` (quit), printing the engine's `CharLocation` prose each step. Turning and walking through Midnight as pure text is proven end-to-end via `tme_interface.h`, no graphics runtime.

Key decision already made and validated: **do NOT reuse `moonring`** — its constructor requires a live GL view (`resolutionmanager.cpp:59` dereferences `Director::getInstance()->getGLView()`), so it crashes headless. The frontend instead uses the engine + the graphics-free managers (`storymanager` for save/undo, `settingsmanager`) + a thin controller of our own.

**Build & run the skeleton:**
```
cd main\midnight\build.win32\midnight\vs_skeleton   (create if absent)
cmake ..\..\.. -G"Visual Studio 17 2022" -A x64 -DTME:string=LOM -DSKELETON=ON
cmake --build . --config Release --target midnight --parallel
bin\midnight\Release\midnight.exe        (type l/r/f/i/q, or pipe commands; also logs to skeleton_out.txt)
```

**Next step:** enrich the look loop to announce a location's *contents* — who/what is here and in front — via the engine globals `location_characters`, `location_strongholds`, `location_infront*` and `TME_GetCharactersAtLocation` (`tme_interface.h`). Then the lord-switch (select) screen, then night (`TME_Night` → `TME_LastActionMsg`), then TTS (Tolk on Windows).

## What this repository is

A faithful, cross-platform port of Mike Singleton's **The Lords of Midnight** and its sequel **Doomdark's Revenge** (and the unreleased **The Citadel**), built on the [Axmol](https://github.com/axmolengine/axmol) game engine (a maintained Cocos2d-x fork).

Most top-level directories (`lom/`, `ddr/`, `citadel/`, `all/`, `guides/`, `docs/`) are **game data and assets**, not code. The buildable application lives entirely under **`main/midnight/`**.

## Building (Windows)

Requires: Visual Studio 2022 ("Desktop development with C++" workload), CMake 3.31+, and the **Axmol SDK** with the `AX_ROOT` environment variable pointing at it (run Axmol's `setup.ps1` once; it persists `AX_ROOT`). Verified against **Axmol 2.11.3**.

A single CMake project builds either game, selected by the `TME` cache variable. From a build directory (e.g. `main/midnight/build.win32/midnight/vs_project/`):

```
cmake ..\..\.. -G"Visual Studio 17 2022" -A x64 -DTME:string=LOM
cmake --build . --config Release --target midnight --parallel
```

- `-DTME:string=LOM` → app target `midnight`; `-DTME:string=DDR` → app target `revenge`.
- The build defines `_LOM_` or `_DDR_`; scenario code is conditionally compiled on these.
- Output: `bin/<target>/Release/<target>.exe`, with a `Content/` folder (assets + game database) staged beside it. The exe needs `Content/` adjacent to run.

> **The repo's `docs/build_windows.md` is stale.** It says build `-A Win32` (32-bit) and install the "Game development with C++" workload. Use **`-A x64`** and the **"Desktop development with C++"** workload instead — Axmol 2.11.3 targets x64.

> **Axmol API drift:** this port lags the current Axmol API in places, so a fresh build against a newer Axmol may hit a handful of mechanical compile errors (e.g. event-callback signatures). Fix them in place against the installed Axmol headers under `$AX_ROOT/core`.

## Tests

Configure with `-DTESTS=ON` (see `main/midnight/tests/CMakeLists.txt`); this fetches Catch2 v2 and builds the app target *as* a Catch2 test runner instead of the game. Tests are BDD-style `SCENARIO/GIVEN/WHEN/THEN` (`tests/tests/*.cpp`) driven through reusable `tests/steps/*` helpers. Run a single test by passing a Catch2 name filter to the test exe, e.g. `midnight.exe "Continuing a story*"`.

> **Gotcha:** `tests/test.cpp` hardcodes an absolute macOS resource path (`/Users/chris/...`) via `setDefaultResourceRootPath`. To run tests on another machine, point that at a valid `Content`/Resources directory first.

## Architecture — the model/view seam

The defining feature of this codebase is a clean separation between a **graphics-free game model** and an **Axmol view**, joined by one façade. Understanding this requires reading across `Source/tme/`, `Source/system/`, and `Source/panels/`:

- **`Source/tme/` — "The Midnight Engine":** platform-agnostic game state and rules. It has almost no Axmol dependency (only `ax::FileUtils` path lookups in `tme.cpp` and `base/mxengine.cpp`). The game was always text-driven, so the engine includes a full **natural-language description generator**: `mxtext::Describe*` methods in `tme/scenario/processor_text.cpp` turn game state into prose.

- **`Source/tme/tme_interface.h` — the façade (the model/view boundary):** flat `TME_*` query functions returning POD structs (`character`, `stronghold`, `maplocation`, ...), `Character_*` command verbs (`Character_Move`, `Character_Look`, `Character_Attack`, ...), and `TME_GetText("CharLocation", ...)` for prose. Everything above the engine talks to it through this header.

- **Scenario system (`tme/scenario/`, `tme/scenarios/{default,lom,ddr,citadel,...}`):** `default_scenario.cpp` holds a command table (`mx_text[]`) mapping text-command names (`"CharLocation"`, `"Location"`, `"Stronghold"`...) to handlers that call the `Describe*` methods. Per-game rules live in scenario subclasses chosen by the `_LOM_`/`_DDR_` flags.

- **`Source/system/` — controllers:** `moonring` is the root object (`moonring::mikesingleton()`); it owns the game-action verbs (`look`, `night`, `attack`, `selectCharacter`, ...), each of which calls a `tme_interface` function and then `showPage(mode)` → `panelmanager::setPanelMode()`. `storymanager` handles saves/undo; `panelmanager` is the screen state machine over `panelmode_t` (`frontend/panel_id.h`: `MODE_LOOK`, `MODE_THINK`, `MODE_SELECT`, `MODE_NIGHT`, ...).

- **`Source/panels/`, `ui/`, `landscaping/` — the Axmol view:** one `uipanel` subclass per screen; panels read state via `TME_*` and drop strings into `ax::Label`s. `landscaping/` computes the pseudo-3D landscape view from the map model.

**The view is injectable.** `panelmanager::setPanelMode` is `virtual`, and `tests/mocks/mocks.cpp` swaps `moonring`'s `panels`/`stories` members for non-graphical mocks to run the real controller logic headlessly. Any alternative frontend (headless, automated, or accessibility-focused) follows this same pattern: reuse `moonring` + the engine, replace the `panelmanager`.

## Turn (night) processing

A turn resolves through one model call: `TME_Night(delegate)` runs the whole night in the engine. Narrative output accumulates as prose retrievable via `TME_LastActionMsg()`, with progressive `NightNotificationDelegate::OnNightNotification` callbacks fired per battle and a final game-over callback. `panels/panel_night.cpp` is the thin view that consumes this.
