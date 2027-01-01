# SeriousRecomp

A static recompilation of **Serious Sam** (Xbox, 2002, USA) to native Windows,
built with [sp00nznet/xboxrecomp](https://github.com/sp00nznet/xboxrecomp).

The game's x86 code is translated to C and compiled into a Windows `.exe`;
the Xbox kernel is provided by the xboxrecomp runtime, and the game's own
Direct3D, DirectSound and controller libraries are replaced by native code
that draws with Direct3D 12, Vulkan or Direct3D 11. No Xbox chip is emulated.
There is a new, little-tested [Linux build](LINUX.md) too. **No game code or data is in this repository.** You need
your own disc image, and the C code is generated from it on your machine.

## Status

- **Native graphics, sound and controllers** (test build). The parts of the
  Xbox libraries that touched the hardware are native code: `src/native_d3d.c`,
  `src/native_dsound.c` and `src/native_input.c`. The old way, with emulated
  chips behind the original libraries, is still there for comparison:
  `RECOMP_NATIVE_GPU=0`, `RECOMP_NATIVE_SOUND=0`, `RECOMP_NATIVE_USB=0`.
  `RECOMP_NATIVE_GPU=compare` runs both and reports any draw that differs.
  The renderer is chosen on the PC settings page, or with
  `RECOMP_RENDERER=d3d12`, `vulkan` or `d3d11`. Checked in the boot movie, the
  menus and short stretches of a few levels; multiplayer and split screen have
  not been tried. The console's room echo (a different one for each kind of
  place) is part of the native sound.
- **Beta v0.2.2**: field of view, weapon field of view, crosshairs
  and their size, 1080p and 720p, typing a player's name on the keyboard, and
  keys instead of controller buttons in the menus while a keyboard is used
  ([notes](docs/releases/v0.2.2-beta.md)).
- **Beta v0.2.1**: look speeds and controller deadzones on the game's Advanced
  Controls page, SMAA, and VSync that no longer halves the menus' frame rate
  ([notes](docs/releases/v0.2.1-beta.md)).
- **Fewer hitches on a first start** (test build). The game brings a list of
  the pixel shaders it needs (`src/shader_seed.c`) and prepares them while it
  starts. `RECOMP_SHADER_SEED=0` is without it.
- **Faster game logic** (test build). 618 of the busiest functions are
  translated a second time into plainer C (`tools/find_lifts.py`,
  `tools/generate_native.py`). With the frame limits off, two test scenes went
  from about 917 to 1743 fps and from 538 to 968 fps. `RECOMP_NATIVE_LIFTED=0`
  runs the ordinary code; `RECOMP_LIFT_VERIFY=<n>` runs both and reports
  differences.
