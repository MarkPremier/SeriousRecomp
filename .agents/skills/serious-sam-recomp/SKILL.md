---
name: serious-sam-recomp
description: Start or continue the Serious Sam (Xbox, USA) static recompilation to native Windows with the xboxrecomp toolkit. Use for any work in P:\Recomp\serious_sam - code generation, building, boot bring-up, crashes, rendering, audio, input.
---

# Serious Sam (Xbox) static recomp

Goal: turn the original Xbox game's x86 code into C with the xboxrecomp toolkit and
build a native Windows `.exe` that plays the game. The toolkit provides the Xbox kernel,
GPU (NV2A) and audio (MCPX APU) at run time.

The same user already did this with Turok: Evolution, which is now fully playable. That
project is the reference for how the pipeline works and for the kinds of bugs to expect.
It is in active use by another agent, so **read it, but never modify it** (see
"Do not touch").

## Current state

- **Walker investigation and user constraints (2026-11-16):** the user has
  explicitly stopped screen viewing. Continue with source and text diagnostics;
  do not use Computer Use, screenshots or image inspection without a new request.
  Preserve the current save. A verified independent backup of UDATA, TDATA,
  settings and all six save partitions is in
  `analysis/walker_path_audit_20261116/save_backup_20261116` (17 manifest entries).
  Private diagnostics use older copies under `analysis`, never `test_clean`.
  A native projector audit passes 155 cases for both walkers, bull and beheaded
  model boxes. Shared native virtual methods and shadow eligibility show no
  walker-specific rejection. The Dunes text run verifies 11 cached lighting UVs
  and 55 mask samples against independent calculations and original level data;
  its walker/bull/beheaded matches are unrendered preplaced actors, so this is
  not a visible-enemy comparison. A later private Suburbs replay verifies all
  18 ground-to-mask coordinates and 15 masked samples, including six rendered
  walkers: one samples sunlight 1, five sample 0. All have model alpha 255.
  The zero-sample walkers' surrounding mask bits are all zero in original
  level data. This supports location-dependent lighting rather than a disabled
  walker shadow path; original hardware and active Dunes enemy parity remain
  unverified. See the latest bring-up audit and ignored JSON evidence.
  Installed executable remains v0.1.6-beta, SHA-256 beginning `1bc05fdb`.

- **Walker shadow override removed (2026-12-31):** the user confirmed that a
  real Xbox lacks those shadows too. Shadow strength follows the light at the
  enemy's feet (`0x223213`); it is the game's rule. `pc_shadows.c` and its test
  are gone; the entries below are history. Do not bring it back.
- **Normal-launch walker shadows (2026-11-16):** the user still saw no shadows
  because Beta v0.1.5's ordinary executable left the override disabled. Its
  running-game log had no shadow-enable line. `pc_shadows_load` now defaults
  to 1 (100%) without any environment variable or special launcher. Explicit
  `RECOMP_WALKER_SHADOW_MIN=0` restores the original strength; invalid overrides
  also use the original. Startup logs both enabled and original states.
  Fifteen tests pass, including unset-environment weak/strong inputs becoming
  full strength. A direct executable launch with the shadow variable absent
  is verified in the actual private Suburbs window and F11 RGB 1. Evidence:
  `analysis/walker_default_20261116`; installed SHA-256 starts `1bc05fdb`.
  The user's game exited itself before installation; no user process was
  terminated. All 11 snapshotted original files match after the private check.
  This supersedes the opt-in default described in the older entry below.

- **Opt-in walker shadow trial (2026-11-16):** the user requested a test fix
  after the lighting diagnosis. `tools/test-walker-shadows.cmd` sets
  `RECOMP_WALKER_SHADOW_MIN=1` (100%, as requested); normal launches retain original shadows.
  `pc_shadows.c` clamps only the skeletal simple-shadow call's intensity for
  Biomech vtable `3AD9D8`, caller `223235`, with the matching instance in ECX.
  Other entities/callers, original inputs above the minimum, fog, projection,
  texture and GPU depth/blending remain native. This is a visibility trial,
  not a confirmed Xbox parity correction. Wrapper `1BC270` needs its exact
  `_gen` extern in `recomp_manual.c` for regeneration. The body in ignored
  generated chunk 38 is renamed `_gen` accordingly. Fifteen tests pass,
  including opt-in/invalid values, scope and guest stack/argument preservation.
  The 100% trial is visually verified in the actual private Suburbs window,
  with F11 RGB 1 versus 26/255 when disabled. Evidence is under
  `analysis/walker_shadow_trial_20261116`; installed exe SHA-256 starts
  `703f657e`. All owned trial processes ended and original saves were unchanged.

- **Walker shadow diagnosis (2026-11-16):** a private Suburbs reproduction
  establishes that the visible walker's quad passes 190,776 / 201,396 raw GPU
  samples. Rejected quads behind buildings must not be confused with it.
  Texture red max/mean is 245/68.2334, so 26/255 vertex strength gives about
  9.8% peak and 2.7% mean darkening. Temporarily raising the native minimum
  in the private process produces visible blobs; it was restored, not shipped.
  The skeletal-model path is `222FE0`, with the same `.9 * shade + .1` at
  `223213..223230` as the older `222A20` path. Near walkers' sunlight samples
  have four zero mask bits. Sixteen live masked-light samples match direct
  interpolation; all three captured masks exactly match the original
  `Levels/FE08_Suburbs.wld` in Main.gro. This locates the faintness upstream
  of drawing, but position-to-mask parity with Xbox/xemu is still unverified.
  Evidence: `analysis/shadows_suburbs_20261116`, especially `depth_close.txt`,
  `strength_full.bmp`, `lighting_memory.json`, `mask_verification.json`.
  Temporary GPU/generated-code probes were restored; normal exe SHA-256
  remains `5c73e1fd...`, all 11 original save/settings hashes match, and all
  owned shadow-test processes ended. No rendering correction is claimed.

- **Saved-game cheat correction (2026-11-16):** the initial cheat gate read
  the wrong property. Single-player is network +0x9CC +0x10, NOT +8. This is
  verified from original initializers `80040`/`800E0` and a copied Suburbs save.
  Tests now extract both initializers; 14 tests pass. The corrected private
  launch held health/armor near 200 and refilled all nine ammo types. See
  `analysis/cheats_saved_game_20261116`. The user's physical Escape stopped
  Computer Use during verification; no further window inputs were sent.
  The open candidate window uses private saves, not the user's real save root.
  A new F11 Suburbs capture establishes a low-strength (26/255) shadow quad
  under the close walker; the missing/faint appearance and separately reported
  polygon-shaped floor seam remain under investigation. Evidence is in
  `analysis/shadows_suburbs_20261116`; no renderer change is claimed.

- **Cheats (2026-11-16):** main-menu Cheats plus a remembered, default-off
  "Show in pause menu" switch. `src/pc_cheats.c` owns the choices and
  single-player-only effects; `src/pc_cheats_menu.inc` shares the native PC
  menu helpers. Manual wrappers cover alive action `7CF20`, damage factor
  `4C580`, player damage `779D0`, native cheat update `7D770`, and weapon
  relative timers `1E6F00`. Keep their `_gen` extern declarations in
  `recomp_manual.c` for regeneration. Callback tokens `7D04E/F` are verified
  NOP padding; `30CF5/6` are real instructions and must not be used.
  Cheats/quit entry animation needs `sub_0001AFBA` after final positioning,
  on creation and on each return to Main. Cheats continues the original
  five-row alternation from the right, Quit Game from the left. Do not
  rewrite animation endpoints every frame. Fourteen CTests pass, including
  extracted original damage/GiveAll helpers and menu animation checks.
  The normal executable was rebuilt and launched with private files, but
  Computer Use's app-access check rejected live window inspection despite
  explicit user approval. Live gameplay/visual verification remains pending;
  do not equate presentation/FPS log progress with that verification.
  Evidence and the old exe/map are in `analysis/cheats_20261116`. All eleven
  snapshotted user save/settings files match. See README and the latest
  `docs/bringup.md` section for current details; the older entries below
  describe historical checkpoints.

- **The main menu has no music on original hardware** (confirmed by the user,
  2026-11-04). Silence there is correct; do not chase it. Menu static before
  `RECOMP_APU_NO_REDIR` was a level-music voice reading the graphics bank.

- **Footer hover animation:** the `0x2A089` text-draw wrapper enables Sam's
  original selected-glyph wave only for hovered footer labels. Return addresses
  `0x1CCC1` / `0x1CE15` identify the left/right footer renderer branches, whose
  `this` is saved at guest EBP-0x50. The seventh argument (ESP+0x1C) is 1.0 only
  during that draw and is restored afterward. Main-thread hover tracking
  rejects other pages, hidden/disabled hints and a pointer outside the window.
  Do not set footer `GADGET_FOCUSED`: that would replace the selected profile.
  The unchanged generated `2A089` body is named `_gen`; full regeneration must
  keep `--exclude-manual src/recomp_manual.c` as for the other wrappers.