- **New PC settings, all off by default**: DLAA and Temporal anti-aliasing,
  ambient occlusion, custom textures, quick save / load on F5 / F9, and a
  [weapon wheel](#weapon-wheel).
- A new **Cheats** page is available directly from the main menu. Its
  **Show in pause menu** switch adds the same page to the single-player
  pause menu. Cheats default to off and choices are remembered separately
  from the console profile. Cheats and Quit Game use the original alternating
  side-entry animation. A wrong session-field check that disabled cheats in
  real single-player games is corrected. Fifteen regressions pass, including
  original session initializers; a copied Suburbs save verifies health, armor
  and ammo effects. Broader effect validation remains pending.

- A further math-safety review corrected stale trig completion status and
  out-of-range stack behavior, unsafe scale-exponent conversions and
  unmasked logical-shift counts. Thirteen title tests pass, including
  17,587 math/boundary checks using native x87 results and the generated
  CRT sine path, plus the earlier combat-freeze regression.

- A combat freeze while firing the laser was traced in the live game to the
  CRT remainder loop retaining an old floating-point completion flag. The
  translator now clears that flag after completing a remainder and makes
  SAHF read the actual saved status byte. A regression using the original
  generated routine reproduces the hang before the fix and passes 208
  numeric/status cases afterward, including the captured frozen state.
  All twelve title tests pass; a private Dunes run continued through firing
  and weapon switching without reproducing the freeze.

- Model texture correction (2026-11-10): DSP effects-buffer writes could be
  redirected into character textures when ordinary and contiguous RAM shared
  an address number. DSP scratch/FIFO pages now retain their original memory
  backing. The eleven-test suite includes mixed-bank DMA regressions; isolated
  gameplay verifies the Beheaded enemy's pants atlas against the disc data.

- Stability fixes (2026-11-10): audio updates now wait only for the affected
  voice's mixer slice, locked voices stop advancing, and stale completion
  notifications cannot retire restarted sounds. Short one-shots retain their
  final samples. Vertex shaders cache each input layout separately, and failed
  variants are remembered instead of repeatedly compiled. Disc extraction now
  reports unreadable nonempty directories instead of silently omitting them.
  The expanded ten-test regression suite passes, including real VP/resampler
  and D3D11 WARP checks.

- Mouse menus: the Select Player footer's Back, New Player, Delete Player and
  Select actions can be clicked on either their labels or controller icons.
  Moving between menu items now plays the game's normal selection sound,
  including the PC pages, once per changed item.
  Hovered footer labels use the same animated lettering as selected menu text.

- Audio buffer correction (2026-11-04): normal launches now keep sample DMA
  provenance, as Turok does. Sam's ordinary-RAM PCM stream collided numerically
  with a contiguous graphics allocation; redirecting it played graphics data
  as a repeating buzz. Private recordings confirm the repeating signal is gone
  through first-level movement and firing. Audio pacing still needs work:
  diagnostic runs can drain the output queue. See [bring-up notes](docs/bringup.md).

- Lightmap correction (2026-11-04): rotate instructions now publish their carry
  flag, allowing Sam's shadow-mask mixers to advance between bytes. The prior
  code repeated the first mask byte, losing patterned shadows and leaving
  sunlit surfaces dark. A native test of the actual generated mixer fails with
  197 wrong samples before the fix and passes all 456 after it. Isolated gameplay
  captures show the ramp brightening and patterned palm shadows returning.
  Thin streaks still visible in some views remain under investigation.

- Bring-up started on 2026-11-01. XBE metadata verified: USA title
  `0x54540004`, XDK 4928, entry point `0x0003D755`.
- Separate runtime worktree: `../xboxrecomp_ss`, branch `serious-sam`, based on
  fork commit `1d9e929`. Turok working trees are not build inputs.
- Native x64 Release configuration and runtime library build verified.
- Regenerated with runtime feedback: 35,103 functions translated with zero
  failures; 10 unresolved direct-call stubs remain. Native D3D11 x64 Release
  builds at `build/Release/serious_sam_recomp.exe`.
- Startup now loads fonts, scripts, menu textures and player models. Guest-object
  waits, lazy file streams and missing first-run settings have bring-up fixes.
- Vertical blank interrupts release D3D presentation waits. The APU uses the
  runtime's physical-memory mapper, allowing startup with the DSP interpreter
  enabled and without the diagnostic mailbox bypass.
- Boot movie visibly plays and reaches an animated, fully drawn main menu.
  RGB565 colour targets now render on D3D11 and present directly from GPU
  surfaces. Menu measurements improved from roughly 11 fps to 43–49 fps,
  including automatic 3× rendering on this monitor.
- The launcher follows Turok's file discovery and crash-log workflow. Required
  stream prefetch also applies to normal launches. A pending-command
  submission fix addresses the GPU fence stall exposed by Explorer launching.
- Fixed occlusion-query completion and registered the title's D3D software-method
  handler, which signals completion events and performs pushbuffer fixups.
  Sustained menu animation is verified. Sam rising into view is his original
  entrance animation. See
  [bring-up notes](docs/bringup.md) for evidence and the next investigation.
- Xbox/XInput controller discovery and the guest USB bus are enabled. D-pad,
  left-stick menu movement, A select, B back, and first-level movement are
  verified through USB input reports. The connected Xbox controller is detected.
- Keyboard/mouse controls are enabled by default. **Options > PC Controls** is
  available from the main menu and the gameplay pause menu, with rebinding,
  mouse speed, invert Y and remembered settings. Xbox input remains available.
- **Options > PC Settings** controls render resolution, aspect ratio
  (widescreen and ultrawide, Hor+), fullscreen, VSync, frame limit,
  anisotropic filtering and MSAA, with live changes and saved choices.
- Scripted in-game camera sequences keep their original 4:3 framing and
  letterboxing, with black side bars on wider displays. Gameplay's selected
  aspect ratio returns automatically when the cinematic camera releases it.
- Escape, Enter, Space or a left click skips the intro and other movies.
  Options rows, including the PC entries, retain the original alternating
  left/right slide-in animation.
- The main menu includes **Quit Game**, with a confirmation that defaults to No.
- Fixed buffered stream writes and update opens so settings and signed profiles
  persist. The first Hatshepsut level now loads with its HUD and weapon.
- Release configuration checks that C optimization flags are present.
  Hatshepsut's spawn scene improved from 48–52 fps to roughly 150–186 fps at
  automatic 3× rendering; moving onto the ramp reached about 195–205 fps.
  A normal launch also exceeds 120 fps. These are first-level measurements;
  extended play and audio quality remain unverified.
- **Runs from the untouched disc folder** (2026-11-02). The toolkit now
  dispatches the game's C++ exceptions to its own catch blocks, so the engine's
  "file not found, use the default" paths work as on the console. A fresh
  install with an empty save folder goes from Player Name through the intro to
  Hatshepsut gameplay (~185 fps) with no placeholder files, loose assets or
  settings wrappers. Known issue: an intermittent GPU fence stall at the boot
  movie (seen in 4 of 15 clean runs; see [bring-up notes](docs/bringup.md)).
- Corrected guest thread identities in toolkit commit `6c87b8c`: the game's
  recursive locks previously saw every thread as ID zero. A regression verifies
  distinct IDs and lock exclusion. This addresses a real synchronization bug;
  its effect on the intermittent intro freeze is still being evaluated.
- Fixed the cyan Options screen and missing rows in toolkit `0938eda`.
  Slider fills now honour their clear rectangles and packed RGB565 colours.
  The green background and all six rows render correctly; controller changes
  and settings reload are verified with isolated saves and framebuffer captures.
- Menu optimization: matched, logging-only measurements improved from 31.5 to
  76.8 fps at automatic 3× rendering. The engine swap path now follows native
  vsync configuration, and common x87 rounding avoids an out-of-line helper
  without changing precision. These are menu results, not a general 120+ fps
  gameplay guarantee. See [bring-up notes](docs/bringup.md) for validation.
- Rendering corrections: extended x87 constants now load as 80-bit operands,
  fixing the zero-pitch result for ground-facing stains. Native occlusion
  reports use actual passing pixels instead of always reporting full visibility,
  addressing light halos through walls. Mathematical and GPU regressions pass;
  user gameplay verification of these two effects is pending.
- Slow-area optimization: a user-positioned Hatshepsut view improved from
  **37.2 to 142.9 fps** at the existing automatic 3× scale. Scene depth now stays
  scaled through colour-masked queries and model depth passes, and visibility
  reports complete asynchronously with ordered fences. The loading/video
  presenter also honours native vsync-off. See [bring-up notes](docs/bringup.md)
  for the short live comparison and its limits.
- Shader bytecode persists across launches, including presentation, scaling,
  rectangle-clear and depth-resolve helpers. A two-process cold/warm graphics
  test compiles 12 shaders initially, then reloads all 12 with zero source
  compiles. This reduces repeat compilation stalls; steady scene frame rate
  still depends on the scene's work.

- Frame limit (2026-11-06): with a limit set, Tomb of Ramses dropped from 120
  to 64 fps while uncapped play held. Each fence wait gave the PC GPU up to
  2 ms to return visibility counts, and a lightly loaded GPU used it every
  time; the grace is now 0.25 ms and the spot holds 120.

- Mouse look and widescreen (2026-11-07): the window thread now wakes on each
  input instead of sleeping a system tick (15.6 ms), so mouse movement reaches
  every frame evenly. Resuming from the pause menu stays widescreen while the
  menu slides away, instead of flashing 4:3 for half a second.

## Playing

You need your own copy of Serious Sam for the original Xbox, **USA** release.
Extract the release into a folder, keep every DLL beside
`serious_sam_recomp.exe`, and start the exe:

- Put your disc image (`.iso`, a full image of the disc, or a trimmed `.xiso`)
  beside the program, and it is extracted once into a `game` folder there
  (about 1.8 GB).
- Or, with no image beside it, the program asks for the image or for the
  `default.xbe` in a folder of already extracted files (`default.xbe`,
  `Main.gro`, `Movies0.gro` to `Movies5.gro`).

The folder is remembered in `serious_sam_settings.ini` beside the program, and
the game's `default.xbe` is checked to be the USA release's (SHA-1
`5463f81814860649ce6fae754e34d84b02ed93cb`): the recompiled code is that
executable's, so other releases are refused. Saves go in the game folder's
`saves`. Compiled shaders are cached in `%LOCALAPPDATA%\xboxrecomp\shadercache`,
so the first sight of a new effect may hitch once.

An Xbox/XInput controller works as on the console; keyboard and mouse work too
(see [PC controls](#pc-controls)). The original game ignores about the first
40% of each stick direction; **Controller deadzones** can
replace that with a round 5–20% deadzone (Original stays the default). It is on the
game's own **Advanced Controls** page (Player Settings, in the pause menu too),
with the stick's horizontal and vertical look speeds, and under **Options > PC Controls**. **Options > PC Settings** has resolution,
aspect ratio (widescreen/ultrawide), display mode, VSync, frame limit,
anisotropic filtering and anti-aliasing. Escape, Enter, Space or a click skips movies.
The main menu has no music; that is how the original plays.

If the game crashes or freezes, the details are in `serious_sam_log.txt`
beside the program (the run before is kept as `serious_sam_log.prev.txt`).
Please include it with any report.

Validation covers the early levels and selected later-level saves; a full-game
validation pass is still pending. A cause of the rare freeze during the boot
movies was fixed in Beta v0.2.0 (16 starts of 16 passed them since). Known issues
include an NVIDIA driver crash seen on earlier versions while compiling shaders
with an empty cache. Older firing and level-loading crashes have also been reported;
the specific captured combat freeze is fixed, but other cases are not all
confirmed resolved. Please keep reporting any recurrence with the session log.
Enemy shadows are faint or missing wherever the enemy stands in shade, as on
the console: the game gives a shadow the strength of the sunlight at the
enemy's feet, from the level's own light map. Up to Beta v0.1.9 the big
walkers were given full shadows everywhere; that is gone.

## What you need

- An original Xbox disc image of Serious Sam (USA), XISO format
- Windows 10/11 with Visual Studio 2022 or later ("Desktop development with C++",
  which includes CMake)
- Python 3.10+ and Capstone 5.0.7 (use the local environment below)
- The upstream disassembler and the isolated fork runtime described below

## Setup

The layout this project expects, side by side:

```
Recomp/
  SeriousSam/Serious Sam (USA)/   extracted disc (default.xbe, data)
  xboxrecomp/                     upstream disassembler (read-only tools)
  xboxrecomp_ss/                  isolated fork runtime and C generator
  serious_sam/                    this repository
```

The runtime is branch `serious-sam` of
[MarkPremier/xboxrecomp](https://github.com/MarkPremier/xboxrecomp); the
disassembler is upstream at the commit the Turok project uses:

```powershell
git clone -b serious-sam https://github.com/MarkPremier/xboxrecomp.git xboxrecomp_ss
git clone https://github.com/sp00nznet/xboxrecomp.git xboxrecomp
git -C xboxrecomp checkout f0f8a461496a4f23d9b0aeaa284b8d70ba7ab82b
```

The local disc is already extracted. From this project directory in PowerShell:

```powershell
py -3 -m venv .venv
.\.venv\Scripts\python.exe -m pip install capstone==5.0.7
.\tools\generate.ps1
$cmake = 'C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
& $cmake -S . -B build -G 'Visual Studio 18 2026' -A x64 -DXBOXRECOMP_DIR=../xboxrecomp_ss
& $cmake --build build --config Release --parallel 6
```

`generate.ps1` runs XBE parsing, full disassembly (including Xbox libraries),
function identification, ABI analysis and C generation in order. After changing
only the generator or `src/recomp_manual.c`, `-RecompOnly` reuses the existing
analysis and regenerates the C in about two minutes. It uses explicit
per-game analysis directories, excludes manual overrides, and backs up existing
generated C under `analysis/` before regeneration. Analysis, game data and generated
C are ignored by Git. The Turok runtime is never used as a shared output directory.

The runtime fixes above are local `serious-sam` commits `af664e0` (audio),
`fd2954b` (shader caches), `bee76c6` (DSP memory ownership) and `9821b58`
(remainder completion and SAHF flags), with the subsequent math-safety
fixes through `0263c30`, F11 shadow diagnostics `0a3d6c6` and the stick filter
hook `7fb790c`. Beta v0.2.0 adds the multi-renderer toolkit, `31da685`, and
what follows it. For an earlier
runtime at `f5f395f`, the same changes
are included in `patches/xboxrecomp-serious-sam-stability.patch`; apply it once
before building if those fixes are absent:

```powershell
git -C ../xboxrecomp_ss apply --check ../serious_sam/patches/xboxrecomp-serious-sam-stability.patch
git -C ../xboxrecomp_ss apply ../serious_sam/patches/xboxrecomp-serious-sam-stability.patch
```

Run the title and runtime integration regressions after the Release build:

```powershell
& $cmake -S tests -B build-tests
& $cmake --build build-tests --config Release --parallel 6
& 'C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\ctest.exe' --test-dir build-tests -C Release --output-on-failure
```

The audio checks use generated PCM and the renderer checks use D3D11 WARP.
They cover lock handoff, voice restarts, sound overlap, final samples, shader
layout identity, failed-shader caching, DSP page ownership and extraction errors as well as the
existing stream, menu, controls, settings and lightmap checks.

## Running and diagnostics

For this development checkout, double-click
`build/Release/serious_sam_recomp.exe`. The local build falls back to
`test_clean/` (below). No probe script or environment setup is required.

The launcher checks an explicit `RECOMP_GAME_DIR`, a remembered folder in
`serious_sam_settings.ini`, `game/` beside the executable, an adjacent ISO/XISO,
then the developer fallback. Otherwise it offers a file picker. It verifies the
USA `default.xbe` SHA-1 before loading. The game needs only what is on the disc:
`default.xbe`, `Main.gro` and `Movies0-5.gro`.

Explorer launches write `serious_sam_log.txt` beside the executable and retain
the preceding run as `serious_sam_log.prev.txt`. Redirected stderr remains usable
for diagnostic probes. Saves default to `saves/` within the selected game folder;
`RECOMP_SAVE_DIR` overrides this. Use a separate game/saves copy for testing.

For testing, hard-link the extracted disc into `test_clean/`. It takes no extra
space, and the game's saves and cache files stay out of the original folder:

```powershell
New-Item -ItemType Directory test_clean | Out-Null
Get-ChildItem '..\SeriousSam\Serious Sam (USA)' -File | ForEach-Object {
    New-Item -ItemType HardLink -Path "test_clean\$($_.Name)" -Target $_.FullName }
```

`test_game/` is the older bring-up folder with every `Main.gro` entry unpacked
and placeholder files added; it is no longer needed.

The launcher defaults `RECOMP_PB_EXEC`, `RECOMP_AC97_READY`, `RECOMP_FB_WINDOW`,
`RECOMP_TITLE_KEVENTS`, `RECOMP_HEAP_RECLAIM`, `RECOMP_NV2A_NATIVE_FENCES`,
`RECOMP_VBLANK` and `RECOMP_STREAM_PREFETCH` to `1` if unset. It also defaults `RECOMP_USB=1`, `RECOMP_USB_NDP=4`,
`RECOMP_USB_PORT=2` (Xbox controller 1), and `RECOMP_XINPUT_SLOT=auto`.
Connect an Xbox/XInput pad before or during play. Use the D-pad or left stick
to navigate, A to select, B to return, and Start to skip movies or pause.

Use the isolated bring-up probe to capture bounded logs:

```powershell
pwsh -File tools/boot-test.ps1 -Seconds 30 -Label native -Visible
# from a PowerShell session, to pass extra settings:
& .\tools\boot-test.ps1 -Seconds 30 -Label fresh -Visible `
    -ExtraEnv @{RECOMP_SAVE_DIR = "$PWD\test_clean\saves_fresh"}
```

`-GameDir` selects another game folder (default `test_clean/`).
`RECOMP_EH_DISPATCH=0` turns off C++ exception dispatch (throws then return to
the throw site, as before) for comparison.

`-DspPassthrough` is an optional diagnostic that disables DSP execution and
acknowledges a fixed observed mailbox. It is no longer required to pass audio
initialization and does not verify working sound.

The original XBE is loaded from the selected game folder. Use
`RECOMP_FPS_LOG=5` for periodic performance logging.
`RECOMP_CPU_RGB565=1` restores the slower CPU colour fallback for diagnosis.
Shader caching and background guest-shader compilation are enabled by default,
as in Turok. The disk cache is `%LOCALAPPDATA%\xboxrecomp\shadercache`;
`RECOMP_SHADER_CACHE=<folder>` selects another directory (`0` disables it).
`RECOMP_SHADER_ASYNC=0` selects synchronous compilation for diagnosis.
The log records the cache directory; GPU diagnostic reports distinguish disk
hits from actual source compiler calls. New uncached shaders compile on first
encounter, and changed shader sources automatically get new cache keys.
`RECOMP_RENDER_SCALE=1` selects original resolution; the runtime otherwise uses
automatic scaling. Lowering it gave little menu-speed improvement in this test.
`RECOMP_VIDEO_FPS_CAP` defaults to `200` for full-screen packed-YUV movies;
set it to `0` to disable the video limit. Movie animation already runs at normal
speed; the limit avoids repeatedly presenting the same decoded frames. Menus
and gameplay remain unlocked unless native vsync or `RECOMP_FPS_CAP` is set.
Release builds emit a linker map with a fixed image base for crash symbolization:

```powershell
.\.venv\Scripts\python.exe ..\xboxrecomp_ss\tools\symbolize.py build\Release\serious_sam_recomp.map <RIP>
```

## PC controls

Open **Options > PC Controls** from the main menu or the gameplay pause menu.
Use the arrows or controller to select a row, then Enter/A to bind a key, mouse
button or wheel direction. A duplicate binding swaps with its previous action;
Delete or right-click clears a binding. Escape/B cancels or returns. The page
scrolls with the selection or mouse wheel; its rows and Back button accept clicks.
Mouse speed (1–10), invert Y, Controller deadzones and Restore defaults are on the
same page. Controller deadzones is Original (the game's own, about 40% per axis) or a
round 5%, 10%, 15% or 20% deadzone with a round response, so a circle on the
stick turns the view smoothly (the game turns sideways twice as fast as up/down).

The game's own **Advanced Controls** page has the deadzones too, and **Horizontal
look speed** and **Vertical look speed** (10–200). The Xbox game turns twice as
fast sideways as up and down: 100 and 50. Equal numbers turn equally fast with
Sensitivity in the middle; away from it, the game changes sideways turning more.
The mouse is not affected. They are kept for all players of this PC, unlike the
rest of that page, which belongs to the chosen player.

| Action | Default |
|---|---|
| Move | WASD |
| Look | Mouse |
| Fire | Left mouse |
| Use / sniper zoom | Right mouse |
| Jump / swim up | Space |
| Crouch / swim down | Ctrl |
| NETRICSA | Tab |
| Next / previous weapon | Wheel up / down |
| Reload | R |
| Favourite weapon 1 / 2 | 1 / 2 |
| Third-person view | H |
| Pause / Start | Escape |
| Weapon wheel (while its PC setting is on) | Q, held |

Escape, Enter, Space or a left click skips a movie, as Start does on a pad.
Menus always keep arrows/WASD, Enter/Space to select and Escape/Backspace to
return, independently of gameplay bindings. X and Y do what the page's footer
has for those buttons. The footers show keys while the keyboard or the mouse was
used last, and the controller's buttons again once it is. On the Player Name page
the keyboard types the name (up to 15 characters) and Backspace deletes; the
arrows still move and Enter is Done. Escape also supplies Start at the
loading screen's “press START” prompt. In NETRICSA and the level briefing, the
arrows or W/S scroll the text (the mouse wheel too) and A/D or left/right
change message. Click the game window to capture the
mouse for looking; Alt+Escape releases it. Opening a menu releases it too.

Settings are saved under `[pc_controls]` in `serious_sam_settings.ini` beside the
executable. They do not change the console player's controls or disc archives.
Raw mouse counts enter Sam's normal action builder, independently of frame time
and console sensitivity/invert. `RECOMP_KBM=0` disables PC gameplay input.
Tests can set `RECOMP_PC_CONTROLS_FILE=<private ini>` to isolate preferences.

### Mouse in menus

In any menu (the front end and the pause menu) the mouse works as a pointer:

| Mouse | In a menu |
|-------|-----------|
| Move over an entry | focuses it |
| Left click | chooses it; on an option row (slider or choice), the next value |
| Right click | on an option row, the previous value; elsewhere Back |
| Wheel | over an option row, its value; elsewhere up / down |

Entries are found and focused the way Sam's own menus do it: each button's
rectangle comes from its own size and alignment code (`sub_0001B237`, vtable
`+0x20`) plus its page's offset, and focus moves through its KillFocus and
SetFocus. `RECOMP_MENU_MOUSE_TRACE=1` logs every click with the boxes it
tested, and every change of the active menu. On the PC Controls and PC
Settings pages, BACK is the stop after the last row for keys and pads too.

## PC settings

**Options > PC Settings** is available from both the main and pause menus.
Left/right, Enter/A or a mouse click changes a value. Changes apply immediately
and are saved in `[pc_settings]` in `serious_sam_settings.ini` beside the exe.

| Setting | Choices |
|---|---|
| Render resolution | Auto, or 480, 720, 960, 1080, 1440, 1920 or 2160 lines; the page shows the whole size for the chosen shape, such as 1920 x 1080 |
| Aspect ratio | 4:3, 16:10, 16:9, 21:9, Auto (the monitor's shape) |
| Display | Windowed, borderless fullscreen; Alt+Enter also updates the page |
| VSync | Off, On |
| Frame limit | Unlimited, 30, 60, 120, 144, 200, 240, VBlank |
| Anisotropic filtering | Game default, 2×, 4×, 8×, 16× |
| Anti-aliasing | Off, SMAA, 2×, 4×, 8× MSAA, Temporal, NVIDIA DLAA (RTX cards, DirectX 12 and Vulkan) |
| Ambient occlusion | Off, Subtle, Medium, Strong: soft contact shadows on the world |
| Textures | Original, Custom, Export |
| Field of view | 70 to 120 degrees; Original is 90 |
| Weapon field of view | Original, +5 to +40 degrees: more makes the weapon in hand smaller |
| Crosshair | Original, Dot, Cross, Cross and dot, Circle, Off |
| Crosshair size | Original, 80%, 65%, 50%, 35%, 25% |
| Quick save / load | Off, F5 / F9 |
| Weapon wheel | Off, On |
| Renderer | DirectX 12, Vulkan, DirectX 11; after a restart |

Defaults retain automatic resolution and aspect, windowed display, VSync off
and unlimited gameplay, with 16× AF and MSAA off. The separate 200 fps movie
limit remains. Resolution sets the internal rendering height; the width follows
the aspect ratio. In the file it is kept by its 4:3 name (1440 x 1080 for 1080p);
1920 x 1080 is understood too.

Field of view counts across a 4:3 screen, as the game does; a wider screen adds
to it at the sides. The sniper rifle's zoom stays the game's own.

Widescreen is Hor+: the vertical view is the console's
and more is shown at the sides, with the world culled for the wider view, so
nothing is missing at the edges. The HUD, menus, text and movies keep their 4:3
shape in the middle. The menus and NETRICSA's pages use the chosen aspect too:
the page itself is the console's, and its green background goes on to both
sides. At 4:3 nothing is different.
Explicit `RECOMP_RENDER_SCALE`, `RECOMP_VSYNC` and `RECOMP_FPS_CAP` overrides win
at launch and appear on the page. `RECOMP_PC_SETTINGS_FILE` selects a private
graphics INI for tests; otherwise the controls INI path is shared.

### Quick save

This is the game's own quick save, which the Xbox version still contains but
gives no button. With the setting on, F5 saves and F9 loads the last one while
you play. A key you have bound to an action does that action instead. The files
go with the player's other saves.

### Weapon wheel

With the setting on, hold the left bumper (Black on an Xbox controller) or Q in
single player: the weapons you have appear in a ring with their ammunition.
Point with the right stick or the mouse and let go to switch. Letting go
without pointing anywhere changes nothing. Weapons without ammunition are faint
and cannot be chosen. The game goes on meanwhile, but the view stays still.

Black no longer reaches the game in play then. In the first three controller
layouts it does what clicking a stick does too (use and sniper zoom); in the
fourth it is a favourite weapon, which the wheel takes the place of.

The pictures are drawn from the game's own weapon models as it starts, so
nothing of the game is in this repository or the download.

### Custom textures

**Export** writes each picture the game draws as a PNG in `texture_export`
beside the settings file, named `<hash>_<width>x<height>.png`. Edit one at any
size, put it (PNG or DDS) in a folder `textures` in the same place, or in a
folder inside that, and choose **Custom**. The 16-digit hash must stay at the
start of the name; what follows it is yours. The game's files are not changed.

## Cheats

Open **Cheats** on the main menu. **Show in pause menu** (off by default)
adds a Cheats entry while single-player is paused. Arrows or the D-pad select
a row; Left/Right, Enter/A, or a mouse click changes it. The wheel scrolls
the page and Escape/B returns. Choices are stored under `[cheats]` in
`serious_sam_settings.ini`, alongside the PC controls and graphics settings.

Available choices are unlimited health (200), armor (200) and ammo; movement
speed, damage and firing-speed multipliers (1x, 1.5x, 2x, 3x, 5x); super jump;
double jump; flying; all weapons and levels; and skipping the sniper's
post-shot reload delay. **Disable all cheats** restores normal gameplay
choices while keeping the pause-menu visibility preference.

Effects apply only to the local player in a single-player session. Gameplay
changes default to off. Weapon timing still follows the original simulation;
firing-speed choices scale weapon timers. Unlocking grants weapons and ammo
when entering play, so an in-game save made afterward can retain that inventory.
Turning it off restores the level-selector override; it does not remove weapons
already granted or undo a save.

## Reference

Croteam released the Serious Engine 1 source (GPL-2.0) in 2016:
<https://github.com/Croteam-official/Serious-Engine>. It is useful for
identifying functions in the XBE. If code from it is adapted here, this
repository must be licensed GPL-2.0 compatibly.