- **Mouse footer and hover sounds (Codex):** `0x3A9F34` gadgets are A/B/X/Y
  shortcuts, separate from the focus-navigation graph. Their ASCII button at
  `+0xB0` maps to native menu keys Enter/Escape/`0xA8C`/`0xAF0`; keep the
  selected profile focused. Footer renderer `0x1C999` does not add page
  offsets; adjacent bars overlap, so hit boxes trim toward the adjacent label
  while retaining the controller icons (`+0xC0` = icon on left). Mouse focus
  changes call the same sound as native keys (`0x47013C`, via `0x28A11`), also
  on PC pages. Do not replay the sound every frame over the same item.
  Seven tests pass, with actual generated `1B237`/`1C953` geometry helpers,
  icon/label clicks, screen-aspect mapping, hidden/disabled actions, preserved
  profile focus and guest register/FPU balance. Native OS mouse verification
  remains unavailable: Computer Use cannot initialize (os error 3).
  Normal-discovery launch reached Select Player using private saves/settings;
  runtime export is `analysis/menu_footer_after/frame.bmp`. Installed Release
  SHA-256: `097F9A1C9AF38B3054F77A3A68FF92ACE01B9E6CF6BADB756A7C48CA481E91EC`.

- **Audio buzz (Codex, 2026-11-04):** Sam now defaults
  `RECOMP_APU_NO_REDIR=1`, matching Turok's sample-DMA policy. Voice 68's
  ordinary-RAM streaming PCM at `0x0121B564` was redirected to unrelated floats
  at `0x8121B564` in a live graphics allocation. It repeated every ~0.2 seconds.
  This also occurs without keyboard movie skips; do not blame XMV cleanup.
  DirectSound voice/SGE/notifier structures and DSP scratch remain pinned to
  contiguous memory through their dedicated resolvers. The runtime now honours
  numeric `RECOMP_APU_NO_REDIR=0`; two synthetic memory regressions cover both
  sample policies and preserved DS/scratch routing. New Release hash starts
  `76629C81`; normal-discovery recordings/captures are in
  `analysis/audio_fixed_skip` and `analysis/audio_fixed_fullmovies`.
  The repeating corruption is corrected, not all audio quality: diagnostic
  runs still show queue starvation. No claim that the historical DS cleanup
  or firing crashes are fixed. Claude's uncommitted mouse diagnostics in
  `src/pc_controls.c` were preserved. See the latest bring-up section.

- **Latest (Claude Code, 2026-11-04):** Hor+ widescreen/ultrawide (PC Settings
  "Aspect ratio", default Auto; front end stays 4:3), keyboard/mouse movie
  skipping, PC controls confined to the main thread, bounded occlusion waits,
  `KeGetCurrentThread`, named menu offsets with a template check. Toolkit
  `serious-sam` up to `f755258`. See the last section of `docs/bringup.md`.
- **Options entrance animation:** the PC-row layout must call Sam's transition
  setter `sub_0001AFBA` after positioning each visible Options row. `position()`
  writes both resting and animated endpoints; using it alone erased the native
  +/-640 horizontal offset and made the rows appear instantly. Use
  `options_position`, alternating native transition types 2/3 by visible row
  index, for both original rows and PC Controls / PC Settings. Native timing
  and easing are unchanged. The controls regression executes the actual
  generated transition setters (extracted at test configure time) and checks
  six-row and hidden-row layouts, navigation and guest stack balance. It fails
  against the prior layout and passes with the fix; all seven tests pass.
  Runtime frame sequences in `analysis/options_animation_before/entrance.png`
  and `analysis/options_animation_after/entrance.png` confirm instant vs sliding
  rows. Final normal-discovery launch uses private saves/settings and test_clean.
  Installed exe SHA-256
  `4D12FF74DE8DCDB987B8870660F3D50F733E13457B6B60FC3EE08EE62D6C4A6D`.
  Turok and the toolkit are untouched by this title-only correction.

- **Quit menu (2026-11-04):** native main-menu Quit Game entry plus a Yes/No
  page, default No, in `pc_controls.c`. Dispatch padding `0x30CFB..E` covers
  open/key/yes/no callbacks. Custom entry must be hidden outside Main (the
  original Main transition code only knows its five static gadgets). Header
  sits below the shared logo. Keyboard/controller and pointer tests cover
  cancel/confirm and an unmoved pointer preserving default No. Uses the
  existing `xbox_HalReturnToFirmware(2)` desktop exit, as console dashboard
  exits do. The original shell Quit (`0x36000`) set its flags and wrote
  PersistentSymbolsX.ini but stalled in engine shutdown during the first UI
  test; do not reinstate it as the desktop exit. Aspect ratio/widescreen and
  the DirectSound crash remain pending; do not describe them as implemented.
  Runtime captures in `analysis/quit_exit_test` verify the main entry, No
  default, cancellation and confirmation; that process exited with code 0.
  The final installed exe also exits through `HalReturnToFirmware(2)` with
  scripted Xbox Up/A/B/Left/A after a normal game-file discovery launch
  (`analysis/quit_controller_final`). All seven title tests pass. Final exe
  SHA-256 `464FD307E595337A4242C9240ED290EA6A9246608FBE2114F1D226A7B0B6A95F`.

- **Lightmaps (2026-11-04):** toolkit `ef79bcf` makes ROL/ROR update CF when
  consumed. The directional and two point-light shadow-mask loops use
  `rol dl,1 / adc esi,0`; stale CF repeated the first mask byte. Regenerated
  chunks 40/49/54/139 from a complete private generation; no title data/code
  committed. New seventh test extracts the actual generated `0x294650` mixer:
  old code has 197 wrong samples, fixed code passes all 456 plus row guards
  and guest ABI checks. Ramp before/after captures and restored palm-mask
  images are under `analysis/lightmap_mask_before` and `_after`. Thin dark
  streaks remain in some views and are not claimed fixed. Installed exe
  SHA-256 `93BFFDE07847890095C39894E7E7B6AA164D29ED9E396E5A3466275FACC255C7`.
  Toolkit `ed46eda` adds UV/matrix/texgen information to F11 captures only.
  Seven title tests pass; carry/rotate suite has 39 passes, 4 compiler-dependent
  skips, 29 subtests. User Xbox references show the expected sunlit courtyard,
  palm and fence shadows. Turok worktrees remain untouched.

- **PC Settings:** separate native **Options > PC Settings** in both menu
  contexts. Resolution, fullscreen, VSync, frame limit, AF and MSAA apply live
  and persist under `[pc_settings]` in the exe INI. Override
  `RECOMP_PC_SETTINGS_FILE` for tests (defaults to the controls INI path).
  Default gameplay stays unlimited, the movie cap stays 200; default AF is 16×,
  MSAA off. The view stays 4:3. The new runtime live-cap API uses the existing
  pacer; rendering/window setters were already present. Six title tests pass.
  The GPU clear/query fixture currently fails with device reason 0x887A0020;
  an archived pre-settings `6c24bc2` runtime reproduces it. See bring-up notes.

- **PC controls (2026-11-03):** keyboard/mouse defaults on. Native **Options >
  PC Controls** exists in the main and pause menus, with sixteen bindings,
  mouse speed/invert and defaults; `[pc_controls]` in the exe's settings INI
  persists choices (`RECOMP_PC_CONTROLS_FILE` isolates tests). The Sam-only
  wrappers are Options init `0x30710`, layout `0x30D00`, and action builder
  `0x70810`. Keyboard actions enter its own control globals, independently of
  console layouts, and button globals restore after building the action.
  Mouse counts become angles, compensating the console profile's multipliers.
  Keep `RECOMP_KBM_LOOK_DIRECT=0`: the toolkit's old direct-camera path has
  another title's addresses. Context switching must follow **both** presenter
  callers `0x1A95B8` and `0x1DA528` (the latter covers loading and pause menus),
  plus the action builder and menu renderer `0x2B6BE`; paused rendering can
  bypass both waits. PC menu keys call Sam's own key-event handler directly,
  and the PC Pause binding pulses Xbox Start. Entry/key callbacks use dispatch
  tokens `0x30CF7..A` in original padding. Six native tests and an actual generated-action fixture pass; runtime
  captures verify menu integration, persistence and keyboard movement in
  Hatshepsut. Physical mouse feel still needs user assessment. All work is in
  Sam / `xboxrecomp_ss`; Turok worktrees are untouched. See bring-up notes.

- **Shader cache:** Sam already inherited Turok's persistent DXBC cache and
  background guest-shader compilation, enabled by default. Native helper shaders
  for presentation, scaling, partial clears and MSAA depth resolves now use it
  too (nine formerly direct compile calls). The log names the active directory;
  diagnostic GPU reports count actual source compiler calls. The new two-process
  graphics regression compiles 12 programs cold and loads 12 with zero source
  compiles on restart in an isolated test cache. Default cache directory is
  `%LOCALAPPDATA%\xboxrecomp\shadercache`; never clear that shared directory for
  tests. Use `RECOMP_SHADER_CACHE=<private folder>` or `0`. Cold unseen guest
  variants still use the existing background-compilation path.
  Toolkit commit `9cbe1ef`; an actual normal-executable warm restart also logged
  23 disk hits with zero source compiles. Final exe SHA-256 starts `7C89E63C`;
  the performance-only preceding build starts `55A6DEDA`. See bring-up notes
  for full hashes, private cache evidence and backups.
- **Slow-area performance (2026-11-03 evening):** toolkit `92bb1fb` preserves
  scene-depth ownership through colour-masked queries/depth prepasses, avoiding
  alternating 3×/1× depth aliases and full RGB565 readbacks. ZPASS reports are
  asynchronous, retain snapshots through resets, and gate fence/event retirement
  until their writes complete; semaphore releases drain pending reports. The
  loading/video presenter at caller `0x001DA528` now honours vsync-off as does
  the engine swap. Decoder clocks and the 200 fps video cap remain. With the
  user positioning the camera, short logging-only samples improved 37.2 to
  142.9 fps in the slow view (user reports ~300 elsewhere). This is not a
  whole-game or deterministic benchmark. Original saves are untouched; testing
  uses sparse copies under `analysis/perf_*`. Runtime and four wrapper tests
  pass. See the latest bring-up section for evidence and installed exe hash.
- **Effect corrections (2026-11-03):** x87 `fld m80` was emitted as `MEMF`,
  reading only four of the ten bytes in the CRT asin endpoint's pi/2 constant.
  The actual generated ground-normal function returned near-zero pitch for
  `(0,+/-1,0)`; the corrected lifter returns +/-90 degrees. The runtime template
  now decodes/stores extended operands while retaining its binary64 arithmetic
  stack. Native ZPASS reports also replace unconditional full-surface visibility
  with real D3D11 occlusion samples normalized to guest pixels. This addresses
  the user's upright blood stains and halos through walls. Automated regressions
  pass; user gameplay verification of these effects is pending. See bring-up
  notes. Keep Turok worktrees untouched.
- **Performance update (2026-11-03):** toolkit `668b7f5` inlines common x87
  24-bit rounding with unchanged numerical results; `b83918f` exposes the native
  present interval. The game wrapper bypasses only the engine SwapBuffers
  vblank wait at caller `0x001A95B8` when native vsync is off. Direct XMV waits
  and enabled vsync retain original semantics. Matched logging-only main-menu
  measurements improved 31.5 to 76.8 fps at automatic 3× scale. Four wrapper
  tests and two precision tests pass. The user confirmed 1000+ fps movie
  animation is normally timed. Full-screen packed-YUV video presentation has
  a separate `RECOMP_VIDEO_FPS_CAP`, default 200 at the user's request after
  trials of 60 and 120. It does not cap menus/gameplay or change decoder clocks.
  See the latest bring-up section for verification and remaining work. Do not
  claim sustained gameplay at 120+ fps or that historical crashes are solved.
- Repo: `P:\Recomp\serious_sam`, branch `main`, remote
  `https://github.com/MarkPremier/SeriousRecomp` (private). It contains the
  xboxrecomp `templates/new-game` scaffold, renamed for this game.
- Disc extracted to `P:\Recomp\SeriousSam\Serious Sam (USA)\`: `default.xbe`,
  `Main.gro`, `Movies0.gro`-`Movies5.gro`. The ISO is next to it.
- `src/main.c`: entry point `0x0003D755`. Turok-style game-file discovery checks
  environment, remembered/portable files, image and developer fallback. The local
  fallback is `serious_sam/test_clean`, the disc hard-linked (xbe + .gro only).
  Normal launches enable the required stream prefetch and keep a crash log.
- **Options rendering fixed (toolkit `0938eda`):** the cyan screen/missing rows
  were caused by ignoring NV097 clear rectangles and interpreting packed
  RGB565 clear colours as ARGB. Both software and native clears now preserve
  pixels outside the requested rectangle; GPU partial clears use a scissored
  draw. The normal exe is updated. Isolated-save tests verify the green Options
  background, all six rows, changing controls, and persistence across restart.
  Evidence uses runtime flip dumps because the Windows capture helper remains
  unavailable. New `tests/nv2a_clear` passes on CPU and GPU and fails with the
  old executor. See the latest bring-up section. Turok files were untouched.
- **Latest (Claude Code takeover, 2026-11-02):** the toolkit dispatches guest C++
  exceptions to the title's catch blocks (toolkit `3f45f57`), so the game runs
  from the untouched disc data: a fresh install reaches Hatshepsut gameplay at
  ~185 fps with no placeholder files or settings wrappers (`RECOMP_OPTIONAL_DEFAULTS`
  is gone). `test_game/` (unpacked Main.gro + placeholders) is obsolete. Open
  issues, in order: an intermittent BlockOnTime fence stall during the boot movie
  (4 of 15 clean runs), and a heap-allocator crash after firing in Hatshepsut.
  Toolkit `6c87b8c` now gives the main thread and workers nonzero, distinct XAPI
  thread IDs (`fs:[0x28] + 0x12C`). Previously every thread returned zero, so
  Serious Engine's recursive locks bypassed exclusion. The new synthetic-XBE
  regression fails against the prior runtime and passes with the fix. Do not
  call the intro freeze or firing crash fixed from that result alone. This
  session's baseline startup probes did not reproduce the intermittent freeze.
  Twenty post-fix 30-second archive-only probes also completed without a
  detected stall/crash; startup FPS was 31.4–32.3, not a new gameplay result.
  A separate 75-second normal launch auto-discovered `test_clean` and kept
  presenting frames (later 26.7–29.2 fps); phase/visual correctness is pending.
  Windows Computer Use currently fails to connect to its native pipe, so new
  actual-window verification is pending; do not equate fence progress with
  visual confirmation. See the last section of `docs/bringup.md` for results.
  The paragraph below is Codex's
  earlier history.
- Update: first native x64 D3D11 Release executable built successfully on
  2026-11-01 using isolated worktree `P:\Recomp\xboxrecomp_ss` at `1d9e929`.
  Current generation contains 35,103 functions, zero failures and 10 unresolved
  direct-call stubs. The boot movie visibly plays using native DSP. RGB565 colour
  now renders on D3D11, with a CPU fallback available for diagnosis. ZPASS report
  decoding/RAMHT lookup and the title's D3D software-method callback are fixed;
  full animated menus run about 43–49 fps, versus about 11 fps on the CPU path.
  Sam's rising entrance animation is correct (confirmed by the user). USB/XInput
  is initialized; menu direction/select/back and first-level movement are verified.
  Stream close flushes used pages, and update opens prefetch existing contents
  before appending signatures. Worker stream contexts are initialized lazily.
  Hatshepsut loads with HUD/weapon. An empty cached CMAKE_C_FLAGS_RELEASE left the
  initial Release C code unoptimized. A fresh cache supplies /O2 /Ob2 and
  NDEBUG; CMake checks the Release optimization flags. The spawn scene improved
  from 48–52 fps to
  150–186 fps at automatic 3× scale; the ramp reached 195–205 fps. A normal launch
  also exceeds 120 fps. The user targets 120+ fps across gameplay, so broaden
  validation beyond this first scene before claiming that target generally.
  Read `docs/bringup.md` for evidence. Fresh
  archive-only installation was subsequently verified by Claude as described
  above. `tools/generate.ps1` is the reproducible pipeline.
  User chose D3D11 and explicitly requested performance work.

## XBE facts

| | |
|---|---|
| Title ID | `0x54540004`, North America, built 2002-10-02 |
| XDK | 4928 for all libraries (Turok was 4627, so XDK-specific toolkit fixes may not carry over) |
| Base / entry | `0x00010000` / `0x0003D755` |
| Sections | `.text` (0x2F2D30 bytes) D3D XMV D3DX XGRPH DSOUND WMADEC XNET XPP .rdata .data DOLBY $$XTIMAGE $$XSIMAGE |
| Kernel imports | 124 |
| Debug path | `D:\work\Sources\SeriousSamX\ReleaseX\SeriousSamX.exe` |

The game is built on Croteam's Serious Engine 1. Croteam released that source in 2016
under GPL-2.0: https://github.com/Croteam-official/Serious-Engine. Use it as a reference
to identify functions, structures, vtables and file formats (`.gro` files are Serious
Engine's zip-based archives). The repo has no license yet. If you copy or adapt code
from that source, stop and tell the user first, because it would make this repo
GPL-2.0.

## Machine and tools

- Windows 11, Git Bash and PowerShell 7. Paths are on the `P:` drive.
- Visual Studio Community 2026. CMake is not on PATH:
  `C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe`.
  Build from a Developer PowerShell, or call that path directly.
- Python: `py -3`. capstone 5.0.7 is installed.
- No `gh` CLI. Git pushes work through the stored git credential.
- The toolkit can unpack disc images itself: `py -3 -m tools.xiso ls|get|unpack`.
  You do not need xdvdfs.

## Toolkits

There are two clones next to this repo:

- `P:\Recomp\xboxrecomp`: upstream sp00nznet/xboxrecomp at `f0f8a46` (v0.16.0). It has
  uncommitted Turok fixes in its working tree. **Use only its disassembler**
  (`tools.disasm`), which finds about a thousand more functions than the fork's.
- `P:\Recomp\xboxrecomp_fork`: `MarkPremier/xboxrecomp` (remote `mark`), branch
  `turok-evolution`. This is aknavj's fork, which adds a Direct3D 11 GPU backend, plus
  every runtime fix the Turok work produced (pushbuffer walker, vblank-locked flips,
  anti-aliased surfaces, APU and DirectSound locking, input, Proton). Upstream's runtime
  rendered Turok at about 9 fps on a CPU rasterizer; the fork made it playable.
  **Use this runtime.**

Turok is still being developed in `xboxrecomp_fork`, so give Serious Sam its own
worktree and branch of the fork rather than building against that one:

```
git -C P:\Recomp\xboxrecomp_fork worktree add P:\Recomp\xboxrecomp_ss -b serious-sam turok-evolution
```

Then configure with `-DXBOXRECOMP_DIR=../xboxrecomp_ss`. Commit toolkit fixes on
`serious-sam` as one commit per fix, with messages that say which game needed them.
Check with the user before pushing that branch to the `mark` remote.

The template's `CMakeLists.txt` defaults to `../xboxrecomp` (upstream). Compare it with
`P:\Recomp\turok_evolution_fork\CMakeLists.txt`, which builds against the fork (map file,
`/DYNAMICBASE:NO`, LTCG, the D3D11 sources). Copy what applies, but nothing
Turok-specific.

## Pipeline

Run these from PowerShell. They follow the Turok fork's README, step 3.

```powershell
$xbe = "P:\Recomp\SeriousSam\Serious Sam (USA)\default.xbe"
$out = "P:\Recomp\serious_sam\disasm_out"   # gitignore this

cd P:\Recomp\xboxrecomp
py -3 -m tools.xbe_parser $xbe --json "P:\Recomp\SeriousSam\ss_analysis.json"
py -3 -m tools.disasm $xbe --force -o $out --seed-functions P:\Recomp\serious_sam\seeds\manual_seeds.json
Copy-Item "$out\*.json" P:\Recomp\xboxrecomp_ss\tools\disasm\output\ -Force

cd P:\Recomp\xboxrecomp_ss
py -3 -m tools.func_id $xbe
py -3 -m tools.abi_analysis $xbe
py -3 -m tools.recomp $xbe --all --split 250 `
    --gen-dir P:\Recomp\serious_sam\src\recomp\gen `
    --exclude-manual P:\Recomp\serious_sam\src\recomp_manual.c

cd P:\Recomp\serious_sam
cmake -S . -B build -DXBOXRECOMP_DIR=../xboxrecomp_ss
cmake --build build --config Release --parallel
build\Release\serious_sam_recomp.exe 2> stderr.txt
```

- Create `seeds/manual_seeds.json` before the first run. Copy the format from
  `P:\Recomp\turok_evolution_fork\seeds\manual_seeds.json`, but not its addresses.
- The upstream disassembler takes several minutes. Back up `src/recomp/gen` before you
  regenerate it.
- Check the toolkit docs in `xboxrecomp*/docs/` (`GETTING_STARTED.md`, `pipeline/`,
  `runtime/`) for flags before guessing.

## Lessons from Turok

Apply these from the start.

1. **Never pass `--text-only` to `tools.disasm`.** Without it, the XDK library sections
   (D3D, DSOUND, XPP, XMV) are barely swept.
2. **`--exclude-manual` is required.** Every override in `src/recomp_manual.c` must be
   declared exactly `extern void sub_XXXXXXXX_gen(void);`. With any other form, the
   generator silently drops the generated body.
3. **Missing functions fail silently.** Functions reached only through pointers or
   runtime-built tables (vtables, thunks, the code after a switch jump table) are not
   found. The symptom is a feature that does nothing, or a crash. Grep `stderr` for
   `[ICALL] Failed to resolve VA 0x...`, seed every such address and regenerate.
   Helpers you can copy into this repo:
   - `py -3 -m tools.seed_from_log <stderr> <xbe> --functions ... --seeds ...` (toolkit)
   - `P:\Recomp\turok_evolution_fork\tools\scan_missed_functions.py <xbe> <gen dir>`,
     which finds code after jump tables and gaps in `.text`.
4. **Hangs during start-up are usually a wait on hardware that never answers**, such as
   D3D fence or semaphore waits or audio init spins. Turok's `main.c` defaults
   `RECOMP_PB_EXEC=1`, `RECOMP_AC97_READY=1` and `RECOMP_FB_WINDOW=1` for that reason.
   Check whether the fork already handles each one before adding a game-side wrapper.
   `RECOMP_WATCHDOG_SECS=N` dumps state when the game hangs.
5. **Crashes:** run `py -3 xboxrecomp_ss/tools/symbolize.py build/Release/<exe>.map <RIP>`
   on a `[CRASH]` line. This needs the map file and `/DYNAMICBASE:NO`.
6. **Measure performance with `RECOMP_FPS_LOG=5` only.** Per-frame logging to unbuffered
   stderr halves the frame rate and gives misleading results.
7. **Never call `timeBeginPeriod(1)`.** It slowed XMV movies to 1-5 fps in Turok.
8. **Protect the user's saves.** Run test instances against a copy of the game folder,
   not the real one. Turok used `RECOMP_GAME_DIR=<copy>`, a hard-linked copy with its own
   save data. Scripted menu input once picked New Game and overwrote a real save. Back
   up saves before any automated play.
9. **Some visual oddities are in the original game.** The user has xemu and a real Xbox.
   When you are unsure whether behaviour is a bug, ask the user for a reference
   screenshot rather than chasing it.
   The user confirmed Sam's head rising into the menu is his normal entrance
   animation; no position/transform fix is needed for that sequence.
10. **Before wrapping a missing-file or settings path, check for a C++ throw.**
    `RECOMP_EXCEPTION_TRACE=1` prints each throw's message; `[EH] ... not caught`
    or `[EH] continuation ... is not a label` means the exception support needs
    work, not that the game needs a placeholder file. Verify against `test_clean/`
    with an empty `RECOMP_SAVE_DIR`, never only against prepared data.
11. **Check numeric env switches by value, not presence.** `getenv("X")` is true
    for `X=0`; that bug kept two wrappers on in runs meant to test without them.
12. **Know which thread runs a hook.** The boot movie presents from its own
    worker through the same calls as the main loop (`sub_001A9160`), and guest
    threads must report distinct IDs (`GetCurrentThreadId` reads the KTHREAD at
    `fs:[0x28]` + `0x12C`). Anything that calls Sam's own code from a hook must
    check it is on the main thread.
13. **Widescreen is the engine's own Hor+.** `sub_001D1C00` (projection Prepare)
    is wrapped to widen the view; the toolkit only stretches
    (`nv2a_gpu_set_wide_title_fov`). Don't also enable the toolkit's projection
    divide, and keep 2D (orthographic) draws in the middle 4:3. Pages over the
    green backdrop use `nv2a_gpu_set_wide_layout`: `sub_001A5D00` draws the
    backdrop on to the sides and everything else stays in the middle.
14. **The effects image matters.** `dsstdfx.bin` is the console's reverb and
    crosstalk filter, done natively in the toolkit's `native_effects.c`. An
    image with another program is refused and leaves the sound dry.

## Do not touch

These belong to the Turok project, which another agent is working on:

- `P:\Recomp\turok*` (all of them)
- `P:\Recomp\xboxrecomp_fork`, including its `turok-evolution` branch
- `P:\Recomp\xboxrecomp`'s working tree (run its tools, but don't edit, reset or check
  out anything there)
- `P:\Recomp\save_backup_*`

You may read all of them.

## Working conventions

- Commit to `serious_sam` in small, descriptive commits. Before you push, check that
  no game data is staged (`*.xbe`, `*.gro`, `*.iso`, generated `src/recomp/gen/`, extracted
  assets). `.gitignore` covers these, but check any new file types you add.
- Keep `README.md` current, with the Status section, the exact pipeline commands and
  the runtime switches, in the same structure as the Turok README. A new person should
  be able to rebuild from it.
- Ask the user before releases, force-pushes and anything visible on GitHub other than
  normal pushes to `main`.
- Report what you verified by running it separately from what you only changed.
