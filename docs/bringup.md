# First native build — 2026-11-01

The current target is native Windows x64 with the fork's D3D11 NV2A renderer.
The user chose D3D11 first; Linux/Vulkan work is deferred.

## Verified

- Original USA disc already extracted. XBE entry `0x0003D755`, title
  `0x54540004`, XDK 4928.
- Dedicated toolkit worktree `P:\Recomp\xboxrecomp_ss`, branch `serious-sam`,
  based on `1d9e929`. No Turok source/runtime edits were made.
- Local `.venv` with Capstone 5.0.7; upstream disassembler run with bytecode
  writes disabled and explicit per-game output paths.
- Full disassembly: 1,292,133 instructions, 34,814 function entries.
- Function identification and ABI analysis completed; 2,342 thiscall entries.
- All entries translated: 0 failed, 2,544,138 lines of C in 140 chunks,
  plus dispatch and 12 unresolved direct-call stubs.
- Visual Studio 2026 x64 Release compilation and linking passed, including
  all runtime libraries. Executable: `build/Release/serious_sam_recomp.exe`.
- Boot test used copied disc files in `test_game/`, saves in `test_game/saves/`,
  `RECOMP_FB_WINDOW=0`, `RECOMP_WATCHDOG_SECS=10`, `RECOMP_FPS_LOG=5`.
  It loaded the XBE, initialized kernel/APU/dispatch, and entered guest code.

## Current startup failure

The watchdog dumped state after 10 seconds and ended the process (exit 3).
There is no verified menu or rendered frame. Logs are local ignored files:
`stdout.txt`, `stderr.txt`, `build_log.txt`, `recomp_log.txt`.

The first unresolved indirect target was `0x002BAEA8`, an x87 helper
(`fstp; fstp; fldz; ret`). Many later failures are valid aligned thunks such as
`0x00303410` (`mov ecx, 0x004C11E0; jmp 0x001F90A0`) and `0x002FEDA0`
(`mov ecx, 0x0047DB08; jmp 0x0001A0F0`). These bytes were inspected in the XBE.
They appear to include static object cleanup callbacks. This is evidence of
missing dispatch entries, not yet proof of why startup takes a cleanup path.

The toolkit's `tools.seed_from_log` collected 97 executable/body-checked
candidates into `seeds/runtime_feedback.json`, separate from manual seeds.
It also captured thread context entry points. The current binary was built
before that feedback, so rerun `tools/generate.ps1` and rebuild before retesting.

Next steps:

1. Regenerate with both seed files, rebuild, and repeat the isolated boot test.
2. Check the earliest remaining startup error, rather than assuming later
   cleanup callbacks are the original cause. Inspect CRT initialization if the
   game still enters cleanup.
3. Review the 12 unresolved direct-call stubs individually; one target is
   `0xEA3AEFBC`, so blindly seeding every stub is inappropriate.
4. Enable a visible framebuffer only once boot progresses far enough to test
   graphics. Headless boot does not validate D3D11 rendering.

## Launcher changes

The template referenced upstream-only `xbox_VehMmioFault`, which the fork does
not implement. The launcher now routes APU and OHCI faults through the fork's
actual handlers. It defaults pushbuffer execution, AC97 readiness and framebuffer
presentation on, accepts game/save path overrides, and gives normal Serious Sam
launches a dedicated project-local save root.
Removed example overrides from the manual source comments so the generator's
address scanner does not treat template example addresses as real references.

No Croteam GPL source was copied or adapted. No game data or generated code is
tracked. No GitHub pushes or releases were made.

## Follow-up: kernel import lookbehind

The first boot reported six "extra" kernel imports with impossible ordinals
such as 1364322432. Inspection of the original XBE shows these addresses belong
to the tail of XPP machine code (`0x003A9808` through `0x003A9828`), immediately
before the real import table at `0x003A9840`. The runtime's lookbehind scan was
rewriting any word with its high bit set, including these instruction bytes.

The isolated `xboxrecomp_ss` runtime now restricts extra imports to nonzero
ordinals within the kernel export range. The kernel bridge regression harness
passes with a real extra import across a NULL separator and checks that ordinal
zero, an out-of-range ordinal, and an actual Serious Sam XPP word are preserved.
This proves the image-corruption fix; it does not establish the startup stall's
root cause. The original Turok runtime worktrees were not modified.

## Continuation checkpoint — 2026-11-02

Work is confined to `serious_sam` and `xboxrecomp_ss`. The prior session finished
with project commit `354e21d`; it is not a competing active session. Runtime
import-scan changes were committed locally as `e944891` and `5cfd762`. Additional
runtime and project changes below are saved in the working trees, not yet committed.

### Verified progress

- Regenerated with the 97 observed seeds: 35,103 functions translated, zero
  failures, 10 unresolved direct-call stubs. The full pipeline took about 14 minutes.
- Native Release build passes. A 640x480 framebuffer window opens according to
  the runtime log. No menu or gameplay has been visually verified.
- Fixed `KeWaitForMultipleObjects` resolving guest dispatcher-object VAs as host
  handles. It now resolves shadow timers and title-created events. The kernel
  bridge regression harness passes, including timer timeout/signal and stdcall
  cleanup checks. This fixed the multimedia-timer initialization fatal error.
- Launcher enables `RECOMP_TITLE_KEVENTS`, `RECOMP_HEAP_RECLAIM`, and
  `RECOMP_NV2A_NATIVE_FENCES` by default. Reclamation removed the game's virtual
  memory release fatal; native fences released the first D3D initialization wait.
- Serious Engine reserves stream buffers and relies on page faults to fill them.
  The runtime's committed RAM returned zeros instead. The game-side Open_t wrapper
  at `0x0019F1E0` calls the translated page-in routine `0x0019D980` when
  `RECOMP_STREAM_PREFETCH=1`. Fonts and hundreds of scripts now load successfully.
  No Croteam source was copied or adapted; this uses the translated XBE routine.
- Fatal-error wrapper `0x001A6FF0` prints the game's own message. Arithmetic
  exceptions now produce diagnostics too. `RECOMP_EXCEPTION_TRACE=1` prints
  C++ exception text in the runtime; guest C++ unwinding remains unimplemented.

### Current test configuration and limitation

`tools/boot-test.ps1` uses `test_game` and its own saves, captures output beneath
`analysis/boot_<label>`, and enforces a watchdog/host timeout. It enables stream
prefetch, first-run setting fallbacks, and exception diagnostics. Example:

```powershell
pwsh -File P:\Recomp\serious_sam\tools\boot-test.ps1 -Seconds 30 -Label next -Visible -DspPassthrough
```

`-DspPassthrough` sets `RECOMP_DSP_ACK=0x803A4810`: a diagnostic bypass of the
observed DirectSound command-word wait. It does not emulate DSP command results
or establish working audio, and the address must be rechecked if allocation order
changes. Without it, the current build waits in `sub_00367052` on that mailbox.

Local probes added empty optional files in `test_game`: `DefaultMod.txt`,
`Scripts/PersistentSymbolsX.ini`, `Scripts/Game_startup.ini`, and
`Temp/ConsoleHistory.txt`. All 4,331 Main.gro entries were also extracted as loose
files there, preserving files already present. Standard font files were copied
under `test_game/TDATA/54540004/Fonts` for an isolation probe. These are ignored
test artifacts; original extracted disc files and archives are unchanged.
Whether the loose files/font overrides are still necessary after prefetch has
not been checked.

### Immediate next step

The last executed test (`analysis/boot_settings`) reached a missing optional
`T:\GameSettings.gms` after the shell-settings fallback. Inspection showed its
FileExists helper (`0x001A0420`) opens the file in a try/catch and should return
false when absent; the missing exception dispatch incorrectly lets it continue
as though the file existed. A narrow wrapper now returns false for an absent
first-run `GameSettings.gms`, letting the original caller take its default/save
path. This wrapper **has built but has not yet been boot-tested**. Run the probe
above next and inspect the first C++ exception/fatal, if any.

The other first-run wrapper, `0x00047B70`, retains constructor defaults only when
both shell-settings paths are absent. Both fallbacks require
`RECOMP_OPTIONAL_DEFAULTS=1` (the boot-test script sets it).

All wrapper generated bodies were renamed locally to `_gen`, with exact
`extern void sub_XXXXXXXX_gen(void);` declarations in `recomp_manual.c`.
Regeneration with `--exclude-manual` reproduces those wrapper/body names.
Generated chunks were backed up under `analysis/*_wrapper_backup/` before edits.
No GitHub pushes or releases were made.

## Continuation results — 2026-11-02 (second session)

This section supersedes the earlier immediate-next-step checkpoint. All work
remained in `serious_sam` and `xboxrecomp_ss`; Turok worktrees were only read.

### Verified fixes

- Boot-tested the absent `GameSettings.gms` wrapper. `boot_continue_settings`
  logs both first-run fallbacks, then loads menu textures, player models and
  sounds without a C++ exception or game fatal. The 30-second watchdog exits 3.
- Traced the subsequent main-thread wait to `sub_00026B20`: it waits for the
  boot movie callback to finish. The movie worker was inside D3D Present,
  waiting for the guest event at `0x00316934`. A worker stack dump showed
  `sub_003041E0`, `sub_003097F0`, `sub_003110C0`, `sub_00311100`, and the
  `sub_001A9160` presentation path. Enabling `RECOMP_VBLANK=1` produces claimed
  GPU interrupts and advancing frame counters. The launcher now enables it.
- Switched the APU initializer to `mcpx_apu_init_standalone_mapped` with
  `xbox_ApuPhysicalPointer`. The previous flat RAM pointer missed contiguous
  DMA allocations. `boot_mapped_dsp` and `boot_mapped_native75` pass the initial
  audio command wait with the DSP56300 engine enabled and **without**
  `RECOMP_DSP_ACK` or `RECOMP_APU_DSP_ACK`. APU interrupts are claimed by the
  title. This establishes startup progress, not correct audible output.
- Corrected `-DspPassthrough` in `tools/boot-test.ps1` to also set
  `RECOMP_APU_DSP=0`. Previously it acknowledged a mailbox while still running
  the DSP interpreter; the flat-memory version raised a Windows assertion in
  `dsp_cpu.c:981`. No assertion was observed in the mapped-memory native probes.
- Release build and kernel bridge regression suite pass. The latter includes
  the previous session's guest KTIMER timeout/signal and stdcall cleanup checks.
  Runtime commits: `5317b3c` (multiple-object waits), `ebbdae4` (diagnostics).

### Rendering and remaining blocker

- `boot_visible_passthrough`: 90 seconds, advancing counters at roughly 32 fps,
  but the framebuffer was visually black and the boot movie did not finish.
- `boot_mapped_native75`: the native DSP path also showed black output, with
  counters around 16–31 fps. These are presentation counters, not validated
  game-performance measurements. No menu or gameplay has been verified.
- Backed up isolated saves under `analysis/saves_before_movie_input`, then sent
  one Enter (Start) through the observed game window during `mapped_native75`.
  The movie worker terminated successfully, and new texture setup methods
  appeared. Frames then stopped advancing. The watchdog sampled guest ESP
  `0x00F7EFC8`; saved stack entries include `0x001D87BF` (return from
  `sub_00304180`) and `0x001CE28D`. This is a checkpoint, not a proven hang site:
  cached guest registers may be stale in a tight translated loop. No crash,
  unresolved indirect-call report, or game fatal identifies the cause yet.
- The runtime's current pushbuffer presenter reads PVIDEO registers directly
  from the mapped aperture. An NV2A MMIO-hook initialization probe was removed
  after checking that implementation; the final launcher needs no extra GPU
  model allocation or PVIDEO page trap.

Next: investigate the first draw/texture path after the movie is skipped, using
the native DSP configuration. Capture the native instruction pointer or add a
targeted trace before assuming the saved guest stack names the active loop.
Keep movie decoding/black output as a separate unresolved issue.

### Reproduction and diagnostics

```powershell
pwsh -File tools/boot-test.ps1 -Seconds 30 -Label native -Visible
```

The probe sets stream prefetch, first-run defaults and exception tracing; those
remain explicit bring-up options. `-DspPassthrough` is optional, no longer needed
for the initial audio wait, and remains an incomplete diagnostic bypass.

Runtime diagnostics now include caller/guest ESP and matching returns for the
first 20 `NtWaitForSingleObjectEx` calls. `RECOMP_WATCH_STACK=<guest address>`
adds a bounded 1 KiB memory sample to the watchdog, checking mapped ranges before
each read. Example movie-worker range for the earlier allocation order:
`0x0159CC00`; recheck the spawned-worker stack log before reusing it.

The final build removes the temporary NV2A initialization; `boot_native_final`
tests that exact executable with native DSP and no mailbox bypass. All logs,
generated chunks, disc data and test-save backups remain ignored local artifacts.
The final 30-second probe exits through the watchdog (3), with no logged crash,
fatal, C++ exception or unresolved indirect call. Its movie stream advances to
`0x00403000` bytes (44 read requests), compared with only two requests in the
earlier passthrough snapshot. The movie is progressing internally, although its
visual output is still black.

## Boot movie visible — 2026-11-02

This supersedes the black-screen status above. The boot movie now renders in
the actual game window and finishes naturally at a visible main menu, with no
keyboard/controller input sent during the playback probe.

### Cause and fix

Temporary tracing around XMV GetNextFrame (`0x003176C0`) returned successful
frames. The destination argument is a D3D surface object, not a pixel pointer:
its Data field named contiguous allocations `0x00569000` / `0x005FF000`, with
640x480 packed YUY2 format `0x24`. Dumping through the runtime DMA resolver and
converting a captured frame showed a valid animated intro logo. Decoding was
working. PVIDEO overlay registers were inactive because this title draws the
movie as a textured quad.

The D3D11 pushbuffer path deliberately treated all 16-bit render targets as
depth-only shadow passes. Serious Sam's display target is RGB565, so movie
draws were counted as successful hardware batches without writing any colour.
GPU reports showed zero colour surfaces and zero texture uploads despite
hundreds of movie draws.

`nv2a_pb_exec.c` now sends RGB565 draws with colour writes enabled through its
existing CPU rasterizer on Windows. It synchronizes pending native writes
before reading/updating guest memory. Depth-only passes and other formats keep
their previous native path. This also compiles the relevant CPU primitive path
on Windows; merely rejecting the native batch was insufficient, since Windows
previously skipped unsupported batches instead of falling back.

The temporary XMV trace/dump wrapper was removed from both manual and generated
code after diagnosis. The final executable uses the original translated movie
decoder; no replacement movie playback or game-data patch is involved.

### Verification

- `boot_movie_cpu_visible`: visibly rendered the Croteam animation in the game
  window. Reported presentation rates were about 23–28 fps while initialization
  ran; this is no longer a count of black frames.
- `boot_movie_natural75`: later decoded frames continued advancing, the movie
  worker exited successfully, and the main menu became visible without input.
  Subsequent CPU colour rendering measured roughly 14–19 fps. The visible menu
  has clipping/layout problems and then stops advancing; gameplay remains
  unverified. Sound quality has not been listened to or validated.
- Final Release build passes. `boot_movie_final` tests the final executable
  after removing the diagnostic movie wrapper, with native DSP and no mailbox
  bypass. It also records successful natural movie-worker termination, then
  ends at the configured 75-second watchdog (exit 3), without a logged crash or
  game fatal. Its matching linker map is saved in the probe directory.
- Focused `nv2a_shader_smoke` regression passes with
  `NV2A_GPU_RGB565_ONLY=1`. It exercises the real Windows pushbuffer renderer,
  checks an RGB565 colour pixel and following-memory guard, and checks a packed
  YUY2 movie texture produces the expected red RGB565 pixel. It also checks the
  preceding 32-bit draw after explicitly synchronizing native publication.
- Kernel bridge regression suite passes (1/1).

The broader legacy shader smoke run did not pass during exploration (including
pushbuffer packet checks); it is not claimed as passing. The focused RGB565
mode isolates this change from those unrelated checks.

```powershell
$env:NV2A_GPU_RGB565_ONLY = '1'
& .\build\xboxrecomp\src\d3d\d3d8_smoke\Release\nv2a_shader_smoke.exe
```

CPU colour rendering is a correctness fallback, not native RGB565 acceleration.
Native colour support for 16-bit targets is a future performance improvement.
The separate post-movie menu stall and clipping also remain to be investigated.
Runtime commits are `870420d` (RGB565 colour rendering and regression) and
`5f8ea14` (optional native watchdog sampling), both local on `serious-sam`.

### Diagnostic checkpoint

An optional Windows x64 `RECOMP_WATCH_NATIVE=1` watchdog sample now captures the
guest main thread's actual native RIP/RSP and candidate return addresses. It
resumes the thread before logging, so a held CRT output lock cannot deadlock
the sampler. `boot_movie_natural75` captured RIP `0x145A78CEF` after menu startup;
that address belongs to its instrumented build, whose map was subsequently
replaced. Do not symbolize it against a newer map.

`boot-test.ps1` now saves the matching linker map as `executable.map` inside each
probe directory before launching, so later rebuilds will not invalidate future
watchdog/crash investigations. Decoded frame captures and the temporary trace
wrapper are ignored local artifacts under `analysis/movie_raw` and
`analysis/movie_trace_wrapper.c`. No game data is tracked and no GitHub pushes
or releases were made.

## Normal launcher and Turok workflow (2026-11-02)

The user asked to follow the completed Turok project's approach. Reviewed its
README, launcher, file locator and current runtime history read-only. The intended
milestones are an ordinary executable launch with working defaults and useful
logs, then correct menus and gameplay at native GPU performance. The RGB565 CPU
fallback remains an intermediate correctness measure.

Adapted Turok's game-file locator to Serious Sam's USA XBE SHA-1
`5463f81814860649ce6fae754e34d84b02ed93cb`, `Main.gro` and the movie archives.
Normal startup now selects and remembers the data folder, loads its XBE, and
publishes the same folder to the stream/settings wrappers. It defaults stream
prefetch and optional settings alongside the existing hardware defaults. The local
build uses prepared `test_game` as its developer fallback, with its own saves.
Portable discovery, image extraction and a picker are available, but the complete
fresh-disc installation path has not been verified: the successful local folder
contains the earlier loose assets, fonts and first-run files described above.
The extractor uses a unique temporary directory and never recursively deletes a
pre-existing game directory.

Explorer launches also create and rotate `serious_sam_log.txt` and
`serious_sam_log.prev.txt` beside the executable. Normal disk output is buffered;
fatal/exception reports flush explicitly. Existing redirected stderr is retained
for probes. Log buffering alone did not resolve the startup stall.

### Pending GPU fence

Plain launches exposed a timing-dependent stall during texture loading. Native
watchdog samples identify `sub_003098A0` (XDK BlockOnTime). A read-only process
memory capture gave these concrete values:

- Device `0x003143E0`, flags `2`, next CPU fence `0x1D3`, completed fence
  `[0x80007000] = 0x1CF`.
- Actual submitted/consumed DMA PUT/GET both `0xFC84`.
- The command buffer already contains semaphore release `0x1D1` at `0x8000FD10`,
  beyond PUT. The wait asks for this issued, unsubmitted work.

The manual `sub_003098A0` wrapper submits pending commands using the translated
`sub_00309700` KickOff before the original wait. It only does so for an outstanding
already-issued fence with unsubmitted data, outside pushbuffer recording mode.
Already completed/submitted fences and the next-fence case retain the original
path. Guest registers and the stack are restored before entering the original
wait. The wrapper never writes the completion value: the executor must process
the real semaphore command. The deeper scheduling cause between the movie and
asset-loader threads is not yet proven; this is a targeted bring-up workaround.

### Verification

- Release build succeeds. A normal launch with no probe environment visibly
  played Croteam's animation and naturally reached the partially rendered menu
  (frame 966). Its log/map are saved as `analysis/launcher_fence_fixed_first.*`.
- The final build narrows submission to outstanding fences. Launched this build
  by double-clicking the executable in the user's Release Explorer window;
  Croteam frames visibly advance, without a watchdog or probe settings. It
  naturally reaches the partial menu at frame 965 and stalls there. Its log and
  matching map are saved as `analysis/launcher_final_explorer.*`.
- `tests/fence_submit_test.c` exercises the captured pending-fence condition,
  verifies the guest ABI survives submission, verifies completion is not forged,
  and checks completed, submitted, recording and next-fence cases. Passes 1/1:

```powershell
& $cmake -S tests -B build/manual_tests
& $cmake --build build/manual_tests --config Release --parallel 6
ctest --test-dir build/manual_tests -C Release --output-on-failure
```

Menu layout/clipping and a subsequent stall remain unresolved. Gameplay and audio
quality remain unverified. No changes were made to Turok or its runtime worktree.

## Complete menus and native RGB565 performance (2026-11-02)

The previously incomplete menu was a frame stopped during visibility-query
retrieval, rather than a reason to alter menu positions. A read-only native thread
sample found repeated `sub_00304180` (GetVisibilityTestResult) calls from
`sub_001D8720`, waiting for report byte +12 to stop being `0xFFFFFFFF`.

Two runtime bugs prevented completion:

- GET_REPORT masks bits 24–31 for its type, but compared the still-shifted result
  with the unshifted ZPASS enum `1`. No valid ZPASS command could match.
- The report context was treated as a direct RAMIN offset when numerically small.
  Serious Sam uses handle `12`: actual RAMHT lookup resolves it to instance
  `0x11A0`, descriptor `0002B03D 10000000 00000003`. Reading RAMIN +12 instead
  produced an invalid descriptor. Report contexts now always resolve through RAMHT.

After these fixes, the full background, text and Sam animation render. The user
confirmed that Sam rising from below the screen is the original entrance
animation. No position/transform changes were made for it.

A later infinite wait at `0x00316944` revealed the missing D3D software-method
callback. The title's ISR invokes `sub_0030B9C0` with ECX `0x003167A0` and one stack
argument. Its type-5 case calls KeSetEvent at context +`0x1A4` (device +`0x2564`).
The launcher now registers this routine after dispatch initialization, following
Turok's integration pattern with Serious Sam's own addresses. This also restores
the driver's deferred pushbuffer fixups. A 100-second probe sustains menu animation
instead of sleeping forever in the completion event.

### Performance

RGB565 colour targets now use the native D3D11 renderer. Internally their colour
textures are BGRA8; uploads expand RGB565, and required guest-memory publications
pack it back while preserving guest pitch, row padding and written regions.
Snapshots and cache identity include the guest byte width. GPU rendering and
direct presentation avoid the old CPU per-pixel rasterizer. Native 16-bit passes
without colour writes retain the depth-only path. The CPU fallback remains
available with `RECOMP_CPU_RGB565=1` for comparison.

Measured with `RECOMP_FPS_LOG=5`, native DSP, the same prepared game data and no
per-frame trace:

| Probe | Sustained menu samples |
|---|---|
| `boot_menu_software_methods` — CPU RGB565 | approximately 10.7–12.1 fps |
| `boot_menu_native_rgb565` — native, automatic 3× scale | approximately 43.3–48.2 fps |
| `boot_menu_native_1x` — native, original resolution | approximately 43.7–48.8 fps |

The early movie samples in those logs are separate from menu performance. Lowering
render scale gives little menu benefit here, so automatic scaling remains the
default. More performance work should profile guest/DSP execution and synchronization
before sacrificing image resolution. These are menu measurements, not gameplay.

### Verification and remaining work

- Final x64 Release build succeeds. The normal executable, without probe settings,
  visibly reaches the complete animated menu and later enters its idle attract
  movie. The captured normal-run log/map are `analysis/menu_native_final_normal.*`.
- Focused `NV2A_GPU_REPORT_ONLY=1` shader test passes, including unsupported report
  type, the real small-handle lookup, ready/result fields and an adjacent guard.
- Focused `NV2A_GPU_RGB565_ONLY=1` passes on native rendering and with the CPU
  fallback enabled. It checks exact colour and YUY2 conversion, padded rows,
  trailing guards, clear/background preservation and a guest CPU edit between
  partial draws. A direct `nv2a_gpu_draw` assertion ensures native acceptance;
  silently falling back cannot satisfy that check.
- The normal-run startup log still contains occasional recoverable pushbuffer
  desync reports. They did not prevent this run reaching the complete menu, but
  stability across level loads remains unverified.
- Menu input and actual gameplay are not yet verified. Keyboard input attempts
  did not establish menu navigation; no claim of playable controls is made.
  The later action-looking screen was the recorded attract movie, not gameplay.
- Runtime commits: `2dd4d90` (query completion) and `f8f9936` (native RGB565).
  Turok and its runtime worktree remain unchanged. No pushes or releases were made.

## Controller input and first level (2026-11-02)

The launcher previously handled OHCI faults but never initialized the controller.
It now initializes host input and OHCI after mapping guest memory and defaults
USB on with four root ports, pad on root port index 2, and automatic XInput slot
selection, following Turok's bus setup. An Xbox/XInput pad is detected in host
slot 0. Live test reports injected through the existing USB controller path
verify D-pad and left-stick menu movement, A opening Options, B returning, Start
skipping the movie, and left-stick movement in Hatshepsut. The diagnostic input
file is only enabled by `RECOMP_PAD_LIVE`; ordinary launches use the host pad.

Selecting Options exposed a stream-save bug: committed guest RAM never invokes
the engine's access-violation handler, leaving its two-page flush window empty.
Close at `0x0019F5E0` now calls the original WritePage (`0x0019D880`) for all used
pages of writable file streams before the translated close releases the buffer.
Read-only and archive streams are excluded. Seek high-water and partial final
pages are retained. A focused regression publishes multiple patterned pages to a
temporary file before destroying the buffer and verifies exact bytes and guest
register/stack preservation, including a backwards seek and exact page boundary.

Update mode (`Open_t` mode 2) also needs existing data loaded before modifications.
Without this, appending the signature rewrote the prior contents as zero bytes.
The wrapper measures the original FILE with the translated seek/tell routines,
prefetches through the original ReadPage and retains the file high-water mark.
Settings now contain 49,152 bytes plus the 20-byte signature; profiles contain
4,194,304 bytes plus the signature. A profile initially contains the game's TEMP
placeholder; after a successful first level it begins `GAMESESV` and has a real
saved state. Diagnostic failed files/UDATA were preserved under `analysis/`.

A loader worker also opened message streams with its engine TLS stream flag
unset, causing an uncaught C++ exception. When the global stream system exists,
Open_t now invokes the translated per-thread stream initializer `0x0019D290`
on such a worker while preserving the caller's guest state. The prepared test
data additionally needs an empty optional `Data/ExcludedEditorModels.lst`.

`boot_first_level` reaches real Hatshepsut gameplay with HUD, pistol and rendered
world; forward input moves from the spawn platform toward the temple ramp.
Initial diagnostic captures are approximately 50 fps. They include GPU reporting
and sampling overhead and are not the final performance baseline. CPU sampling
finds the main thread fully occupied, with `recomp_fp_round24` a prominent self
hotspot; the APU/DSP thread is also busy. The user requests 120+ fps gameplay.
No claim of that target being achieved is made. Extended play, combat, audio
quality, clean archive-only setup, and stability across levels remain to verify.

## Release optimization and 120+ fps first-level measurements (2026-11-02)

The original local CMake cache had empty `CMAKE_C_FLAGS_RELEASE` (and empty C
flags for the other configurations). Selecting Release and enabling LTCG did
not itself enable the compiler optimizer. Native disassembly confirmed an
out-of-line helper with stack spills and a CRT memcpy call for an eight-byte
copy. C++ GPU code already had its normal Release optimization flags.

The project now explicitly adds `/O2`, `/Ob2`, and `NDEBUG` to Release builds
before adding the runtime subdirectory. This fixes both translated game C and
runtime C even with that existing cache. The executable shrank from approximately
106 MB to 31 MB. Floating-point precision behavior is unchanged; an experimental
rounding-helper rewrite gave no benefit on the unoptimized build and was removed.
The isolated runtime worktree has no changes from this experiment.

Measured with native DSP, native D3D11 RGB565, automatic 3× rendering on the
3440×1440 monitor, `RECOMP_FPS_LOG=5`, and no GPU/input reporting:

| Run / scene | Five-second FPS samples |
|---|---|
| `boot_gameplay_baseline`, active Hatshepsut spawn | 46.6–51.5 (mostly 48–49) |
| `boot_gameplay_optimized`, same active spawn | 150.3–186.3 |
| Same optimized run, moving onto ramp / active enemy | 194.6–204.5 |
| Normal executable launch, active spawn | 140.2–175.2 initially, 157.5–161.5 after resuming |

Loading movies, the loading-screen flyover, and paused frames are excluded from
the gameplay comparison. The 120+ fps target is reached in this first-level
sample, not established across the complete game. The normal launch reloaded the
signed GAME profile without a settings exception. A subsequent idle-voice crash
is tracked separately below; it must be fixed before calling this stable play.

## Takeover: exception handling and clean installs (2026-11-02, Claude Code)

Codex ran out of credits mid-task; this section picks up from its last state.

### DirectSound idle-voice guard (committed `c17fe13`)

Codex's uncommitted wrapper for `sub_00367844` was correct: the crash at return
`0x00367891` was Unlink with `this=0` for a voice whose owner had left
DirectSound's table at `+0x328`. Its `ret 4` handling matches the generated
body (`esp += 8; return;`). With it, `boot_audio_idle_fixed` ran 50 s further.

That run then crashed at `sub_002B6E33 + 0x269`, the C runtime's heap
allocator (called from the engine's file loading, `0x00197B9B` -> `0x00194DF9`),
reading guest `0xFFFFFFF5` with `esi = 0`. This looks like heap corruption or a
bad free and is **not yet investigated**. It happened after firing in
Hatshepsut (`rt:10000`), about 105 s into the run.

### Release flags

The old `build/` cache had every `CMAKE_C_FLAGS_*` empty, including Debug and
the base `/DWIN32 /D_WINDOWS`, from a broken first configure. A fresh configure
gets `/O2 /Ob2 /DNDEBUG`. The forced options are replaced by a configure-time
check that stops with instructions if `/O2` is missing.

### Guest C++ exceptions (toolkit `3f45f57`)

`RtlRaiseException` used to log a throw and return to the throw site. Serious
Engine reports a missing file by throwing and catching, so every optional file
on `T:` needed a placeholder or a wrapper. The toolkit now:

- walks the SEH chain for C++ throws as the kernel does, pushing the
  dispatcher's own registration that `_UnwindNestedFrames` and
  `_JumpToContinuation` (`0x002B4625`) expect;
- in the generator, finds try-block registrations through their
  `mov eax, FuncInfo; jmp __CxxFrameHandler` (`0x002B46AE`) thunks, labels each
  catch continuation, and arms a native `setjmp` anchor where the registration
  is linked into `fs:[0]`;
- turns `_JumpToContinuation`'s `jmp eax` into a `longjmp` back to that anchor.

Coverage: 160 anchors; 181 of 190 continuations (167 by label, 14 by tail call
where the analysis split the continuation into its own function). The other 9
are inside a different piece of a split function and log
`[EH] continuation ... is not a label` if reached.

The two settings wrappers (`sub_001A0420` GameSettings.gms, `sub_00047B70`
shell settings) said they existed "until guest C++ unwinding exists" and are
removed, along with `RECOMP_OPTIONAL_DEFAULTS`. They also had a bug: they
tested `getenv(...)` for presence, so `RECOMP_OPTIONAL_DEFAULTS=0` still
enabled them.

### Clean install verified

`test_clean/` holds only `default.xbe`, `Main.gro` and `Movies0-5.gro`
(hard links to the extracted disc). `clean_play3`: empty save folder, no
placeholders or wrappers. Player Name -> intro story -> Hatshepsut with HUD and
knife at about 185 fps. Seven throws, all caught: `DefaultMod.txt`,
`Scripts\PersistentSymbolsX.ini`, `Scripts\Game_startup.ini`,
`Temp\ConsoleHistory.txt`, `Data\SeriousSam.gms`,
`Data\ExcludedEditorModels.lst`, and "Chunk ID validation failed" (first-run
settings).

### Open: intermittent fence stall at the boot movie

4 of 15 clean runs froze during the Croteam movie while the main thread loaded
textures. Native samples put the main thread in `sub_003098A0_gen` (XDK
BlockOnTime) every time: requested fence `0x4E5`, completed `0x4E3`, GPU idle
(`PUT == GET`). The executor writes every semaphore release it sees without
filtering, so the releases for `0x4E4`/`0x4E5` never reached it. Codex's
wrapper only covers a fence issued but not yet kicked off at entry. The
prepared `test_game/` (loose files, faster loads) did not stall in 4 runs on
the same build, which points to a timing race between the movie worker and
the loader rather than to exception handling. Next step: dump the device
(`0x003143E0`: `+0` put, `+0x2C`, `+0x30` next fence) and the pushbuffer
around `PUT` when it stalls (`RECOMP_WATCH_STACK=0x003143E0` is wired up for
this but did not reproduce in 5 runs).

## Thread identity and intro-race investigation (2026-11-02, Codex)

Toolkit commit `6c87b8c` fixes a synchronization defect found while investigating
the intro stall. The title's XAPI `GetCurrentThreadId` at `0x0003E560` reads
`fs:[0x28]`, then `[record + 0x12C]`. The main record's ID was zero and workers
inherited the same record pointer. A live pre-fix memory read confirmed
`[0x4028] = 0x00760000`, `[0x0076012C] = 0`.

Serious Engine's recursive lock routines (`0x001F76A0`, `0x001F75F0`) compare
that ID with the owner at lock `+4`. Distinct threads therefore mistook an
already-held lock for recursion and entered together. This can race shared
engine state. It is a plausible contributor to the intro submission race and
shell-parser/allocator failure, not proof of either failure's cause.

The loader now stamps the main record with its host thread ID. Each worker's
TIB allocation includes a private current-thread record with that worker's ID.
The existing shared RW pointer and private image TLS/SEH initialization are
preserved. The allocator's existing no-TLS early return is unchanged; this
regression covers images with a TLS directory, including Serious Sam.

Validation:

- `tests/thread_identity` in the toolkit loads a synthetic XBE, starts three
  workers and checks distinct nonzero IDs, private records, the shared RW
  compatibility pointer, SEH heads and recursive-lock exclusion. The test fails
  against the original committed memory implementation and passes with the fix.
- Release game build succeeds. Kernel bridge regression passes; all three game
  manual-wrapper regressions pass.
- Memory regressions: default, heap reclaim and 128 MB extended-VMA modes pass.
  The 64 MB extended-VMA test fails eight assertions because it never selects
  64 MB and the runtime defaults to 128 MB. An isolated build using the original
  committed memory implementation reproduces the same eight failures. No memory
  allocation or RAM-size policy was changed by this fix.
- Before the fix, 20 archive-only startup probes of 25–30 s, plus two longer
  probes, did not reproduce the freeze this session. After the fix, 20 more
  30-second probes completed with advancing fences and no detected stall or
  crash. Each run uses archive-only assets in `test_clean` and its own empty
  save directory. Startup FPS samples were 31.4–32.3; these are not gameplay
  measurements and establish no performance improvement.
- A separate 75-second launch from `build/Release`, with all inherited
  `RECOMP_*` switches cleared except an isolated save directory, FPS logging
  and the watchdog, automatically discovered `test_clean`. Frame presentation
  continued throughout with no crash; later samples were 26.7–29.2 fps. The
  phase was not visually verified. This confirms normal file discovery and
  continuing presentation, not menu correctness or playable performance.

Evidence is retained in `analysis/intro_race_baseline*`,
`analysis/intro_identity_fixed`, `analysis/test_identity_baseline.txt`, and
`analysis/build_thread_identity*.txt`; the normal-launch logs are under
`analysis/intro_identity_normal`. The local `analysis/repro_intro.py`
monitors next/completed fences and ring PUT/GET, captures a stalled device and
ring, and leaves only a detected stalled probe alive for inspection.

Actual-window verification is pending this session: the Windows Computer Use
helper fails to connect to its native pipe, including after its documented
retry/reset procedure. Fence progress and FPS logs are diagnostic evidence,
not a substitute for visual confirmation. Do not close the intro-freeze or
post-firing-crash issue yet, or claim a menu/movie performance improvement.

## Options screen: bounded clears and RGB565 (2026-11-02)

Toolkit `0938eda` fixes the cyan Options background and missing upper rows in
the user's screenshot. The same defect reproduced in a fresh-save pause menu
and the main menu, on both D3D11 and the diagnostic CPU RGB565 path.

The slider code was requesting sensible small fills. The pushbuffer contained
inclusive clear edges, for example x=351..436, y=174..187, and packed RGB565
colour `0xFFE0` for yellow or `0xCCC0` for gold. The executor recorded
`SET_CLEAR_RECT_HORIZONTAL/VERTICAL` but ignored them when clearing. Every
slider erased the whole screen, including the preceding labels and background.
It also interpreted the packed colour as ARGB; `0x0000CCC0` produces cyan.

The executor now intersects the requested clear rectangle with the surface
clip, handles inclusive maximum edges, and preserves surrounding pixels. The
software path writes the packed 16-bit clear value directly; the D3D11 adapter
expands RGB565 to its ARGB clear API. Native partial clears use the existing
scissored clear shader, preserving GPU rendering rather than reading back the
whole surface for each slider. Full clears retain the fast path. Depth/stencil
clears use the same bounded region and keep the unselected component.

Validation:

- New toolkit `tests/nv2a_clear`: real NV097 dispatch and pixel-byte checks for
  RGB565, ARGB, inclusive rectangles, unchanged surrounding pixels/pitch padding,
  off-surface rectangles, later full clears, Z16, and separate Z24/stencil
  clears. Both CPU and GPU/readback tests pass. An isolated build using the
  original executor fails both at pixel (0,0), which was wrongly overwritten.
- Release game builds successfully. Temporary diagnostics in generated chunk 1
  were removed; its hash matches the pre-investigation backup.
- `options_fixed1` visibly restores the green background, Music Volume, FX
  Volume, Headphones, Brightness, Blood Color and Gibs. Controller input changes
  sliders and toggles without corrupting the layout.
- The fixed normal executable automatically discovers `test_clean`. Using only
  the probe's save directory, `options_normal_fixed` reloads Music Volume 0.7,
  Headphones Yes, altered brightness, Blood Color Hippie and Gibs Off after
  restart. The original user profile was not used for these changes.
- X opens the default-settings confirmation; choosing Yes restores the normal
  slider values, Headphones No, Blood Color Red and Gibs On, with the layout
  and background intact.
- A normal-launch smoke test reaches Hatshepsut with world, HUD and weapon
  intact. Opening Options from the gameplay pause menu also shows the complete
  green layout. This is a short rendering check, not extended combat validation.
- The optional older `nv2a_texture_cache` harness cannot link: it lacks stubs
  for `nv2a_pb_exec_batch_spans` and `xbox_FramebufferSize`. Those references
  predate this change. The new clear regression links the real runtime and
  passes; no unrelated test harness was changed.

Captures are **runtime framebuffer dumps**, not Windows window captures. They
match the user's supplied screenshot before the fix. Local evidence:
`analysis/options_before.bmp`, `analysis/options_after.bmp`,
`analysis/options_probe1`, `analysis/options_cpu2`, `analysis/options_trace1`,
`analysis/options_fixed1`, `analysis/options_normal_fixed`, and
`analysis/test_nv2a_clear*.txt`. Diagnostics enable readbacks and dumps, so
their FPS values are not a new performance baseline.

The fixed executable and matching map are installed under `build/Release`.
The previous exe is backed up at `analysis/serious_sam_before_options.exe`;
renaming it allowed updating the launch path without terminating the user's
running old session. Relaunch to use the fix. CMake's temporary diagnostic
output-directory override was removed. No Turok worktree was modified; its
shadow maps have not been visually retested with this isolated runtime fix.

## Menu performance and video presentation (2026-11-03)

The matched menu benchmark improved from **31.5 fps to 76.8 fps** at automatic
3× rendering. Measurements use `RECOMP_FPS_LOG=5` without frame dumps, batch
reports or sampling, on the animated main menu. The old build ranged from
28.8–33.4 fps with worst frames of 92–202 ms; the optimized build ranged from
72.1–89.0 fps with worst frames of 19–34 ms. These are local menu measurements,
not proof of sustained 120+ fps throughout gameplay.

Two changes account for this improvement:

- Toolkit `668b7f5` forces the common 24-bit x87 rounding path inline. Ordinary
  float-range magnitudes take one range comparison and a float conversion;
  unusual exponents keep the original exponent-preserving slow path. Precision
  and host rounding modes are unchanged. Four million binary64 patterns plus
  boundary, NaN, infinity and signed-zero cases match the original helper under
  all four host rounding modes. Math alone measured 34.6 fps.
- The engine's SwapBuffers call to BlockUntilVerticalBlank returns immediately
  when the native presenter is configured without vsync. Native stack sampling
  found 50 of 80 main-thread snapshots in that wait. The override checks the
  specific return address `0x001A95B8`; direct XMV wait sites and unknown callers
  retain the original function. Vsync intervals 1–4 retain the wait too. Toolkit
  `b83918f` exposes the existing presentation interval to the title wrapper.

The four game wrapper tests and both precision tests pass. A separate generation
into `analysis/menu_gen_verify` confirms that `--exclude-manual` retains the
original generated wait body and produces the optimized precision header:
35,103 functions, zero translation failures, ten unresolved direct-call stubs.
Runtime framebuffer captures in `analysis/menu_perf_normal_visual` show the
complete animated menu. Dump/readback runs are not performance baselines.

The user confirmed that movies showing 1000+ fps still animate at normal speed.
An older diagnostic run already showed repeated full-screen 640×480 YUY2 draws
at 1400–1900 fps; this was not introduced by the menu wait override. Video
presentation now has a separate `RECOMP_VIDEO_FPS_CAP`, default **200** in the
Serious Sam launcher. Set it to `0` to disable. The executor identifies actual
full-screen/letterboxed packed-YUV draws rather than a stale texture binding,
and also handles the PVIDEO overlay. A normal menu/world draw removes the video
limit. The decoder and audio clocks are unchanged. A lower global numeric cap
still takes precedence; explicit global `vblank` remains supported.

The initial 60 fps trial held 60.0 fps across six measured periods, but the user
reported stutter and requested 120, then 200. The 120 trial settled at
119–120 fps. Deadline tests cover 60/120/200 pacing,
late frames, changing caps, entering video and returning to unlocked rendering.
Empty flips retain the preceding surface's video classification, avoiding a
deadline reset between video draws. The installed build's logging-only attract
movie trial averaged **195.0 fps**, ranging 190.2–197.9 across five complete
five-second periods. This is presentation throughput, not decoded frame rate.
The exe SHA-256 is
`A3C7BC14AE15420B35B56B8974EA2D581DCAA1E700FC73781AEEAB6D3C33140B`;
its matching map is installed under `build/Release`. The preceding menu-optimized
exe is `analysis/serious_sam_before_video_cap.exe`. The temporary CMake output
override was removed. Toolkit video pacing is commit `94e9418`.

Evidence: `analysis/menu_perf_baseline4/measurement.json`,
`analysis/menu_fp_fast1/measurement.json`,
`analysis/menu_native_pacing1/measurement.json`,
`analysis/menu_perf_scene2/stacks_main.txt`, `analysis/video_cap_attract1`, and
`analysis/video_cap120_attract1`, and `analysis/video_cap200_final`. All probes use separate save directories and
archive-only `test_clean` assets. The speculative high-resolution vblank timer
experiment regressed performance and was discarded; it is not in this build.

### Gameplay profiling with the 200 fps video build

The normal installed exe auto-discovers archive-only `test_clean`. A fresh-save
script reaches Hatshepsut through Select Player, skill selection and the NETRICSA
Start prompt. Runtime framebuffer dumps show the world, HUD and pistol intact
(`analysis/gameplay_profile_visual1`). No video cap is applied to this scene.

A separate run without framebuffer dumps or renderer reports averages **184.9
fps** at spawn (182.1–187.0 over six complete five-second periods). After a
six-second forward-stick input, the next measurement has median 161.8 fps,
range 157.9–221.1; the changing view makes its 172.6 fps average a less useful
comparison. These are two short first-level samples, not sustained combat or
whole-game validation. Evidence is in
`analysis/gameplay_perf200_baseline1/measurement_spawn.json` and
`measurement_after_forward.json`.

Native unwound sampling is performed separately from those FPS measurements.
Of 160 title-thread samples, 18 stop in the straight-line matrix/vector helper
`0x00231BF0`, 15 in `0x00228970`, and 10 each in `0x0021DEF0` and the model
rendering routine `0x001C6840`. Most samples belong to the scene-rendering call
tree under `0x002272B0`. The executor thread is waiting in its own loop in 109
of 160 samples; DMA ownership checks and GPU ordering waits each account for
nine samples. This points first to CPU-side geometry/model work, rather than
render resolution, as the next optimization target. It does not measure GPU
hardware utilization.

In particular, the hot leaf helper repeatedly loads/stores the TLS-backed x87
stack and masks its index between arithmetic instructions. A narrowly guarded
generator optimization that keeps straight-line leaf FPU state in native
locals/registers is a promising next step. It needs bitwise differential tests
covering every initial stack position, all stack slots, guest rounding modes,
registers and guest-memory effects before enabling it. No such generator change
is included in this build, and guest C++ exceptions/call-boundary FPU state must
continue to work. Stacks: `stacks_title.txt` and `stacks_gpu.txt` beside the
measurements. No GPL engine code was copied.

## Upright stains and light halos through walls (2026-11-03)

The user supplied two gameplay screenshots: a blood stain standing vertically
above the floor, and torch halos visible through walls. Both have concrete
implementation defects, with separate fixes.

### Extended x87 operands and stain pitch

`fld xword ptr [0x00464F82]` in the original CRT asin endpoint loads an 80-bit
pi/2 constant. The lifter handled 4- and 8-byte operands, then incorrectly fell
back to `MEMF` for a 10-byte operand. Its low four bytes decode to approximately
`7.886e-19`, so asin(+/-1) returned nearly zero. The stain placement's ground
normal became nearly zero pitch instead of +/-90 degrees.

The runtime header now converts the explicit-significand x87 format to the
existing binary64 stack, with one rounding step, including directed rounding,
subnormals, signed zero, infinities and NaNs. The lifter emits extended loads
and stores for 10-byte operands. This does not change the stack to full 80-bit
arithmetic or relax the existing precision rules.

Validation:

- Twelve lifter FPU tests pass, including 10-byte operand dispatch.
- All three precision tests pass. The new extended-memory test covers the exact
  pi/2 encoding, rounding boundaries and one million finite binary64 round trips
  through extended storage across all four host rounding modes.
- `analysis/angle_probe` compiles the actual generated CRT and direction-to-angle
  functions against original disc constants. Both 24- and 53-bit guest precision
  modes return asin(+/-1)=+/-pi/2 and ground-normal pitch +/-90 degrees, with the
  expected guest stack balance. Replacing only extended loads with the previous
  float loads reproduces the near-zero result and fails the same test.
- Full generation still translates 35,103 functions with zero failures and ten
  unresolved direct calls. Only four chunks plus generated headers differ from
  the preceding generation. Original generated files are backed up in
  `analysis/gen_before_ext80`. Final generation is independently compared below.

### Real occlusion counts

`report_zpass` previously returned `clip_w * clip_h` regardless of depth tests.
`CLEAR_REPORT_VALUE` and `SET_ZPASS_PIXEL_COUNT_ENABLE` did nothing. This made
every tested light visible to the title, including lights behind walls.

The native backend now brackets counted draws with D3D11 occlusion queries,
accumulates across enable/disable intervals until reset, and normalizes scaled
and multisampled target samples to guest pixels. Reports wait for their actual
results. CPU raster survivors contribute separately. Result and timestamp are
written before the completion word is published.

The native regression draws a depth-writing wall, verifies zero samples behind
it and 1024 visible pixels in front, even with colour/depth writes disabled.
It also checks cumulative reads, disabled counting, reset while enabled and 2x
rendering. Both CPU and GPU clear/report tests pass, exercising real NV097 method
dispatch, the small RAMHT handle, report DMA resolution, unknown report types,
completion and preservation of following memory. An empty query returns zero.

Local evidence: `analysis/build_effects_query.txt`, `analysis/effects_query1`,
`analysis/gen_ext80_log.txt`, `analysis/angle_probe`, and
`analysis/build_effects_final*.txt`. Captures are runtime framebuffer dumps;
Windows Computer Use still cannot connect to its native pipe after retry/reset.
The isolated run reached gameplay and killed enemies, but the user's specific
stain/halo views have not been visually reverified yet. The user offered to test
the new build. Do not mark both screenshot issues visually verified from these
mathematical/GPU regressions alone, or use capture-run FPS as a benchmark.

Only the isolated Serious Sam runtime and project were changed. Croteam's public
source was consulted to identify effect routines; no GPL source was copied or
adapted. No game files or generated game C are staged for commit.

Toolkit commits: `9e5281d` (extended operands) and `2b25ed3` (occlusion).
Independent final regeneration under `analysis/gen_ext80_verify` is byte-for-byte
identical to every installed generated file. The Release build succeeds and is
installed with its matching map at `build/Release/serious_sam_recomp.exe`, SHA-256
`0ACD1AB409F1E2957183F945D4E0F30B35102FE371978DD59257F3F54648D646`.
The preceding executable is `analysis/serious_sam_before_effects.exe`.
CMake's temporary output-directory override was removed. The existing 200 fps
video default and unlocked menu/gameplay policies remain in place. No new
logging-only gameplay performance comparison was made for real occlusion yet;
query completion now waits for GPU results and its cost needs measurement.

## Slow-area readback and visibility stalls (2026-11-03 evening)

The user reported loading-screen presentation around 23 fps and a Hatshepsut
combat view dropping to 34–45 fps. A read-only save snapshot was taken while
the game was closed (`analysis/perf_save_snapshot`), retaining sparse files with
Robocopy `/SPARSE:Y`. Before/after instances use separate copies and the user
positioned the camera in the slow view with their Xbox controller. No scripted
input or test instance wrote to the original save folder.

Logging-only measurements, with no framebuffer captures or renderer timing:

| View | Mean fps | Five-second period range |
|---|---:|---:|
| Before, user-positioned slow view | 37.2 | 33.6–40.8 |
| After, same area/view | 142.9 | 140.2–145.5 |

Each measurement lasts 15 seconds and discards the first partial period,
leaving two complete five-second periods. This is a short live comparison,
not a deterministic replay; actors and animation continue. The user independently
reported about 140 fps in this view and about 300 elsewhere after the update.
Do not generalize that result to every level or heavy combat situation.

Before sampling, native unwound stacks were captured separately from FPS
measurement. The GPU executor had 56/80 samples under full synchronization,
including 38 publishing RGB565 pixels to CPU RAM, plus 11 in synchronous ZPASS
reads. The title had 36/80 samples in D3D fence waits. A read-only native target
cache inspection showed two views of the same 640×480 depth allocation: one
1920×1440 and one 640×480. Colour-masked visibility/model depth passes were
being classified as new unscaled shadow targets. Switching back to colour
created a conflicting alias, forcing publication of the whole dirty frame.

Toolkit `92bb1fb` records actual scene-depth ownership and reuses its scale in
later depth prepasses/queries. Separate true depth-only shadow targets remain
unscaled. ZPASS reports now queue immutable counter snapshots and complete
through nonblocking polling even if PUT stops. Counter resets cannot recycle
queries still owned by pending reports. Reports complete in submission order;
fence mirrors/events cannot retire past their pending memory writes, and GPU
semaphore releases drain reports before publishing their release values.

After profiling, no full-frame publication/layout sync path appeared in 80
executor samples; it waited for work in 33 samples. The title's fence-wait
samples dropped to 2/80. A native cache inspection showed one scaled depth
owner. Geometry/model work now dominates the title thread; the audio thread
also spends substantial time scanning contiguous allocations. These are the
next profiling targets, not changes already included here.

Loading/NETRICSA sampling found 76/100 title samples in the presenter's explicit
BlockUntilVerticalBlank at return `0x001DA528`. The wrapper now follows the
native presentation interval at that site as well as the engine swap site.
Enabled vsync and the other two direct wait sites retain their old semantics.
Decoder/audio timing is unchanged. The updated run logs about 64 fps in the
pre-gameplay loading/message stage. This is presentation throughput, not the
decoded movie frame rate or a measurement of total asset-loading time.

Validation: the native ZPASS regression checks hidden/visible pixels, scaled
scene-depth reuse both with and without query counting, a separate native-size
shadow target, pending snapshots across resets, FIFO empty reports and drain.
Both CPU/GPU clear-report regressions pass; the GPU case verifies asynchronous
real NV097 report dispatch completes after polling with submission stopped.
All four title wrapper tests pass, including the loading presenter, retained
wait sites, enabled native vsync and guest register/stack preservation.

The installed exe and matching map are under `build/Release`; SHA-256
`55A6DEDAEC0815F69DBBC890C69A1382C5AD5A1570EB95BB2F8EBA5C88DA7C5C`.
The previous executable is `analysis/serious_sam_before_async_perf.exe`.
CMake's temporary output override is removed. The user-controlled after-test
window uses `analysis/perf_user_after/saves`, not their original profile.
No Turok worktree was modified and no shared shader cache was cleared.

Evidence: `analysis/perf_user_control/measurement.json`, `stacks_gpu.txt`,
`stacks_game.txt`, `summary_gpu.txt`, `summary_game.txt`;
`analysis/perf_user_after/measurement.json` and `stacks_*.txt`/`summary_*.txt`;
`analysis/perf_slow_visual` (loading-stage diagnostic only);
`analysis/build_perf_final.txt`, `build_zpass_scene_owner_test.txt`, and
`build_report_async_test.txt`. Baseline raw stacks require the prior map at
`analysis/effects_final_build/serious_sam_recomp.map`.

## Persistent helper-shader caching (2026-11-03 evening)

At the user's request, Turok's shader-cache implementation and README were read
without modifying that worktree. Sam already has the same default-on persistent
cache and background guest-shader compilation. Its cache key includes shader
source, defines, entry point, profile and compile flags. Writes use temporary
files and atomic replacement. The default directory is
`%LOCALAPPDATA%\xboxrecomp\shadercache`; `RECOMP_SHADER_CACHE=0` disables it.

Nine native helper compile calls still bypassed persistence: scale blit (three),
MSAA depth resolve (two), presentation (two), and partial rectangle clears (two).
They now use the existing cache with the same source, entry points and flags.
No changes to shader mathematics or rendered quality are involved. Startup logs
identify the cache directory, and GPU reports now distinguish actual source
compiler calls from bytecode hits/background shader installation.

The extended native graphics fixture exercises clears, scaled targets and MSAA
depth publication as well as real visibility queries. A cold/warm regression
runs it in two separate processes using a newly generated private directory:
**12 source compiles / 0 disk hits cold; 0 source compiles / 12 disk hits warm**.
Both tests pass. Normal query tests disable persistence; the restart regression
does not touch the user's shared cache. This confirms repeated source compilation
is avoided for the exercised paths, not that all game stutter is shader-related
or that never-before-seen materials need no initial compilation. The preceding
slow-view 37.2-to-142.9 fps comparison predates this cache extension.

Evidence: `analysis/build_shader_cache_tests.txt` and
`build/nv2a_zpass/Testing/Temporary/LastTest.log`. Normal-executable verification
and final installation details follow below.

Toolkit `9cbe1ef` contains this extension. Normal game verification uses a
fresh private cache (`analysis/shader_cache_game_private`) and isolated saves:
the first run compiled 24 programs as boot progressed into the menu, then a
restart of the installed normal executable logged **23 disk hits, zero source
compiles**, with no generic-shader fallback draws or skipped vertex draws.
The cold run uses `analysis/shader_cache_game_cold`; the restarted normal launch
uses `analysis/shader_cache_game_warm`. Both are diagnostic runs with periodic
GPU reports; their FPS values are not performance benchmarks. The user-controlled
comparison window was already closed before these short boot probes.

The final executable and map are installed in `build/Release`. Exe SHA-256:
`7C89E63C609CDC844E34C6E3355C6103A04F292B953514CA46CA29FB04C25828`.
The previous performance-only executable is
`analysis/serious_sam_before_shader_cache.exe`, with its map retained under
`analysis/perf_final_build`. The temporary CMake output override is removed.
The two owned boot probes were closed, original saves remain untouched, and
normal launches use the default shared cache without additional setup.
## Keyboard/mouse controls and the PC Controls page (2026-11-03)

Sam now has its own **Options > PC Controls** page in the front end and gameplay
pause menu. It uses the title's native text-button widgets, focus rendering and
menu transitions. The nineteen scrolling rows cover sixteen bindings, mouse
speed, invert Y and restoring defaults. Keyboard/controller navigation, key and
mouse capture, wheel bindings, duplicate-key swapping, clearing a binding and a
clickable Back button are implemented. Choices live in `[pc_controls]` in the
executable's existing `serious_sam_settings.ini`; `RECOMP_PC_CONTROLS_FILE` gives
tests a private INI. No menu archives, console profiles or original saves change.

Input is deliberately Sam-specific. Its default Xbox jump/weapon buttons differ
from Turok's, so copying Turok's pad bindings would be incorrect. Keyboard actions
enter Sam's control globals immediately before the original action builder
`0x00070810` consumes them, for local player zero only. Movement merges at full
deflection rather than adding speed to a held pad stick. Button globals are
restored afterward, preventing a released keyboard button from sticking and
preserving a simultaneously held controller button. The controller's chosen
layout still works independently.

Raw mouse counts enter `ctl_fTurnRight` / `ctl_fTurnUp` as angles. The wrapper
compensates the profile sensitivity and invert multipliers which the original
builder then applies, giving the PC page independent settings without modifying
that profile. Default speed 5 is 0.1 degree/count; each speed step multiplies it
by 1.4. Neither frame time nor the maximum stick turn rate scales the counts.
The shared runtime's old direct-camera path is disabled: it contains another
title's camera addresses. `RECOMP_KBM=0` opts out of Sam's PC gameplay input.

Integration details:

- `0x00030710` builds the Options entry; `0x00030D00` reconnects its focus links
  after the original Options layout selects its visible rows.
- The extra menu is allocated once with the runtime guest heap, constructed by
  the original base-menu constructor and populated with cloned text buttons.
  Dispatch tokens `0x00030CF7/8` identify the native Open/Key callbacks, using
  unused alignment padding after the original Options initializer. No guest
  executable bytes change. Three additional `_gen` wrappers are reproducible
  with `tools/generate.ps1 -RecompOnly` (35,103 translated, zero failures, ten
  existing unresolved stubs; ten wrapped functions total).
- PC input/menu mode follows both presentation callers `0x001A95B8` and
  `0x001DA528`, the action builder, and menu renderer `0x0002B6BE`. Paused
  rendering can bypass the presentation waits, so the renderer hook is required.
  Fixed PC menu keys call the game's `0x0002B588` key-event handler on the render
  thread, with directional repeat and held-key suppression across transitions.
  The PC Pause binding pulses normal Xbox Start; it does not rely on holding a
  short keyboard tap until a USB report arrives. Xbox input keeps its original
  USB path. Escape now supplies Start at the loading prompt,
  then Pause in play and Back in menus. Held inputs and mouse deltas are discarded
  on a context change until release, so choosing a menu item cannot fire/jump.
- The only toolkit addition is `xbox_KbmInputDown`, exposing the existing binding
  reader, including mouse suppression and wheel latching. All title/menu code is
  in this repo. **No Turok project or Turok toolkit worktree was modified.**

Verification uses copied sparse save images under `analysis/kbm_*`, the untouched
disc archives, private control INIs and the existing diagnostic input/framebuffer
APIs. Five committed native tests pass. The new test covers input opt-out,
menu/player isolation, release, sensitivity/invert compensation, equal total
counts across polling rates, persistence (including numeric favourite keys),
duplicate swaps, short mouse clicks, Delete, capture timeout, controller key ABI,
and pointer hit tests in 4:3, wide and tall windows.

`analysis/make_pc_action_probe.py` also extracts the actual generated
`sub_00070810_gen` into a native harness with the constants read from the user's
disc. It verifies the resulting movement/jump/fire action, release and guest
stack/callee-saved registers. At all tested profile sensitivities (-127, 0, 127)
and both console invert states, 100 horizontal / -50 vertical counts produce
-10 / +5 degree action angles at PC speed 5. No independent replacement for the
action builder was used in that check.

Runtime captures show the page in both menu contexts, scrolling to mouse speed
and defaults, a binding changed to H, speed changed to 6, and those preferences
reloaded by a fresh process. Keyboard H then visibly moves Sam from the spawn
platform up the Hatshepsut ramp; Escape pauses. Evidence includes
`analysis/kbm_visual/game_before_move.bmp`, `game_keyboard_move.bmp`, and
`analysis/kbm_final/controls_scrolled.bmp`. These are runtime framebuffer
captures, not Windows window captures: Computer Use still fails to connect to
its native pipe (error 2 after recovery). Physical mouse feel remains for the
user to assess; raw-count/action and pointer event paths are covered by tests.
The existing 200 fps video policy and native rendering optimizations are kept;
this is not a new whole-game performance measurement or a claim about the two
historical intermittent stalls/crashes.

## PC Settings page (2026-11-03)

The user's additional request adds a separate **Options > PC Settings** entry
beside PC Controls. The original six Options rows are spaced to fit both new
entries; focus links include all visible rows. Both added pages use native Sam
text buttons and are accessible from the main and pause menus. Graphics choices
cover render resolution (automatic or five fixed sizes including the
native size), windowed/borderless fullscreen, VSync, a live frame limit,
anisotropic filtering and 2×/4×/8× MSAA, plus Restore defaults.

`src/pc_settings.c` owns these preferences in `[pc_settings]` of the same INI.
They apply through the runtime's existing render-scale, anisotropy, MSAA,
fullscreen and present-interval setters. A new `xbox_SetFrameLimit` /
`xbox_GetFrameLimit` exposes the existing flip pacer for live changes, lazily
creating its high-resolution waitable timer if a limit is enabled later. It
retains the separate movie cap and the pacer's deadline-reset behavior. No
`timeBeginPeriod` calls or Turok title-specific settings/patches were introduced.
Startup environment overrides for resolution, VSync and the global cap win over
saved values, including custom scale/rate values. Alt+Enter fullscreen changes
are reflected and saved without undoing a pending asynchronous window request.

Defaults are Auto rendering, windowed, VSync off, unlimited gameplay, 16× AF
(as in Turok's settings) and MSAA off. The view remains 4:3: widescreen needs
Sam-specific projection/culling work and is not implied by a resolution choice.
Tests can override `RECOMP_PC_SETTINGS_FILE`; otherwise the controls INI override
also isolates these preferences.

The six title tests pass, including graphics values, live setter arguments,
persistence, other INI sections, explicit/custom overrides, malformed preferences,
defaults and fullscreen synchronization. The menu/presentation regression now
checks the menu-render tick as well as both presentation callers. The actual
generated-action harness still passes. A fresh full generation into
`analysis/pc_gen_verify` translates all 35,103 functions with zero failures and
ten wrapped functions; the installed menu-render function body matches that
output (only the generated function's comment differs).

The CPU clear/cap-API regression and pure video-pacing tests pass. The existing
GPU clear/query fixture currently loses its hardware device during an occlusion
readback (`0x887A0005`, device reason `0x887A0020`). A separately archived and built
pre-settings runtime at `6c24bc2` reproduces the same failure, and an isolated cold
shader cache does too; it is not introduced by the new frame-limit API. This
fixture failure is not marked fixed. Normal-game rendering is verified separately.

Live verification of the installed build (`9558CFF7E93EA107FC21DCE59A6B9C46C26A7E3BB02409994C427AA1AC8A6D52`)
uses `analysis/pc_settings_final`. From the paused first level, keyboard navigation
opens both new entries. The graphics page switches Auto (3×) to 640×480; the
backend logs two colour and one depth targets resized to 1×. It logs MSAA changing
1×→2×→4×. AF is changed to 8× and fullscreen is enabled; the native window state
reads fullscreen=1. The live cap reads 60 and successive logging periods report
60.0 fps. Returning to Hatshepsut preserves the scene and HUD with these settings.
`options_both_entries.bmp`, `pc_settings_default.bmp`, `pc_settings_changed.bmp`,
`pc_settings_fullscreen.bmp` and `game_with_4x_msaa.bmp` preserve the framebuffer
evidence. These are functional/pacing checks, not a new uncapped performance
benchmark. Input toolkit commit: `6c24bc2`; live-cap toolkit commit: `0c20d5f`.
The fresh process in `analysis/pc_settings_restart` loads every saved value;
its backend logs MSAA 1×→4× and scale 3×→1×. Native state reads fullscreen=1
and frame_limit=60 after restart. All owned test processes were then closed.

## 2026-11-04: lightmap shadow masks repeat their first byte

The user's Xbox reference photographs show a sunlit courtyard after the storm,
with palm and fence shadows and no extra dark bands. Fresh isolated archive-only
runs reproduced the dark ramp. Disabling `RECOMP_TEX_VALIDATE_ONCE` made no visible
difference. F11 captures now also report each stage's first UV, texgen and matrix
enable state (toolkit `ed46eda`), to distinguish source images from sampling errors.

The actual Xbox directional-light mixer at `0x00294650` and masked point-light
mixers at `0x00294190` / `0x00294440` rotate an 8-bit mask then use its carry to
advance the source pointer: `rol dl,1; adc esi,0`. The lifter emitted a correct
8-bit rotation but never assigned its carry-out. The pointer stayed on the first
byte, repeating that byte across the shadowmap. This accounts for missing shadow
patterns and polygons receiving only ambient light despite being in sunlight.
Toolkit `ef79bcf` emits carry-out from the rotated result, preserves CF for a zero
masked count and captures CL before writing the destination. ZF/SF/PF stay intact.
No Croteam source code was copied or adapted; the correction follows the Xbox
instructions and the existing lifter.

Verification:

- `tests/lightmap_mask_test.c` executes the actual generated `0x294650` body,
  extracted at test configure time. Nonrepeating masks cross byte boundaries,
  start at all eight bit positions and cover padded rows. Old generated code:
  **197 failures**. Regenerated code: **456 samples pass**, padding and callee-save
  registers/stack pass. No generated game code is checked in.
- Seven title CTests pass. Toolkit rotate/carry/shift suite: 39 pass, 4 skip
  because its optional clang/gcc compiler is unavailable; 29 subtests pass.
- Full temporary generation: 35,103 functions, zero failures, 10 unresolved
  stubs. Only chunks 40/49/54/139 changed in executable code; other differences
  were the already-known menu-render wrapper declaration/comment. Installed
  only the affected chunks, preserving unchanged generated-file mtimes.
- Isolated runtime BMP captures: `analysis/lightmap_mask_before/frame.bmp`
  has a dark ramp; `analysis/lightmap_mask_after/frame.bmp` initially captured
  the same view sunlit (later overwritten by the test's game-over capture).
  `analysis/lightmap_mask_after/ramp.bmp` and `courtyard.bmp` preserve bright
  ramp/courtyard views. `lightmaps.png` shows restored palm patterns in source
  lightmaps. These are runtime framebuffer captures, not OS window screenshots.
  Thin dark streaks remain visible in some ramp views; do not claim those fixed.
- Saves are private sparse copies of `analysis/perf_save_snapshot`; game data
  is `test_clean`. Tests disabled PC mouse input so physical mouse motion did
  not steer the test camera. Controller scripts used the original input path.
  The first 80s Start dismisses NETRICSA, 85s Start pauses; B resumes. Do not
  send movement into that pause menu. Test gameplay eventually reached game
  over from enemy attacks; this was not a crash.
- Release exe SHA-256:
  `93BFFDE07847890095C39894E7E7B6AA164D29ED9E396E5A3466275FACC255C7`.

Other pending work remains: Quit Game, selectable gameplay aspect ratios with
original 4:3 cutscenes, and crash investigation. A separate earlier isolated run
`analysis/aspect_baseline` crashed during DirectSound cleanup at 22:12:16, with
`eax=FE0001B4`, guest return `003677B3`, native RIP `141CCC1B0`. This is preserved
alongside its exact pre-fix executable/map under `analysis/lightmap_baseline`.
The later coordinates probe ended at its 600-second watchdog, not that crash.
No DirectSound workaround has been added for this new crash and no general
stability claim is made. Turok projects/toolkits and original saves are untouched.

## 2026-11-04: main-menu Quit Game

Added a sixth main-menu row and native Yes/No page. No is the default; Escape/B
cancels, arrows switch and Enter/A confirms. Mouse hit boxes cover the two
choices, not their gap, and a pointer that has not moved cannot replace default
No. Callback addresses `0x30CFB..E` extend the existing unused-padding dispatch
scheme without changing Xbox code bytes. The original Main transition routines
know only their five static gadgets, so the extra Quit gadget is explicitly
hidden outside Main. The confirmation header is below the shared logo.

The first implementation called the game's unused shell Quit (`0x36000`). Its
flags stopped the main loop and it wrote PersistentSymbolsX.ini, then stalled in
engine shutdown. The final implementation instead requests the runtime's normal
Xbox dashboard return (`xbox_HalReturnToFirmware(2)`), which exits to Windows as
Turok's dashboard quit does. This is a main-menu action; it does not alter the
pause menu's existing Exit action. PC settings already persist when changed.
The initial stalled run is preserved in `analysis/quit_menu_test`; it was stopped
only after the evidence was collected.

Verification: extended PC controls tests cover No/Yes, Escape, Xbox A, guest
stack/register preservation, pointer hover and the gap between buttons. All
seven title CTests pass. Native captures under `analysis/quit_exit_test` show
the row and confirmation without leftover main-menu text; cancellation returned
to Main, and Yes exited with code 0. A final normal launch (private saves and
settings, no GAME_DIR override) used `test_clean`, then Xbox-scripted Up/A/B/A/
Left/A cancelled, reopened and quit. Its log ends `[EXIT] HalReturnToFirmware
routine=2` (`analysis/quit_controller_final`). The final exe differs from the
captured candidate only by the tested unmoved-pointer protection.

Installed exe SHA-256:
`464FD307E595337A4242C9240ED290EA6A9246608FBE2114F1D226A7B0B6A95F`.
The lightmap correction remains included. Aspect ratios with 21:9 gameplay and
original 4:3 cutscenes, the DirectSound crash, and the remaining thin streaks
remain open. No Turok tree or original save was modified.

## 2026-11-04: follow-up scope and code audit

The lighting correction is shared engine code, not a Hatshepsut patch. The
rotations in the current generated image were cross-checked against the original
Xbox instructions. Among the inspected rotate-to-carry-consumer sequences,
the three affected `rol dl,1 / adc esi,0` loops are the directional mixer and
two masked point-light mixers (`294650`, `294190`, `294440`). All are corrected
by the installed build. Visual verification remains first-level only; do not
claim every level or every kind of lighting has been validated.

No further runtime change was made in this follow-up audit. The open DirectSound
cleanup crash is distinct evidence from the historical firing/allocator crash;
no common cause has been established. Thin dark streaks, the intermittent boot
fence stall, and nine unsupported catch continuations remain open. The ten
unresolved generated stubs should not be reported as ten confirmed missing game
features: several target misdecoded bytes or unreachable code after a catch
handler's return. For example, `199950` exists as a label in its real parent,
and catch continuation `199A75` is already covered there; its duplicate helper's
unreachable tail reference alone is not evidence of a broken runtime path.
The `8B334` continuation, unlike that example, has no emitted label and warrants
further exception-CFG coverage work. Do not blindly seed the ten stubs as new
function starts, since legitimate continuation code inherits its parent's frame.

## 2026-11-04: restore Options entrance animation

The PC menu layout regression overwrote each gadget's animated endpoint while
compacting the Options rows. Original `0x30D00` calls the position setter followed
by `0x1AFBA` with transition 2/3 on alternating rows. The position setter writes
both resting (`+0x14/+0x18`) and animated (`+0x28/+0x2C`) coordinates; transition
2/3 then offsets animated X by -/+640. Our subsequent `position()` wrote both X
values back to 140, deleting that displacement and making list items appear
instantly even while the heading and outgoing main menu still animated.

`options_position()` now positions each row, then calls the original generated
transition setter through the existing register-preserving guest-call helper.
Visible original rows and both PC entries alternate together. Sam still supplies
the animation clock, easing, entry and exit handling. No renderer, timer, FPS cap,
controller mapping or Turok files changed.

The PC controls test now extracts and executes the actual generated transition
setter and its position helpers. It checks off-screen endpoints, alternating
directions, compacted hidden-row layouts, navigation, stack and FPU stack balance.
A private build combining these tests with the old production layout fails on
the endpoint assertion; the fixed layout passes. All seven title tests pass.
No generated game code is checked in.

Native verification uses private sparse profile copies and runtime BMP exports:
`analysis/options_animation_before/options_00..11.bmp` show the old list already
at its resting coordinates while other menu parts animate. The matching
`analysis/options_animation_after` sequence shows original and PC rows entering
from alternating sides and settling correctly. Each directory's `entrance.png`
is a contact sheet. The final executable launch omitted GAME_DIR, discovered
`test_clean` normally, and used private controls/settings paths. These are runtime
framebuffer exports, not OS window captures. The isolated test processes were
stopped after recording; the user's saves and settings were untouched.

Final Release executable SHA-256:
`4D12FF74DE8DCDB987B8870660F3D50F733E13457B6B60FC3EE08EE62D6C4A6D`.
The earlier lighting and Quit corrections remain included; existing open issues
are unchanged.

## 2026-11-04: review fixes, movie skipping and widescreen (Claude Code)

Follows the review of Codex's 2026-11-02..04 work. Toolkit `8f66f81`, `f755258`.

### Review fixes

- **PC controls off the main thread.** `pc_controls_frame` ran from both
  presenter call sites, and `0x001A95B8` (inside `sub_001A9160`) is also used by
  the boot-movie worker, so a key press with a menu active during a movie could
  run Sam's menu handler `0x0002B588` on that thread. It now records the main
  thread in `pc_controls_load` and does nothing on any other.
- **Occlusion reports are bounded.** Fences wait for earlier ZPASS reports;
  a report unfinished after 250 ms now counts as a whole 640x480 screen visible
  (the runtime's old fixed answer) and logs `occlusion query unfinished`. If the
  boot-movie fence stall comes back, check for that line first.
- **16-bit clear colours and Turok.** Not testable here without working in the
  Turok trees. NV2A clears with the value packed in the target's format (xemu
  decodes it that way for R5G6B5; Sam's driver writes a packed `0xCCC0`), so every
  XDK's D3D packs it and Codex's change is right for Turok too. Turok's only
  16-bit targets are depth-only shadow maps, so a colour clear has no visible
  effect there. Merging into `turok-evolution` should still be followed by a
  look at Turok's shadows.
- **`pc_controls.c` style and layout.** Reformatted (clang-format, no functional
  change: `f6c04e9`), and every menu field it pokes is named in one block.
  `layout_ok()` checks the cloned templates (button and page vtables in `.rdata`
  pointing at code) and disables the PC pages with a log line if not.
- `RECOMP_KBM_MAP` / `RECOMP_KBM_MENU_MAP` are only defaulted, so the environment
  can override them.
- `KeGetCurrentThread` returns the caller's KTHREAD (`fs:[0x28]`) instead of 0.

### Movie skipping

Escape, Enter, Space or a left click pulses Start while `xbox_VideoActive()`
(textured-quad movie or PVIDEO). The first try hooked the vblank wait
`sub_003041E0`, but the boot movie's frames did not pass through it while the
key was held (`RECOMP_KEY_TRACE` showed the injected key; the hook never saw it),
so a 10 ms thread in `pc_controls.c` does the check instead. Verified with
`RECOMP_INPUT_FILE`: Enter at 6 s and Space at 11 s skipped both boot movies and
the main menu was up at 13 s instead of ~40 s.

### Widescreen (Hor+)

`CPerspectiveProjection3D::Prepare` is `sub_001D1C00` (the only function with
both `fptan` and `fpatan`): FOV width at `+0x184` (degrees), pixel aspect at
`+0x64`, screen box at `+0x54..+0x60`. Its wrapper widens the FOV through its
tangent and divides the aspect by the same factor for full-screen views only,
then restores both, so the engine culls and projects for the wide view and its
FOV logic is unchanged. The toolkit's `nv2a_gpu_set_wide_title_fov(1)` keeps
those 3D draws' projection and only stretches them across the wide targets.

Found on the way and fixed in the toolkit: Sam draws its HUD and text through
the transform with an orthographic projection, which was being stretched; in
this mode a projection with no depth in its w row is treated as 2D. Line and
point primitives (the pause menu's outline) were never squeezed at all.

Verified at Aspect "Auto" on the 3440x1440 monitor (factor 1.792): Hatshepsut
fills the width with geometry at the edges, the enemy and revolver keep their
proportions, the HUD, pause menu and its outline sit in the middle 4:3. The
front end stays 4:3 (pillarboxed). About 180-250 fps in the first scene. Only
the first level has been looked at.

## 2026-11-04 (later): mouse in menus, reachable BACK, PC page animations

- **Mouse in Sam's menus** (`native_mouse_frame` in `pc_controls.c`), with
  Turok's mapping. A page's buttons are a list from page `+0x04` through each
  button's node at `+0x08`; `+0x7C` marks the focused one, and the page's own
  OnKeyDown (`0x0002AC71`) moves focus with KillFocus (`+0x10`) / SetFocus
  (`+0x0C`). Hit boxes are the game's own: `sub_0001B237` (top left, with the
  alignment at `+0x6C` (0 centred, 1 right) and `+0x70`), vtable `+0x20` (text
  size), plus the page offset at page `+0x24/+0x28`. The main menu's page
  offset is why its text sits ~30 units below its anchors. Estimating from
  anchors missed the pause menu by 12 units. Verified on the main menu,
  Options (slider wheel, choice click, right-click previous value), the PC
  pages and the pause menu.
- **Field names corrected:** `+0x6C` is horizontal alignment (was
  `GADGET_6C`), `+0x8C` the entrance transition type (was mislabelled as
  alignment).
- **BACK reachable** on PC Controls and PC Settings: it is the stop after the
  last row for up/down.
- **PC pages slide in** like Options: rows alternate transition types 2/3 on
  open (label and value together). The menu-change clock is global
  (`0x470188`/`0x470190`, `sub_00029396`); the Controls page now only
  repositions rows whose resting place changed, so the slide is not reset each
  frame.
- **Pause menu Back:** B on the pause menu resumes play but leaves ACTIVE_MENU
  on the Difficulty page (`0x0046C9B0`), with neither vblank wait nor the menu
  renderer called afterwards. `shown_menu()` counts a menu as shown only while
  the renderer (`sub_0002B6BE`) keeps drawing it, and the widescreen policy
  also runs from the action builder (every game tick). Before this, play after
  pause-Back stayed 4:3 and the PC controls stayed in menu mode. Clearing the
  pause page's parent did not help: B is handled by the pause page itself, not
  MenuBack.
- Pages opened from the pause menu (Options and so on) are full-screen 4:3
  pages and stay 4:3; only play and the pause overlay are widescreen.

## 2026-11-04: repeating audio corruption (Codex follow-up to Claude)

Read Claude's latest title commits through `69cf3cf` and toolkit through
`f755258`, including the menu mouse, movie skipping and widescreen changes.
Preserved the existing uncommitted mouse diagnostic in `src/pc_controls.c`.
The new audio fix does not change those features or any Turok tree.

### Cause and correction

The constant loudness in `analysis/audio3.mix.raw` alone did not establish a
stuck voice. Comparing the raw DSP output in Claude's three recordings showed
nearly the same repeating signal in audio1/audio2 (without keyboard skips) and
audio3 (both movies skipped). At 60 seconds the latter's left-channel raw DSP
RMS was 6668, with correlation 0.9984 at a 19203-sample lag (~0.4 seconds;
the underlying loop is ~0.2 seconds). The output declick filter obscured some
of that pattern; this is why `.emu.raw` is useful alongside `.mix.raw`.

The voice trace isolated v68: stereo 16-bit PCM, pitch -501 (~44.1 kHz),
EBO 8820, sample base resolving to physical `0x0121B564`. In the baseline it
read host memory corresponding to guest `0x8121B564`, beginning `3F1F4E44`.
A live read of both banks showed varying, plausible stereo PCM in ordinary
RAM and unrelated floating-point values in that contiguous bank. The APU's
live-contiguous-block redirect was overriding the sample buffer's ordinary
DMA provenance. This is not evidence of a movie voice being left running.

Sam now defaults `RECOMP_APU_NO_REDIR=1`, the existing mode Turok uses for the
same ordinary-RAM music-buffer collision. Sample data follows DMA provenance;
the separate `mcpx_apu_ds_address` and `xbox_ApuScratchPointer` resolvers still
pin voice/SGE/notifier structures and DSP scratch to their live contiguous
blocks. The toolkit parser also honours `RECOMP_APU_NO_REDIR=0` instead of
mistaking the variable's presence for a true value. The toolkit-wide default
is unchanged; this title selects its own policy before APU initialization.
Toolkit change and synthetic regressions are committed as `912f507` on the
isolated `serious-sam` branch; nothing was pushed.

### Verification and limits

- Reproduced with private fresh saves in `analysis/audio_codex_baseline`.
  The same executable with only the existing no-redirect mode selected
  (`analysis/audio_codex_noredir`) read the PCM bank and lost the repeating
  pattern. At 60 seconds, raw RMS dropped from 6419 to 524 and the measured
  repeat correlation from 0.9984 to 0.0392. These are signal diagnostics, not
  subjective listening tests or a rule for detecting all audio bugs.
- Rebuilt the Release executable. `analysis/audio_fixed_skip` launches that
  executable without GAME_DIR or audio-policy overrides, discovers test_clean,
  uses private saves/settings, skips both movies using Enter, and reaches
  Hatshepsut. Runtime framebuffer exports at 50/100/125 seconds verify gameplay,
  movement and firing. At raw-audio second 60, RMS is 532 and the old repeat
  correlation is 0.0384. No crash or contained APU fault was logged in 125
  seconds. All files in the disc archives remain untouched.
- `analysis/audio_fixed_noskip` used copied user graphics settings (120 fps,
  21:9, 4x MSAA, with a private windowed setting). Despite the script requesting
  no skips, one physical keyboard/mouse skip was logged; do not report that
  run as two uninterrupted movies. It reached gameplay with no crash or APU
  fault, and no repeating corruption. A separate `audio_fixed_fullmovies` run
  disables PC keyboard/mouse input to exclude physical skips while retaining
  the runtime capture key and scripted Xbox input. That 120-second run logs
  zero skips, crashes or contained APU faults. Captures show the Croteam movie
  at 20 seconds, Main at 43 and Hatshepsut at 120. Its 60-second raw-audio
  sample has RMS 1432 and repeat correlation 0.0074.
- Seven title CTests pass. The new `memory_regressions_apu_redir` and
  `_apu_no_redir` cases run the actual memory/APU readers against different
  bytes at the same physical offset in both banks. They verify numeric 0/1,
  explicit contiguous addresses, pinned DS data and pinned scratch. Both pass,
  along with default, heap-reclaim and ext-vma-128. The broader suite's existing
  `ext-vma` case expects a 64 MB map but gets the current 128 MB default and
  fails its unrelated high-address assertions. No VMA behavior was changed.
- Windows Computer Use still fails to connect to its native pipe (os error 2).
  Images above are runtime framebuffer exports, not OS window screenshots.
- Audio pacing is still open: the diagnostic post-fix probes drain the XAudio2
  queue repeatedly and produce less PCM time than wall time. Engine glitch
  counters stay zero, which does not establish absence of underruns. The bank
  correction fixes repeating corrupt samples, not every source of stutter.
  Historical DirectSound cleanup and firing/allocator crashes remain open;
  these short runs do not establish extended stability.

Installed Release SHA-256:
`76629C816FFA76DF79046322345400661DB66D374E59357FD478A332780FA741`.
Original saves, original PC settings and all Turok projects are untouched.

## 2026-11-04: clickable menu footers and mouse highlight sound

The Select Player page has only one gadget in its focus-navigation graph:
the profile selector. Its bottom row is a separate gadget class (`0x3A9F34`),
with no navigation links. The old mouse code deliberately excluded such hints,
so neither the text nor the B/Y/X/A icons could be clicked.

The mouse now enumerates visible, enabled shortcut gadgets separately and maps
their native ASCII button field (`+0xB0`) to the page's existing key handler:
A = Enter, B = Escape, X = `0xA8C`, Y = `0xAF0`. This keeps the current profile
selected while invoking Select, Back, Delete Player or New Player through the
same code as the controller. It does not bypass the game's deletion confirmation.
This also covers the same footer class on other menus, including Options.

Footer geometry differs from text rows. Its renderer (`0x1C999`) uses animated
anchors without adding the page offset. It also places icons on either side
(`+0xC0`) and overlaps the background bars. Hit regions use the native corner
and size helpers, omit the page offset, and trim adjacent bar overlaps so an
icon or label does not activate its neighbour. Disabled rows remain traversable
in the navigation graph but cannot be clicked; excluding them during traversal
could disconnect other rows.

Mouse focus changes previously called KillFocus/SetFocus without the handled-key
sound that `sub_0002B588` plays. Mouse hover now plays `0x47013C` through the same
`sub_00028A11` sound helper, once when entering a new row/shortcut. The PC Controls,
PC Settings and Quit pages also play it when pointer selection changes. Moving
inside an already selected row does not replay it.

Verification: all seven title CTests pass. The controls test now extracts the
actual generated `1B237`, `1C953` and texture-size helpers in addition to the
existing animation setters. A fixture based on live Select Player objects
(`analysis/menu_footer_baseline/profile_objects.txt`) checks every icon and label,
all four action keys, preserved selected-profile focus, a nonzero page offset,
pillarboxed and letterboxed windows, hidden/disabled shortcuts, guest registers,
stack and FPU balance, and sounds occurring once per new hover target. The
original page was also verified in a runtime framebuffer export at
`analysis/menu_footer_baseline/frame.bmp` before changing the code.

Native Windows input/capture remains unavailable: `cua.getState()` failed to
initialize with os error 3. Do not describe these fixtures or framebuffer exports
as a physical mouse/OS-window test. Physical pointer feel and sound need the
user's confirmation on the rebuilt executable. The prior audio-buffer correction
is included; audio queue starvation and historical crashes remain separate open
issues. Turok trees and original saves/settings are untouched. Claude's existing
uncommitted menu diagnostic block is preserved separately from this change.

The final executable was launched with normal game-file discovery (no GAME_DIR
override), a sparse private save copy and private PC settings. It found
`test_clean` and reached Select Player; the runtime export
`analysis/menu_footer_after/frame.bmp` shows the same page and all four footer
actions. This verifies startup/page rendering, not physical mouse clicks.
The test process was stopped after capture. Installed Release SHA-256:
`097F9A1C9AF38B3054F77A3A68FF92ACE01B9E6CF6BADB756A7C48CA481E91EC`.

## 2026-11-04: animate footer lettering on hover

Clickable footer shortcuts now reuse the game's selected-text glyph animation.
The original footer renderer always passed zero for the wave strength, even
though the same text drawing code renders animated normal menu rows. A wrapper
around `sub_0002A089` changes the seventh argument to 1.0 only at the two footer
renderer return addresses (`0x1CCC1`, `0x1CE15`), and only when its saved gadget
(guest EBP-0x50) is the hovered shortcut on the shown page. The original argument
is restored after drawing. Native glyph motion, font, colors and clock remain
in the original game code; no separate animation timer is introduced.

Hover state is now shared with that renderer check. It clears when the mouse
leaves the window or the active page changes and rejects hidden/disabled hints
and non-main-thread calls. The profile selector keeps focus: marking a footer
focused would make keyboard/controller handling operate on the shortcut instead
of the selected profile.

Seven title tests pass. The presentation test verifies the actual wrapper's two
footer call sites, untouched ordinary text calls, hovered/unhovered arguments,
restored arguments and guest stack. Controls tests cover hover state and pointer
exit alongside the prior footer clicks and preserved selection. The existing
generated text body was retained unchanged and renamed `sub_0002A089_gen` for
the wrapper. The generator's full-build `--exclude-manual` path emits that name
from its exact extern declaration; single-function `-f` prints the unwrapped
body instead, so it must not replace the installed wrapped symbol directly.
No generated game code or assets are committed.

Normal-discovery verification used private saves/settings and reached Select
Player (`analysis/footer_hover_verify/no_hover.bmp`, a runtime framebuffer
export). The user reported "Seems to work" during final verification. The
seven tests above establish the hover routing and renderer arguments; no
physical mouse automation or captured animation sequence is claimed. The
isolated test process was closed after the check. Original saves/settings,
Claude's pending diagnostic block and all Turok trees remain untouched.
Installed Release SHA-256:
`CF8B8103D9B2DC1C29BD5C56C91381F18DD0C390F4BEAE8DD23237161CF6BC4A`.

## 2026-11-04 (evening): widescreen model detail, briefing skip

- **Palms invisible / ghostly in widescreen.** `Prepare` (`sub_001D1C00`) also
  caches `ppr_fMipRatio` at `+0x188` (`width / (x ratio +0x18C * 640)`, the
  value `MipFactor` uses for every model's LOD and distance fade). From the
  widened x ratio it came out `wide` times too large, so at 21:9 models were
  treated as 1.8x further away: palms dropped to trunkless LODs and faded out
  close up. The wrapper now restores the 4:3 figure after the call (only when
  the main branch wrote it this call). Hor+ keeps the vertical scale, so
  detail should follow it.
- **KB/M skip of the post-load NETRICSA briefing** ("Please press START to
  continue"): its preview is a boxed video, not a full-screen one, so the
  movie skip ignored it. The skip now also fires on any screen with no menu
  and no 3D for two flips (toolkit `nv2a_gpu_frames_without_3d`); play always
  has 3D, so Enter/Space/click keep their in-game meaning. Verified: Enter at
  the briefing started play.

## 2026-11-04 (night): NETRICSA screens with KB/M, lens-flare cause

- **End-of-level statistics** ("A Continue"): KB/M did nothing and the page
  was drawn wide. A level counts as being played while Sam's action builder
  (`sub_00070810`) has run in the last 250 ms; it does not run on NETRICSA
  pages. Escape/Enter/Space/click now send A on a screen with no menu and no
  play (Start stays for movies and the 2D-only briefing), and widescreen is
  only used in play and on the pause menu. Unit-tested; not yet seen on the
  real statistics screen.
- **Lens flares displaced in widescreen (open).** In the PC source,
  `RenderLensFlares` (RenderModels.cpp) tests visibility at, and places every
  flare element along the line through the screen centre from, `lfi_fI/fJ`
  (the light's position from the widened projection), all as 2D draws. The
  toolkit squeezes 2D toward the middle 4:3, so flares and their visibility
  test land off their lights. Fix plan: scale `lfi_fI` about the centre by the
  wide factor where it is written (AddLensFlare) so the squeeze cancels. On
  Xbox the flare pass is inlined in the renderer (`sub_001CE160`, which calls
  the IsPointVisible pointer at `0x4A3860` = `sub_001D8720`); AddLensFlare is
  not located yet.
- The 128 MB save-stream reservations clamp to 64 then 32 MB over a session:
  heap fragmentation (used stays at 89.7 MB), not a leak.

## 2026-11-04 (late): lens flares fixed, stutter, DirectSound gate

- **Lens flares in widescreen (fixed, toolkit).** The open item above took a
  different fix. The flare pass is `sub_00245C30`, not `sub_001CE160` (that
  one is model occlusion). It reads last frame's ZPASS result per flare
  (`[0x4A3860]` = `sub_001D8720`, which spins until the report is written),
  then draws a 3-vertex test triangle at the light (ortho, colour mask
  0x01010101, LEQUAL, no depth write) between Begin/EndVisibilityTest
  (`0x304FD0`/`0x305070`). Its depth-buffer read path (`0x245DBC`) is dead
  code: `[0x44B200]` is forced to 10 or 11 first. The toolkit now leaves any
  2D draw made while ZPASS counts where the game put it, and squeezes additive
  2D draws (the flare sprites) about their own centre. For a textured
  triangle, that centre is where its mid texture coordinates land, so the two
  halves of a rotated quad stay together. Batches spanning the screen are
  never squeezed. Before this, the test triangle was pulled toward the middle
  with the HUD, tested the wrong depth, and flares showed through walls.
- **Stutter in torch-lit rooms (fixed).** The disk shader cache was warm: no
  compiles during the walk. A sampling profile of the game thread (scratchpad
  `sampler.ps1` + `symbolize.py`, linker map) showed:
  - 47–65% of its time in D3D KickOff `sub_00309700`, spinning on PFB
    `0x100410` bit 16. Only the executor's busy-bit ack clears it, once per
    walk pass. KickOff is now translated in `recomp_manual.c` without that
    wait; every other store and register result is the original's
    (`tests/fence_submit_test.c` checks both branches).
  - 8–16% in `sub_001D8720` waiting for occlusion results the host GPU had
    not finished. Toolkit reports are now keyed by destination: one still
    pending after 2 ms (`RECOMP_ZPASS_WAIT_MS`) gets that destination's
    previous count, and the real count updates it when it lands. Unknown
    keys still wait (250 ms cap).
  Same automated temple walk, frames over 25 ms between 130 and 180 s: 109
  before (11 over 40 ms, worst 70 ms), 0 after. A 390 s soak with repeated
  firing ran without a crash (game over from enemies).
- **DirectSound list crash (hardened, not reproduced).** The recorded crash
  (`analysis/aspect_baseline`) is in DirectSound's work loop over the list at
  `+0x740` (`0x367741`, voice vtable `+0x14`), reading a junk node.
  DirectSound relies on its ISR/DPC never running while a thread is at
  DISPATCH_LEVEL. The toolkit's handshake keeps them apart, but the APU
  delivered anyway after 50 consecutive holds, and DPCs after 250 ms. Busy
  threads that keep raising and lowering can meet both limits. Both escapes
  now require a stuck raise: no guest thread crossing DISPATCH_LEVEL for the
  whole hold-off (`xbox_IrqlGuestCrossings`, host ISRs not counted). The APU
  logs each forced delivery; the soak logged none.
- `tests/nv2a_clear` (`nv2a_clear_gpu`) fails here with the D3D device
  removed on an occlusion-query read (0x887A0005 / 0x887A0020), identically
  on the committed toolkit, so it predates these changes. `nv2a_zpass` passes.
- **Stack overflow after Hatshepsut (user report).** The log ends with
  `0xC00000FD` (native stack overflow) while Sand Canyon's background textures
  load, just after loader thread `0x3E45A` (ctx `0x1DAB60`) was created.
  Every thread had the default 1 MB reserve, but after the Hatshepsut load the
  deepest thread had committed only 100 KB (scratchpad `stackdepth.ps1`). So
  this was probably runaway recursion, not just a deep load. Loading Sand
  Canyon from the menu on the old build (level name swapped in memory,
  `memswap.ps1`) did not crash; the user's crash came from the in-level
  transition. The exe now reserves 16 MB per thread (`/STACK`). Main and guest
  threads keep 64 KB for the handler, and the VEH logs `EXCEPTION_STACK_OVERFLOW`
  with the guest call chain, so a repeat shows where it recursed.
- Shadow cut off at a straight edge (user screenshot, pool room): **the
  user confirmed the original game looks the same; not a bug.** Apart from Codex's fixed `rol`/`adc`, the light
  mixers' only carry idiom is `neg`/`sbb`, translated correctly (checked
  `0x293000-0x296800`). The other `sub`/`sbb`/`add`/`adc` there is 64-bit
  timer arithmetic, and the `cmc` is a jump table read as code.
- **DirectSound crash (fixed by a guard; root cause in timing).** The user hit
  the `0x003677B3` crash at the start of Sand Canyon with the same registers as
  `analysis/aspect_baseline`. Faulting function `sub_003643FA`, reached from
  the DPC work loop `sub_00367741` over the pending list `+0x740`. The queued
  object's vtable was `0x3BCCE8`, the shared base vtable a destructor restores;
  its `+0x14` is a stdcall COM method that took the caller's saved EDI
  (`0xFE0001B4`, the KeSynchronizeExecution thunk) as `this`. Live voices
  carry e.g. `0x3BCDDC`/`0x3BCE00`. A wrapper on `sub_00367741` now unlinks
  queued objects with a base vtable (`0x3BCCE8`, `0x3BCDB8`) or an invalid
  pointer before the original runs, at the DPC's level. A wrapper on
  `sub_00368B2C` logs a dead object being queued. Voices live in the
  `0x80000000` contiguous window, so pointer checks accept both windows.
  Verified: a Sand Canyon soak dropped one such voice
  (`[DSOUND] dropped queued work ... vtable 003BCCE8`) and kept running. The
  queue-time log did not fire, so the voice was destroyed while queued; the
  console's DPC would have run first. Unit test in `tests/dsound_idle_test.c`.
- **End-of-level statistics drawn wide (fixed).** The user's log showed the
  view staying 1.78x through the outro and statistics: that screen presents
  through neither hooked vblank caller, so `wide_frame` was never re-run once
  play stopped. `movie_thread` (10 ms) now re-runs it too, under an SRW lock
  shared with the main thread.
- **Sam starts a level looking up (fixed; user confirmed the original looks
  ahead).** `WorldChange` (Xbox `sub_0007D120`, as in the PC source) keeps the
  player's view angles (`en_plViewpoint` at player `+0x344`: angles `+0x350`,
  pitch `+0x354`). Mouse deltas pile up while the action builder is not running
  (NETRICSA pages, outro, loading), and `pc_controls_input_begin` then applied
  them all on the first tick, slamming the pitch to the console limit (45.05,
  kept by the level-start autosave). Deltas older than 250 ms of not running are
  now discarded. Verified in an isolated game folder: mouse moved during the
  Hatshepsut briefing started the level looking up on the old build and level
  on the new one. The "no input" repro earlier was the user's autosave: the
  pitch is baked into it.
- **Test isolation.** `RECOMP_SAVE_DIR` only redirects the save partition
  images; `UDATA` profiles live in the game folder, so earlier "fresh" runs
  using `test_clean` loaded the user's profile (they only rewrote its 38-byte
  `SaveMeta.xbx`). Use `analysis/iso_*` game folders (hard links plus a private
  `UDATA`) for anything that selects a profile.
- The 10 ms thread's widescreen check must wait for the title: it starts
  before guest memory, and `585d135` crashed at launch (fixed the same night).

## 2026-11-05: performance and stability review (vs the PC source)

- **Heap reservations (no change).** Every save requests a 128 MB stream
  reservation, which the heap grants clamped (64 MB once, then 32 MB). The
  user's session and a ten-save restart soak both stay at 32 MB, more than
  a 4 MB save needs, so there is no progressive fragmentation. A best-fit
  allocator gave the same numbers and was reverted. The extended VMA
  (`RECOMP_EXT_VMA`) cannot host these reserves: the RAM mirrors reach
  `0xE8000000`, leaving nothing above them.
- **Vblank handler spin (fixed).** Combat profile (scratchpad sampler):
  44% of the timer thread sat in `sub_0030B700`, XDK 4928's vblank handler.
  It acknowledges PCRTC_INTR_0 and spins until PMC_INTR_0 bit 24 drops, which
  only the executor's busy-bit ack clears here. A wrapper drops the bit as the
  handler starts (its dispatcher `sub_0030B510` has already checked it).
  Same combat run: worst frame per 5 s 26–40 ms before, 8.6–8.9 ms after, at
  a steady 120 fps; the timer thread, which also runs DPCs and timers, no
  longer appears in the profile.
- Still open from this pass: `in al, dx` (port `0x80C0`, the TV field bit) at
  `0x30B77D` is untranslated (`RECOMP_UNIMPL`), so D3D's field parity is
  undefined; harmless for progressive output. `BlockOnTime` and the
  visibility wait remain busy-waits, idle time under the frame cap.
- Untranslated instructions the title actually reaches (`[UNIMPL]` across all
  runs; 449 sites exist in the generated code): `cli`/`sti` at
  `0x3A760C`/`0x3A761D`, around two reads (a voice's position word and APU
  `0xFE80200C`) meant to be taken together. The APU ISR can land between them
  here, a two-instruction window. Not made a real lock: an unmatched `cli`
  would hold the APU ISR off and silence audio. `wbinvd` (`0x1D8CD5`,
  `0x30AA22`) has nothing to flush on the host; `in`/`out` on port `0x80C0`
  (`0x30B77D`, `0x30C6A9`) is the TV field bit, irrelevant to progressive
  output.
- **C++ catch continuations: all 190 now resumable.** Eight had no branch: seven
  sat in a split piece of their function, and one function (`sub_00358B27`)
  links its try block through `__EH_prolog` (`0x2C2D18`), so the generator
  armed no anchor for it. All eight are seeded as function entries
  (`seeds/manual_seeds.json`), which the anchor resumes by tail call. Toolkit
  `cxx_eh` finds `__EH_prolog` by its bytes and arms an anchor after
  `mov eax, thunk / call __EH_prolog` at `ebp-0Ch`. Full generation: 35,115
  functions, 0 failures, 9 unresolved stubs (was 10), scan reports 0
  continuations without a branch. None had been hit in any recorded run. A
  5-minute isolated soak (combat, deaths, restart) had no crash or `[EH]`
  message; the 4 boot-time throws were caught.
- Floor shadows showing through brazier and torch flames (user screenshot,
  Gnaar room): the flames are additive sprites, so a darker background shows
  through them. **The user confirmed the original looks the same; not a bug.**
- **Invisible werebull and biomech (user, Sand Canyon; likely fixed).** Their
  shadows and effect layers drew but the bodies did not, for a whole
  encounter; later the same enemy drew correctly. Model occlusion
  (`sub_001CE160`) skips a model whose bounding-box test reports 0 pixels. The
  late-answer path takes each report slot's last count, and slots are reused
  across objects, so a model can inherit another's "hidden". A late answer for
  a report that counted a 3D draw is now at least 1 (toolkit); flare (2D)
  tests keep the last count. Not reproduced here: the scripted runs from the
  user's save never brought one into view at a distance.

## 2026-11-05 (evening): NETRICSA text with KB/M

- **Scrolling NETRICSA text from the keyboard and wheel.** NETRICSA's own pad
  reader (`sub_00058E20`, run from its update `sub_0005F1E0` while
  `_pGame`'s computer state `[[0x47F6C4]+0xC]` is 1 or the post-load briefing
  flag `[0x47FE30]` is set) builds held/pressed bits: up 0x80 and down 0x100
  (d-pad, left or right stick) scroll, left 0x20 / right 0x40 turn messages,
  with Sam's own repeat. The arrows or W/A/S/D now hold the matching d-pad
  there, and each wheel notch is one tap (toolkit `xbox_KbmWheelNotches`, as
  the WheelUp latch merges a spin into one hold). The briefing's boxed preview
  counts as a video and the level's action builder state is unrelated, so the
  screen test is the reader's own gate. Verified live on the Sand Canyon
  briefing (held bits 0x100/0x20 from the keys, three taps from three posted
  notches); the gate clears on Start, so play keeps its keys and wheel.

## 2026-11-06: Frame limit drop in Tomb of Ramses

- **120 to 64 fps with a frame limit, fine uncapped (user, Tomb of Ramses).**
  The executor drains outstanding visibility reports
  (`nv2a_gpu_zpass_drain`) at every fence release, several times a frame
  (timed: about 800 drains a second, the game thread spending 880 ms of each
  second in fence waits). A keyed report still unanswered waited the 2 ms
  grace before taking its slot's last count; at about seven full waits a
  frame that is 15.6 ms, which is 64 fps. Uncapped, the host GPU stays busy
  and answers quickly; capped at 120 it sat near 20% load, likely clocked
  down, and every drain used the whole grace. The grace is now 0.25 ms
  (toolkit; `RECOMP_ZPASS_WAIT_MS` still sets it). The user confirmed the
  spot holds 120 with it; their log showed 120 flips a second, the longest
  drain 0.25-0.41 ms and at most 13 late answers a second. The late-answer
  rules are unchanged (a 3D test answers at least 1, a flare keeps the last
  count). The earlier F11 capture now also logs ZPASS clears, reports and
  answers in stream order.
- **Kleer bone gibs missing after shotgun/rocket kills (user; not a bug).**
  Enemy death asks `ShouldBlowUp` (EnemyBase `0x00121650`, vtable +0x16C):
  gibs on (`[0x407B30]`), health <= 0, recent damage `|[+0x420]|` above the
  blow-up amount `[+0x414]` (Kleer 70, vtable `0x003B5B50`) and `[+0x4EC]`
  zero. The Kleer's `BlowUp` (`0x0015BB60`, +0x170) then spawns body, two arms
  and legs through `sub_00051BD0` (SKA debris, components 0x13115-0x13117).
  A logged run: shotgun kills of 73.0 and 72.9 blew up with all four pieces
  spawned, one of 68.3 left a corpse; rockets dealt 119-154. A shotgun kill
  barely clears 70, so the corpse is the original rule. The user saw the
  bones in that run.

## 2026-11-07: Smooth mouse look

- **Mouse look in bursts.** The toolkit window thread (`fb_present.c`
  `fb_thread`) pumped messages then `Sleep(4)`, which lasts the 15.6 ms system
  tick (nothing in this process raises the timer resolution). Raw mouse input
  therefore arrived in bursts; at 120 fps some frames got no movement and
  others two bursts. It now waits with `MsgWaitForMultipleObjectsEx(0, NULL,
  4, QS_ALLINPUT, MWMO_INPUTAVAILABLE)`, the same change as the Turok branch
  (Turok `cbba49c`), so input wakes it at once. Checked at boot: the window
  thread sat in the wait with no measurable CPU (the 99% thread is the
  executor's `nv2a_ack_thread`, a known busy-wait).

## 2026-11-07: Pause menu exit stays wide

- **Unpausing flashed 4:3 before widescreen came back (user, 21:9).** Traced
  with `RECOMP_MENU_MOUSE_TRACE=1` in an isolated Tomb of Ramses run: on Start
  or B over the pause menu (`0x0046E5B0`), `ACTIVE_MENU` names the page play
  last came back from (here the level's launch page, `0x0046C9B0`) for 500 ms
  while the pause menu's entries slide off over the still-paused level (no
  action-builder ticks), then Sam clears it and play resumes in the same
  instant. The wide policy saw "a menu that is not the pause menu" and drew
  that half second at 4:3. `wide_frame_locked` now remembers the last page
  shown before play (`resume_page`) and treats that page, entered straight
  from the pause menu, as the pause menu. Options (`0x00472568`) and the other
  pages the pause menu opens stay 4:3. Verified live (screenshots mid-slide
  are wide; Options is pillarboxed) and in `pc_controls_test`. After a visit
  to Options, its entries straddling the 4:3 edges during that slide show at
  the screen edges: 2D that reaches an edge is not squeezed (toolkit), as a
  4:3 screen shows them at its edges.
## 2026-11-10: fix the five stability/performance review findings

The focused review in `analysis/review_20261110/review.md` reproduced audio
mixing while locked, incorrect shader-layout cache hits, silent short one-shots
and successful extraction of an unreadable nonempty directory. It also found
that failed shader variants were not remembered. All five are now addressed.

The isolated runtime's audio commit `af664e0` brings across the tested voice
lifecycle corrections: a per-voice guard waits only for that voice's current
mixing slice, locked voices are skipped, and idle trap arguments cannot be
overwritten by unrelated PIO writes. The final source sample and pending
resampler output are mixed before completing a one-shot. Sam's own
`sub_00367844` checks the real voice state under this guard around the XDK 4928
idle callback, using Sam's owner table at DirectSound +0x328. The no-APU and
original bounds-handling paths are preserved.

Runtime commit `fd2954b` keys vertex cache entries and pending jobs by both
program and input mask. Failed shader compilation/creation is remembered for
the process, avoiding repeated retries. The title's extraction walk now fails
if a nonempty directory table cannot be read, logs its name/sector/size, and
still accepts real empty directories. The runtime changes, relative to
`f5f395f`, are carried in `patches/xboxrecomp-serious-sam-stability.patch` for
reproducible builds without publishing the runtime branch.

Validation:

- Native x64 Release build succeeded. Executable SHA-256:
  `ADB3FE7855CFC6D049379D14AA3E98B6A77FE4070254B18663F12C0C855AB27D`.
- All ten CTests pass, including the seven previous title regressions.
- New real-VP tests cover lock handoff, sixteen simultaneous other voices,
  stop/restart races, short/long one-shots at three pitches, inclusive source
  endpoints, loops, pause/resume, and overlapping shot/impact sounds.
- A D3D11 WARP test checks distinct layouts, pending layouts and cached
  failures, including preservation of the pixel fallback. Extraction tests
  check both passes against unreadable nonempty and valid empty directories.
- A normal-discovery launch, with the new executable beside a portable
  `game/` folder, reached the main menu and player-name setup. A subsequent
  run continued through Select Player and the story movie to Hatshepsut's
  briefing and gameplay. Runtime frame exports show the world, weapon and
  HUD. Native diagnostic pad input exercised movement and firing without a
  crash in this short session. The selected 60 fps cap held in gameplay;
  this is not an uncapped performance comparison or a long-play result.

Evidence is under `analysis/review_20261110/normal_fixed`: the initial
`stderr.txt`/`frames`, the subsequent `stderr_play.txt` and `capture_10.bmp`
(Hatshepsut). Test runs used private sparse copies of the old performance-save
snapshot, private settings and a private shader cache. No original saves or
settings were written. Subjective sound quality, physical input and extended
gameplay remain unverified. Existing audio queue starvation and historical
visual issues are not claimed solved by these five corrections.

Turok sources and worktrees were read only. The existing local modification in
`xboxrecomp_ss/src/kernel/xbox_memory_layout.c` was preserved and not included
in either runtime commit or the patch.

## 2026-11-10: DSP DMA overwrote character pants textures

The user's F11 captures showed corrupted 256x256 DXT1 atlases at contiguous
addresses `0x81253000`, `0x8125E000` and `0x81286000`. The disc's
`Models/ENEMIES/Beheaded/Legs.tex` contains an intact brown leather atlas;
live RAM instead contained repeated 24-bit audio values. A native debugger
launched against an owned private test process caught the writes in
`scatter_gather_rw -> gp_scratch_rw -> dsp_dma_run`. This was DSP scratch DMA,
not texture decoding, UVs or GPU surface writeback.

Sam's GP scatter/gather table mixes contiguous program/control pages with
ordinary-RAM effects buffers. The previous scratch resolver picked any live
contiguous allocation at a numeric physical offset. Graphics allocations at
those same offsets consequently received the DSP's effects output. Runtime
commit `bee76c6` binds each table's pages through the physical mapper before
later graphics allocations can change ownership. Table growth keeps existing
bindings; changed descriptors and rewritten table-base registers allow new
bindings. GP/EP scratch and FIFO bindings are independent. The APU thread owns
the binding arrays, with register-write epochs for invalidation and cleanup
after the thread joins at shutdown. Sample and DirectSound control routing
policies, GPU rendering and game assets were not modified.

Validation:

- All eleven CTests pass. The new `apu_dma` fixture runs the real transfer
  code against colliding ordinary/contiguous banks, covering both transfer
  directions, cross-page copies, table growth, descriptor replacement,
  re-registration, independent FIFO bindings and malformed extents.
- Native Release executable SHA-256:
  `FFF32CF761DD5893B18C1CF887B33EF2E06503448103181117F8A000EFC7AF3A`.
- A 110-second hardware-watchpoint run caught zero DSP writes to the four
  watched texture addresses; the previous executable recorded 781 DSP writes
  in the same observation window. Legitimate title allocation/texture writes
  remain visible. `analysis/model_texture_20261110/watch_comparison.json`
  records the comparison; `final_watch/apu_pages.txt` shows program pages
  pinned to contiguous RAM and effects pages to ordinary RAM.
- The normal executable completed a 140-second isolated run through menus,
  Hatshepsut, movement and combat. Captures show the Beheaded enemy with its
  leather pants texture; a read-only check of the 32,768-byte DXT1 atlas at
  `0x80E90000` matched the original disc payload exactly. Evidence:
  `analysis/model_texture_20261110/normal_warm/capture_7.bmp` and
  `texture_proof/report.json`.

Private tests used copied sparse save images, portable game discovery and
private settings/caches. A fresh empty shader cache exposed an independent
NVIDIA driver stack overflow (`nvgpucomp64.dll + 0x3F255EA`) during shader
creation. The preceding `ADB3FE...` executable reproduced the same failure in
`baseline_cold`, so it is not attributed to the DSP fix. Copying the existing
shader cache into the private run allowed normal gameplay validation; this
does not establish that the cold-cache driver problem is fixed. Physical
audio quality and the user's exact Sand Canyon scene still need user testing.

The runtime patch now includes `bee76c6` relative to `f5f395f`. Turok paths and
the pre-existing kernel memory-layout modification remain untouched.

## 2026-11-10: preserve cinematic framing on ultrawide displays

The action-builder heartbeat used to identify gameplay also continues during
scripted camera sequences. The Xbox camera renderer (`0x7CAB0`) reads the
player's cinematic camera at +0x3F0 and can create a shorter letterbox drawport.
Gameplay's Hor+ projection wrapper deliberately excludes that drawport, while
the old presentation policy still widened its render target. This stretches
the cinematic instead of widening its field of view.

`pc_controls.c` now keeps the existing 4:3 presentation path while the first
session player's cinematic camera is active, and while XMV playback is active
even if input ticks continue. The original camera projection and letterboxing
remain intact; wider windows get black side bars. Gameplay's selected aspect
returns as soon as the camera/video ends. The player/session lookups check
their ranges and player vtable before reading the cinematic field. This is
title-side policy only; no engine source was copied or adapted.

Validation: all eleven CTests pass. The controls regression covers active
input during a cinematic, pausing, return to ultrawide, ordinary third-person
view, video playback and missing/stale player objects. A normal portable
launch using copied UDATA/TDATA and sparse partition images loaded the user's
Oasis save and continued gameplay at the selected 21:9 ratio. The title policy
and GPU both reported a 1.777778 widening factor. The user could not name a
specific cutscene, and this save had no CCamera instances; the exact mid-level
cinematic's final display still needs user verification. Evidence is in
`analysis/cutscene_aspect_20261110/verify_camera`.

The Release executable is installed with SHA-256
`F94E1A0D3F1FE4AB477CD5B5C304D0F1DA048B961CF4CDD2EA5A10CCF54AFEAA`.
The previous executable/map are retained in that analysis directory's
`previous_build`. Before installing, the user's active UDATA, TDATA, partition
images, workspace partition images and Release INIs were backed up to
`backups/saves_2026-11-10_23-33-47`. All 23 files were verified against their
sources with SHA-256; the manifest records original paths and restore notes
are included. Backup partition images retain sparse storage. No test wrote
the user's saves or settings.

## 2026-11-10: investigate sluggish keyboard movement

The user reported keyboard movement feeling delayed. The installed `F94E1A...`
build was tested at the user's settings (120 fps limit, VSync off, 2880x2160
base resolution, 21:9 and 4x MSAA). The private gameplay run generally held
119-120 flips per second. Held keyboard bindings are read directly from the
window's state in `pc_controls_input_begin`, without a separate key queue or
stick acceleration layer.

A native diagnostic sampled the applied keyboard state, player position and
velocity, and the exported camera projection's viewer position at approximately
1 ms intervals. In a clear Hatshepsut courtyard with health remaining at 100,
six A/D press/release trials measured 2-66 ms from the native held-key state
to the first visible-camera position change. Stopping after release took
154-250 ms. Moving simulation steps were approximately 50 ms apart (median
50.005 ms), despite rendering at 120 fps. The original XBE's alive-action
routine `0x7CF20` copies acceleration 100 and deceleration 60 from `0x407AD0`
and `0x407AD4` into the player's movement parameters; its movement speed is
10. This supports original simulation timing and braking as substantial
contributors, rather than evidence of a new buffered-keyboard regression.

These are internal applied-key-to-camera measurements, not physical
key-to-photon latency measurements. An earlier Oasis sample was unsuitable
because the saved position was obstructed and the player died; it was not
used for the conclusion. Evidence and raw CSVs are under
`analysis/movement_latency_20261110/clear_area`. Tests used private saves,
settings and shader caches. No gameplay physics or settings were changed;
the user was asked whether to add an optional Original / Responsive keyboard
movement mode, since that would deliberately change the original feel.

## 2026-11-11: optional Responsive keyboard movement

This option was subsequently removed at the user's request; see "Restore
original movement as the only behavior" below. This section records the
earlier implementation and measurements.

The user approved an Original / Responsive choice. **Options > PC Controls >
Keyboard move** now persists that choice as `[pc_controls]
keyboard_movement=Original|Responsive`. Original remains the default and is
restored by Restore defaults; unknown INI values also select Original.

The wrapper around the Xbox alive-action routine `0x7CF20` first runs its
unchanged generated body, then raises the local keyboard player's positive
acceleration/braking rates to 1000 in Responsive mode. Target velocity and
maximum speed remain unchanged. Keyboard ownership lasts 200 ms after the
last movement key, allowing quicker braking, and live controller movement
clears it even when a keyboard direction is also held. A prediction copy
must share the local player's persistent entity ID. Dead players, scripted
camera/auto-actions, swimming, falling and jumping keep their original rates.

Live jumping exposed that state +0x3D0 can still say standing after takeoff.
The helper therefore also requires the ground reference at +0x138, which the
Xbox routine uses to reset its fall timer, and rejects the initial jump
action. The new no-ground-reference regression failed before this guard and
passes afterward. All eleven CTests pass, including movement exclusions,
controller priority, persistence/defaults and a wrapper ABI check that
clobbers ECX and pops the action argument in the original callee. Full
regeneration preserves the wrapper through the exact `_gen` declaration and
the existing `--exclude-manual src/recomp_manual.c` pipeline.

Matched six-release Hatshepsut trials in the first feature build measured
camera stopping at 168-218 ms (median 176.5 ms) in Original and 14-59 ms
(median 36.0 ms) in Responsive. Maximum horizontal speed was 10 in both;
health remained 100. The native PC Controls capture shows the new row and
value fitting the scrolling page. These are internal applied-key-to-camera
measurements; they do not measure physical key-to-photon latency or change
the original 20 Hz simulation. Evidence is under
`analysis/responsive_movement_20261111`.

The final build's native run verified keyboard-to-controller handoff and
jumping (including releasing Jump while still airborne), then repeated all
six releases: Responsive stopping was 25-34 ms, median 31.0 ms, with the same
maximum speed 10 and health 100. Native menu left/right changed Original to
Responsive and back through the saved INI; `responsive/capture_1.bmp` shows
the final Responsive row. `responsive/native_scenarios.json` records the
ground-reference and movement-rate checks. Earlier Responsive samples are
retained as `keyboard_samples_before_ground_guard.csv`.

The installed Release executable SHA-256 is
`862891C96EC06DAC494E07F1373783706330F7E9A2D357C975B518604221AC65`.
Tests used private portable game data, UDATA/TDATA, sparse partition images,
settings and a copy of the warm shader cache. All owned test games were
closed. User saves and settings were not changed; the verified save backup
above is retained. No runtime or Turok files were changed by this feature.

## Combat freeze in the CRT remainder completion loop

The user reported a freeze while shooting enemies with the laser machine
gun. The live Release process was still running and its window thread was
responsive. Three main-thread stack samples all reached host `fmod` through
Xbox CRT helper `0x2B6724`; the caller chain continued through the render
path. This was a CPU loop, not a recorded crash or a GPU wait.

Read-only inspection of the main thread's Windows TLS captured
`g_fp_cmp=2`, `g_fp_cc=0x0400`, `g_fp_top=6`, ST(0)=0 and ST(1)=360.
The remainder had already reached zero, but the generated `FPREM` neither
cleared its completion bit C2 nor changed the stale comparison result.
`FNSTSW AX; SAHF; JP` then tested `g_fp_cmp==2` rather than AH's actual parity
bit and re-entered the loop indefinitely. The old heap-reservation warnings
in the log were already known save-stream behaviour and were not evidence
for the cause of this freeze. The user's INI had no Responsive movement
override, so movement was still Original.

Runtime commit `9821b58` clears C2 after its complete host `fmod`/`remainder`
calculation, and makes SAHF snapshot AH's flags into `g_eflags`, preserving
unaffected bits and tracked overflow. Following branches read that saved
state, including when AH changes afterward or the last comparison was
unordered. The quotient condition bits remain outside this completion fix.
The old FPU-branch fixture also needed an instruction address for its newer
translator interface. No engine source was copied or adapted.

The complete private regeneration translated 35,114 routines with zero
failures and nine unresolved stubs. Only CRT chunks 56 and 57 were installed:
they contain the remainder completion/status changes and other SAHF users.
The only other generation difference was the existing alive-action wrapper's
comment spelling; its code was unchanged. The runtime patch relative to
`f5f395f` now includes `9821b58`; reverse-application checks against the
current committed runtime pass, without including the pre-existing
`xbox_memory_layout.c` working-tree modification.

Validation:

- The real generated `0x2B6724` regression timed out before the fix. After
  regeneration, all 208 cases finish with correct values, stack, FPU stack,
  callee-saved registers and control word. Cases include the live 0/360 state,
  stale unordered/C2 values, both signs, large ratios, tiny values, signed
  zero, NaNs and invalid inputs. All twelve title CTests pass.
- Thirty-three focused translator tests ran, with one compiler-dependent
  skip. New tests cover both remainder instructions and all 256 AH patterns
  for SAHF's unsigned, parity, zero and sign branches. The legacy FPU checks
  also pass, with their compiled helper skipped because its compiler was
  unavailable; the MSVC title regression above executes the actual loop.
- The rebuilt normal executable completed a 125-second private launch into
  the user's copied Dunes save, including firing and weapon switching, with
  continuing presentation around 120 fps and no observed freeze. This does
  not reconstruct the exact laser/enemy encounter; the captured-state
  regression directly exercises the loop that trapped the user's process.

Evidence is under `analysis/freeze_20261112`: thread samples, live TLS values,
logs, old CRT chunks and executable, a SHA-256-verified ten-file UDATA/TDATA
snapshot, and the private `normal_fixed` game/captures/log. Private tests use
their own saves, partition images, INI and warm shader-cache copy. The user
closed the frozen game after diagnostics were captured. No test process is
left running, and the user's saves/settings remain unchanged.

The installed Release executable SHA-256 is
`FAE38EA4874B7F783E2850B25A00B112C8E999CE91834174B83021C3553EDA51`.
The source and runtime changes are committed locally; no release was
published and no runtime branch was pushed. Turok files were untouched.

## Restore original movement as the only behavior

The user preferred the default movement and requested removal of Responsive.
The PC Controls row, INI parsing/writing, keyboard-ownership tracking and
acceleration/braking override have been removed. Old `keyboard_movement`
entries are ignored. The alive-action routine `0x7CF20` is again called
directly, with its generated definition restored to the original name;
future regeneration no longer aliases it as a manual wrapper. The retired
option's tests/stubs were removed along with its implementation.

All twelve title regression tests pass, including the CRT remainder freeze
regression. The previous executable/map are retained in
`analysis/remove_responsive_20261112`. The installed Release executable
SHA-256 is
`8F30B4698DBBB8682C045006AD16D5FC10B08CD83E72900427DC37CBF77825E2`.

A normal private Dunes launch verified acceleration 100 and braking 60 while
using a deliberately stale `keyboard_movement=Responsive` test INI. The
Release map contains none of the removed override/ownership symbols.
`analysis/remove_responsive_20261112/normal_check/capture_2.bmp` shows the
PC Controls page ending in Mouse speed, Invert mouse Y and Restore defaults,
with no movement row. Private saves/settings/cache were used and the owned
test process was closed. User saves and settings were not modified. The
combat-freeze correction remains included; no runtime or Turok source changed.

## Review of related math and status hazards

Following the captured remainder-loop freeze, the user requested a review
for similar failures. The review targeted the generated math/status paths
and nearby C operations rather than treating older log warnings as causes.
Three additional defects were reproduced and corrected in the isolated
runtime, with one local commit per fix:

- `fe33316`: FSIN, FCOS, FSINCOS and FPTAN retained an old C2 flag after a
  successful operation. Sam's real CRT sine helper `0x2B50F1` interpreted
  that as failed range reduction and processed the already calculated sine
  again: input 0.5 returned about 0.461269555 instead of 0.479425539. The
  translator now clears C2 on completion and reports finite arguments of
  magnitude at least 2^63 as out of range, retaining ST(0) and avoiding the
  extra push. FPTAN also propagates the NaN result into both slots for
  invalid inputs, matching the native CPU reference instead of pushing 1.
- `9ddfaef`: FSCALE converted its exponent directly from double to int.
  Large positive exponents could become INT_MIN and underflow to zero;
  NaN/infinity conversions also had undefined C behavior. A bounded helper
  truncates finite exponents safely and handles NaN, infinity and signed
  zero explicitly. Native FSCALE confirmed the special-value results.
- `0263c30`: logical SHL/SHR counts were not masked to five bits, unlike
  the already guarded SAR/double-shift paths. This allowed undefined C
  shifts and negative carry-bit indices. Values now shift as unsigned,
  counts are masked, zero-count immediates preserve the incoming condition,
  and narrow left shifts avoid invalid carry expressions for large counts.
  Compiler warnings for invalid shift counts disappeared in the new build.

The trig range/completion behavior is also documented in Intel's
[instruction-set manual](https://www.intel.com/content/dam/www/public/us/en/documents/manuals/64-ia-32-architectures-software-developer-vol-2a-manual.pdf).
The new MSVC/x64 math fixture executes native x87 instructions as the
independent reference for trig status, stack depth and scale results. It
saves/restores the host FP/SSE environment around those reference calls.
Logical shifts are swept against unsigned bit/reference results at 8, 16
and 32 bits for all 256 CL counts, including preserved zero-count carry,
defined carry cases and a constant count of 61. The fixture also extracts
the user's actual generated CRT sine helper without committing disc code.

The initial combined fixture had 347 failing boundary checks. After the
fixes and additional range-boundary cases, all 17,587 checks pass. All
thirteen title CTests pass, including the existing captured-state remainder
loop, audio, DMA, renderer and controls regressions. The focused translator
suite ran 62 tests with five compiler-dependent skips; the four newly split
code-generation checks were also run successfully after their commits.
The compiled MSVC/native-x87 fixture supplies numeric coverage independently
of those unavailable compiler helpers.

The review also checked the guarded FIST/rounding helpers and the current
title's instruction inventory. There are 152 FSIN, 69 FCOS, two FSINCOS,
eight FPTAN and eighteen FSCALE sites. There are no FCOMI/FUCOMI-family
instructions in this title, and none of the 720 generated integer divide
sites use an EAX-dependent divisor; broader changes to those unused alias
cases were not made. This is not full ISA conformance, exception emulation
or a whole-engine crash audit. The independently reproduced NVIDIA
cold-cache shader compiler failure remains unresolved.

A complete private regeneration translated 35,114 routines with zero
failures and nine unresolved stubs. Sixty-seven changed generated files
were installed after checking that every routine partition/definition name
was preserved. The runtime patch relative to `f5f395f` includes the three
commits above, and its reverse-application check succeeds. The pre-existing
`xbox_memory_layout.c` working-tree modification remains outside the patch.

Evidence, the old executable/map, generated-code backup, before/after test
results and the private Dunes game are retained under
`analysis/math_audit_20261112`. The Release executable SHA-256 is
`F6A1F5838A954587E89FC9B7E2118392DFCDA76086ED7E196DD075D9E82E9C55`.

The rebuilt normal executable completed a 125-second private Dunes launch,
including sustained firing, strafing and forward movement, without an
observed hang or crash. Gameplay continued near the selected 120 fps cap;
the final capture still shows health 100. This is a short scene check, not
a whole-game soak or a reproduction of every enemy encounter. The copied
UDATA/TDATA, sparse partition images, settings and warm shader cache were
private. All ten original save files and the user's INI still match their
pre-test snapshot. The owned test process was closed. Changes are committed
locally; nothing was published, and Turok sources were untouched.
## 2026-11-12: walker shadow investigation (unconfirmed)

The user reports that large biomechanical walkers' shadows disappear as the
view changes, sometimes approaching and sometimes receding. Backing away
can restore them; preplaced walkers can lack visible shadows while newly
spawned walkers initially show them. This is not established as a recomp
regression or confirmed original-hardware behaviour.

The user's first three F11 captures contain a batched multiplicative
simple-shadow draw (`ZERO / ONE_MINUS_SRC_COLOR`, texture `80D50000`, 32x32).
The old capture only recorded its first vertex, insufficient to identify
individual shadows. Runtime `0a3d6c6` adds all shadow corners, projected
positions, vertex colours, the fixed transform and depth range to requested
F11 captures only. It does not change submission, shading, clipping or depth
testing. No engine reference code was copied or adapted.

Two further user captures from the diagnostic Release contain 7 and 5 shadow
quads respectively, with vertex RGB strengths from 26/255 (about 10%) to
full strength. In the close view, the quad under the foreground walker has
positive clip W at every corner and nonzero intensity. Its receiver plane
is slightly above the floor plane sampled from scene geometry. This does
not support the initial whole-quad near-plane rejection hypothesis, and
does not establish that every shadow is rendered correctly.

Original XBE disassembly (`0x222D0C..0x222D2F`) applies `0.9 * intensity +
0.1` in the simple-shadow branch. The lighting/shading eligibility and model
render flags gate submission earlier in that routine. The public Serious
Engine source was consulted as a naming/behaviour reference, not used as an
implementation. A matched Xbox/xemu scene remains needed to separate
original lighting/visibility behaviour from a renderer discrepancy. No
forced shadow-strength or visibility change has been made.

The diagnostic Release built successfully, SHA-256
`4041F9D1E85C52999F31DCB30C3DCD6DDBC5F3CDE17F213210304122A8A92943`.
All 13 title CTests pass; the user-generated F11 captures confirm the new
per-quad diagnostics execute in normal gameplay. Evidence and private-save
test material are in `analysis/walker_shadows_20261112`. Test launches used
copied UDATA/TDATA, sparse partition images, private settings and caches;
the owned test process has ended. No rendering fix or original-hardware
verification is claimed. The pre-existing runtime memory-layout change is
untouched, and no runtime branch or release was published.

## 2026-11-16: main-menu cheats and optional pause entry

Issue #3 requests single-player cheats. The user requested a main-menu Cheats
page with an option to expose it in the pause menu. `pc_cheats.c` owns the
remembered choices and title-specific gameplay hooks; `pc_cheats_menu.inc`
uses the existing native menu construction, keyboard/controller and pointer
paths. All effects default off. Pause visibility is independent, defaults off,
and is restricted to a single-player session.

The USA XBE registers `cht_bFly`, `cht_fTranslationMultiplier`,
`gam_bInfiniteAmmo` and `sam_bUnlockAllLevels`. The new code uses the original
GiveAll routine `0xCA160`, powerup damage helper `0x4C580`, player damage
receiver `0x779D0`, alive action `0x7CF20`, cheat update `0x7D770`, and relative
entity timer `0x1E6F00`. Manual wrappers preserve full regeneration through
the existing `--exclude-manual` pipeline. No engine reference implementation
was copied or adapted, and no runtime source was edited.

The network object's session properties are at +0x9CC. The original version
incorrectly used +8 as the single-player flag; the correction below establishes
the actual +0x10 field from the Xbox initializer and a loaded save.
Player pointers, ownership and the player vtable are checked. Speed/jump,
native flight and ammo flags are scoped around their original calls; health
does not revive a dead player. Double jump accepts one additional press while
airborne and resets on landing. Firing speed scales only timers belonging to
the player's weapon entity. The sniper's two post-shot timers retain a 50 ms
transition instead of the original bolt/recovery delay. The unlock option
temporarily overrides the level selector in the front end and grants inventory
through the original GiveAll when play starts. Granted inventory can persist in
an ordinary game save and is not revoked by turning the option off.

The user spotted that Cheats and Quit Game appeared immediately instead of
sliding in. Their custom text buttons had resting positions without the native
horizontal endpoints. Creation and each return to the main menu now apply
the original `0x1AFBA` setter: Cheats enters from the right and Quit Game from
the left, continuing the original alternating five-row pattern. Endpoints
are not rewritten every frame. The optional pause entry receives a matching
alternating endpoint on entry too.

Fourteen CTests pass, including menu scrolling, mouse aspect mapping,
controller keys, optional pause visibility, replayed side-entry endpoints,
guest stack/FPU balance, original defaults, multiplayer/thread isolation,
invalid objects, dead/cinematic players, multipliers, ammo, double-jump
edges, timer restoration and INI persistence. The cheat fixture also extracts
the actual generated damage/GiveAll routines from the local disc generation.
Live window/gameplay verification remains pending. Computer Use attempts
were denied by its automatic app-access check despite the user's explicit
authorization and subsequent full-access instruction. A private
normal-discovery launch and the old executable/map
are retained in `analysis/cheats_20261116`. Tests use copied saves, settings,
partition images and a private warm shader cache.

The rebuilt Release is installed at `build/Release/serious_sam_recomp.exe`.
The private normal launch continued presenting near its selected 120 fps cap;
this is log evidence of progression, not visual or gameplay verification.
All eleven snapshotted user save/profile/settings files still match their
pre-test SHA-256 hashes. The runtime's pre-existing memory-layout modification
and all Turok worktrees remain untouched. No release or remote changes were made.

## 2026-11-16: cheats rejected a real single-player save

The user's existing Suburbs save reproduced the reported failure. The copied
session had property words +8=0, +0x0C=1 and +0x10=1, a valid player vtable
`0x3ABCD0`, health 74.33437, armor 25 and partial ammo. The cheat gate used
+8, so every effect was incorrectly rejected as multiplayer. This was an
implementation error, not an incompatibility requiring a new game.

The original Xbox single-player initializer `0x80040` explicitly writes zero
to +8 and one to +0x10. Its multiplayer initializer `0x800E0` writes zero to
+0x10, including cooperative mode. The gate now uses +0x10. The regression
extracts both original generated initializers and tests their real flag writes,
including cooperative and competitive multiplayer. Previously the synthetic
fixture had supplied the same incorrect flag as the implementation. All 14
title regressions now pass with the independent initializer coverage.

A private normal-discovery candidate loaded the copied existing Suburbs save
and reported single-player=1. Health and armor each remained approximately 200
(199.975 between the original overheal-decay update and the next action),
and all nine ammo counts matched their capacities. The normal executable was
initially open in the user's session, so the candidate built to a private output
directory. After that process ended the verified candidate was installed at the
normal Release path. No user process was terminated. The candidate test window
was left open after the user's physical Escape stopped Computer Use; it uses
private saves and settings under `analysis/cheats_saved_game_20261116/native`.

## 2026-11-16: renewed Suburbs walker/floor investigation

The user's F11 capture, copied to `analysis/shadows_suburbs_20261116`, matches
the close walker screenshot. It contains nine simple-shadow quads. The last
quad projects approximately to x=234..317, y=195..220 in the logical 640x480
image, beneath the foreground walker. Its corners all have positive W and
RGB strength 26/255 (10.196%). The first distant quad is full-strength; the
remaining eight use the low strength. The draw uses the expected multiplicative
ZERO/ONE_MINUS_SRC_COLOR blend and depth testing without depth writes.
Submission is therefore established for this captured walker; whether GPU
depth/culling/sampling suppresses it or its low intensity explains the image
remains unresolved. No renderer correction is claimed.

The separate floor screenshot shows a sharp polygon-shaped change in texture
or lighting. The walker capture does not cover that same view, and original
Xbox/xemu parity is still unverified. It cannot yet be classified as original
level authoring or a recomp defect. Computer Use became available for this
session, but a physical Escape stopped it during the private saved-game check;
no further window input was issued afterward.

### Follow-up: separate GPU visibility from native shadow strength

The renewed investigation now has a private reproduction, using copied
Suburbs saves, settings, sparse partition images and a private shader cache.
Runtime diagnostic inputs navigate out of the saved indoor position to the
walkers. No input or memory writes target the user's normal game process.

An isolated D3D11 probe draws the exact previously captured foreground quad
and fixed transform over a clear depth buffer. Hardware and WARP both shade
1,559 pixels; disabling culling or depth does not restore additional pixels.
This checks the transform, winding and multiplicative combiner in isolation.

A temporary, opt-in GPU probe then replays each shadow quad with colour/depth
writes disabled and counts samples with original depth versus no depth. The
replays are excluded from the game's ZPASS counter. In `depth_close.txt`, quad
6 projects to x=321..401, y=279..305 beneath the visible walker. It passes
190,776 of 201,396 raw samples (about 94.7%). These are scaled/MSAA samples,
not logical pixels. Quad 5 passes only 13 of 22,442, but projects behind the
building at x=144..193, y=257..264. That rejection is not evidence that the
visible walker's shadow is blocked by its floor.

The real 32x32 blob texture decodes successfully: red maximum 245, mean
68.2334. Combined with vertex RGB 26/255, this gives at most approximately
9.8% darkening, and a texture-wide mean of about 2.7%. Temporarily changing
the native minimum from .1 to 1 in the **private process only** produces
clearly visible ground blobs (`strength_full.bmp`). The value was restored
immediately. This is a diagnostic comparison, not a rendering fix or a
proposed default; the shared constant can affect other native calculations.

CPU lighting diagnostics locate the low input in the original engine path.
These skeletal models use `222FE0`; instructions `223213..223230` apply the
same `.9 * shade + .1` policy as the previously inspected `222A20` branch.
The traced sunlight is RGB 140/140/140. Two near walkers sample the 64x171
baked sunlight mask at (59.830078125,108.0400390625) and
(47.5693359375,94.4228515625). All four interpolation bits are zero for both,
so the engine reports no sunlight there and reaches its minimum blob strength.

`lighting_memory.json` preserves private entity/shading-cache and mask data;
`mask_verification.json` compares 16 live masked-light samples with direct
bit lookup and bilinear interpolation, with zero mismatches. All three
captured mask byte arrays are exact matches inside the original disc's
`Levels/FE08_Suburbs.wld` in Main.gro, at decompressed offsets 171001, 158867
and 150480. The near walkers use the last mask. This rules out corrupted
saved mask bytes for this reproduction. It does not independently validate
the engine's world-position-to-mask coordinates against Xbox/xemu.

The evidence therefore locates the faintness upstream of GPU drawing in
this scene. A matched original Xbox/xemu view remains needed to establish
whether those lighting lookups and the resulting appearance match the
original. No unconditional strength increase, disabled depth test or other
rendering correction has been installed.

All temporary GPU and generated-code changes were restored after recording
the evidence. The ignored analysis directory retains the probe source and
patch. The normal Release exe is byte-identical to its pre-investigation
copy (SHA-256 `5c73e1fde5ca93ca4c7a9fc68cffbed831619372ba1f029a12d8929e80ea324d`).
All 11 original save/settings hashes match, and owned shadow-test processes
have ended. The pre-existing runtime memory-layout change was untouched.

### Opt-in stronger walker shadow trial

At the user's request, `tools/test-walker-shadows.cmd` now launches the normal
Release executable with `RECOMP_WALKER_SHADOW_MIN=1` (100%, as requested).
Normal launches have
the original appearance. `pc_shadows_load` reads the trial value once at
startup; absent/empty/zero, malformed, nonfinite or out-of-range values leave
the original path active. Valid minimum values are 0.1 through 1.0.

The title-only `1BC270` wrapper checks the native skeletal shadow caller
`223235`, the Biomech entity vtable `3AD9D8`, and that ECX is that entity's
skeletal instance. It raises only input strengths below the chosen minimum
and at least 0.1. It restores the argument bits after the original call.
The original routine still controls the receiver plane, texture, fog/haze,
projection, depth testing and blend. No global engine constant or sunlight
mask is changed. Native Biomech constructor/setup `97760` and neighbouring
setup code identify its WalkerSmall/WalkerBig resources. Keep the wrapper's
exact `_gen` extern for regeneration; generated chunk 38 has the corresponding
body renamed `_gen` locally.

All 15 title CTests pass. The new test covers default/explicitly disabled and
invalid settings, weak and stronger shadow inputs, unrelated entity/caller
and instance rejection, receiver-plane preservation and the guest stack and
argument bits. The visibility change is experimental; original Xbox parity
has not been established.

The normal Release executable was launched with private save/settings copies
in both disabled and enabled modes. The disabled F11 capture retains RGB
26/255 on the foreground walker shadow. At the user's requested 100%, the
enabled capture records RGB 1 at all four corners. Actual-window inspection
confirms clearly visible ground blobs beneath both close walkers in Suburbs.
The original texture still provides the soft edge. A preliminary 50% trial
also worked; the delivered launcher now uses 100%. Evidence is under
`analysis/walker_shadow_trial_20261116/original` and `strong`.

Installed Release SHA-256:
`703f657e6eace7db699cca73b167d95074f63d0de6221048c50850c239355e64`.
The previous executable remains under `analysis/shadows_suburbs_20261116`.
All owned trial processes ended and all 11 original save/settings hashes
match. Runtime sources, including the pre-existing memory-layout change,
were untouched by this title-only trial. Nothing was published.

### Beta v0.1.5 packaging checks

The user requested committing and publishing a release. The package contains
only the verified Release executable, the same compiler DLL as Beta v0.1.4,
the README and `tools/test-walker-shadows.cmd`. The launcher now locates an
executable beside its parent directory in an extracted package, and falls
back to `build/Release` in a source checkout. No game files, saves, personal
settings, logs or analysis captures are packaged.

All 15 CTests pass again. The exact ZIP was extracted into a private directory
and its included CMD launcher was executed against the copied Suburbs save.
The startup log confirms minimum 1, and the foreground shadow's F11 vertex
RGB is 1 at every corner. The frame shows its ground blob. Evidence is under
`analysis/publish_20261116/smoke`. The executable hash remains `703f657e...`.
The original save/settings hashes are unchanged. Release notes distinguish
the optional shadow visibility adjustment from unverified Xbox parity and
retain the unresolved stability and floor-seam issues.

### Normal-launch walker shadow correction

After Beta v0.1.5 was published, the user reported the walker still had no
visible shadow. Their running executable was the published `703f657e...`
build at the normal Release path. Its current startup log had no enabled
shadow override: the ordinary launch still used the original strength.
Leaving the requested 100% change behind a separate CMD launcher caused this
failure in normal use.

`pc_shadows_load` now defaults to full strength when the environment variable
is absent. Explicit zero or invalid overrides retain the original strength,
and startup logging identifies both states. Scope, receiver geometry, fog,
texture and GPU depth/blend behavior are unchanged. All 15 title tests pass;
the shadow fixture now checks the actual default rather than treating a
missing variable as disabled.

A direct launch of the candidate executable, with
`RECOMP_WALKER_SHADOW_MIN` absent and no CMD launcher, loaded the copied
Suburbs save. The log reports minimum 1 enabled (default), the foreground
quad's F11 RGB is 1, and actual-window inspection shows its dark ground blob.
Evidence is under `analysis/walker_default_20261116/native`.

The user closed their running game before installation. The previous exe/map
are preserved under `analysis/walker_default_20261116/previous.*`, and the
verified candidate is installed at the normal Release path. SHA-256:
`1bc05fdba831383b50358ff0c9a048b83cdc699b916a51523630304e797836e9`.
All 11 original save/settings files snapshotted before this private test
match afterward. The owned test process ended; no user process was stopped.

### Walker shadow source and geometry audit

The user requested investigating the underlying lighting behavior across levels,
comparing walkers with the headless bomber and bull. They also explicitly stopped
screen viewing and required preserving the current save. This audit uses original
XBE instructions, generated CPU routines, and private text diagnostics only.

Walker vtable `3AD9D8`, bull `3AD5D0`, and beheaded `3B1DB0` share placement,
shading-adjustment and skeletal-instance methods at offsets `48`, `B0`, and `BC`.
The shared native shadow eligibility function `1BBEC0` returns true. The native
skeletal renderer is the only generated caller of simple-shadow entry `1BC270`.
Both walker variants use the same constructor and are covered by the existing
strength workaround. No walker-specific shadow rejection was found here.

Original `.bmc` boxes give the minor walker and bull the same 3.75 by 3.75
ground footprint after instance scaling and the native 1.25 margin. The major
walker produces 7.5 by 7.5; beheaded variants produce 0.9375 by 0.9375. A private
fixture executes the actual generated projector `1CD120` and its geometry
helpers: five model configurations, five distances, three yaw angles, two
strengths, plus the viewer-on-plane rejection cases. All 155 cases pass checks
for footprint, finite output, above-plane bias, color and guest stack/FPU balance.
The native distance bias is 0.005, with a 0.01 minimum.

The private Dunes run produced 11 usable cached lighting coordinates and 55
masked-light samples. Independent calculations match all of them. Captured mask
bytes occur unchanged in the original `Levels/FE07_Dunes.wld`. The run also
finds 11 walker, five bull and six beheaded vtable matches, but these actors have
not rendered and their ground caches are empty. They cannot substantiate an
active walker-versus-bull comparison. This evidence does not prove parity with
original hardware, nor does it identify a new production correction.

A subsequent private Suburbs replay reproduces the previously recorded input
sequence, then requests native lighting-cache refresh. All 18 cached
ground-to-mask coordinates and 15 masked-light samples match independent
calculations. The masks exactly match the original level file at offsets
158867 and 150480. Crucially, the same walker class samples sunlight 1 at
`(-82.5, 0.00275, 654.25)`, but 0 at five other rendered positions, including
`(-70, 0.00275, 734)`, `(-70, 0.00275, 774)`, and the close pair around
`(-33.6, 0.00475, 801.5)` / `(-14.5, 0.00101, 789.7)`. All six have model
alpha 255. The zero results come from four zero mask bits, not from interpolation
rounding. Their selected ground points lie on the captured horizontal ground
plane to numerical precision. This narrows the discrepancy to location-dependent
lighting and supports the prior upstream-of-drawing diagnosis. It is not proof
that every receiver-polygon choice matches Xbox, or that the user's other level
has the same cause. No active walker/bomber/bull comparison was obtained in Dunes.

Evidence and fixture source are ignored under
`analysis/walker_path_audit_20261116`. The diagnostic executable has a hidden
window and muted host audio; it issues no framebuffer capture. Only its own
process and copied game data are used. Where needed, clearing that process's
native valid-shading cache flag requests a normal recalculation; no positions,
light masks or shadow strengths are changed by that request.

The current real save was independently backed up first, including UDATA,
TDATA, settings and all six save partitions. All 17 backup manifest hashes were
verified. A later check also confirms all 11 original profile/settings files
still match. Backup and restore notes are in
`analysis/walker_path_audit_20261116/save_backup_20261116`. The installed v0.1.6
executable remains byte-identical (`1bc05fdb...`); no additional fix or release
is claimed from this audit.

## 2026-11-21: super jump and double jump (issue #3)

The issue #3 reporter found that double jump behaved like a super jump and
that the super jump effect stayed after both options were turned off. The
original cheats doubled `0x407AE0`, which the USA XBE initialises to 1.9:
the standing eye height (`0x407AE4` 0.7 crouch, `0x407AE8` 0.4 swim). The
player routine `0x74D90` copies it into the viewpoint `+0x348` on stance
changes, so the camera stayed raised until the next stance change and could
be saved. Double jump wrote the same field, not a velocity.

The real jump speed is `plr_fSpeedUp` at `0x407ADC` (11.0). The action
builder `0x70810` sets the action's vertical translation to +/-11 while Jump or
Crouch is held. Player `+0x120` is the world velocity, with y at `+0x124`
(the 11-10 movement samples peak at 10, the forward speed, and the camera
sits 1.9 above `+0x3C`). The cheats now act on that velocity after the
original routine: super jump scales a Jump-held takeoff once by 1.6 (about
2.5x height); double jump raises vertical speed to a full (or super) jump on
one fresh airborne press, resetting on landing. A viewpoint height of exactly
2 x 1.9 is restored to 1.9 on every alive-action tick, repairing affected
saves. `0x407AE0` is no longer modified.

All 15 CTests pass; the cheat test covers takeoff scaling, the once-per-jump
rule, ledges without Jump, super double jump and the camera repair. In the
user's Suburbs session, every super-jump takeoff logged 11.00 -> 17.60, and
double jumps raised speeds from -7.9..7.1 to 17.6. The user also confirmed that
the straight diagonal ground shadow line near the Suburbs rooftops appears on
original hardware.

## 2026-11-22: optional stick deadzone (issue #5)

Issue #5 reports very large controller deadzones. They are the original
game's own, in two per-axis stages. The engine's pad setup `0x1DD1D0` gives
every half axis min 8000 / max 0x7FFF, and the poll `0x1DC9B0` stores
`max(0, |raw| - 8000) / 24767`. Every move/look control in
`Controls/Xbox/00Axes.ctl`..`03Axes.ctl` (Main.gro) then has `DeadZone: 0.2`,
applied at `0x45ABB` as `clamp((v - 0.2) / 0.8)`. Nothing registers until
about 40% of stick travel (raw 12953), and because both stages are per axis,
small diagonals lose their smaller component. The runtime passes XInput
values through unchanged (its own deadzone is 0).

**Options > PC Controls > Stick deadzone** offers Original (default), 5%, 10%,
15% and 20%, saved as `[pc_controls] stick_deadzone`. Modern choices apply a
round deadzone to the host stick, stretch the remaining circle to the game's
square (a full diagonal still reaches 1 on both axes), then emit the raw value
whose result after both original stages is exactly the wanted deflection.
The toolkit gained a generic `xbox_InputSetStickFilter` hook, called for a
real pad after the axis map; the title-specific mapping is `src/pc_stick.c`.

All 16 CTests pass; `pc_stick_test` models both original stages and checks
the smooth start, linear scale, preserved diagonal directions, full diagonal
speed, monotonic response and INI labels. The user tested 10% with a
controller and reported that it feels good; the log shows the choice and the
host pad on port 0.

## 2026-11-29: keep the modern stick response round (issue #5)

The reporter found that tracing a circle with the right stick still turned
the view in a square. The 11-22 mapping stretched the stick circle to the
game's square so a full diagonal reached 1 on both axes; partial diagonals
were up to 41% stronger than cardinals. Modern choices now keep the response
round (`k = r / |v|`). A round-gated pad's full diagonal (about 23170, 23170)
gives 0.71 per axis, more than the original's 0.52 there.

The game also turns at different rates: `ctl_fButtonRotationSpeedH` is 200
and `ctl_fButtonRotationSpeedP` is 100 deg/s (XBE defaults at `0x407B34` and
`0x407B38`), so a stick circle traces a smooth 2:1 oval. That is original
tuning and is unchanged. `pc_stick_test` now traces stick circles at several
radii for every choice and requires a round result within 1% with
directions preserved. All 16 CTests pass. The user repeated the doorway test
at 10% and reported that the circle is better.

## 2026-12-31: native Direct3D, DirectSound and controllers

The toolkit is Turok's released multi-renderer one merged with Sam's fixes.
Its native graphics queue, sound mixer and pads now stand in for the emulated
NV2A, APU and OHCI. All three are on by default and can be switched off one by
one (`RECOMP_NATIVE_GPU`, `RECOMP_NATIVE_SOUND`, `RECOMP_NATIVE_USB`).

Where Sam's libraries (XDK 4928) differ from Turok's:

- Visibility tests are real: Sam reads the counts for lens flares and models.
  The queue has an operation for them, where Turok answers "all visible".
- `sub_00304F90` is `IsBusy`. The film's thread draws a frame only when it
  answers no, while the main thread sleeps until the film is over. The last
  fence was queued but not sent, so it answered yes for ever and the boot
  stopped on a black screen. It now sends what is waiting before it answers,
  and `Swap` sends the whole frame. Without the second part every other film
  frame was skipped (16 fps instead of 32).
- A film can be presented before the first clear of a colour, and only that
  clear opened the window. A native present opens it too.
- `Clear` packs its colour for 16-bit targets, and always gives a rectangle.
- Shadow maps stay 16 bits deep, as on the console: the renderer's exact ones,
  on by default for Turok, are turned off in `main.c`.

Checks. A compare run through the boot movie, the menus, the briefing and the
start of Suburbs had 638,976 graphics events and one difference, the library's
own clear at start-up. The same path was run without the chip on Direct3D 12,
Direct3D 11 and Vulkan, and the pictures looked the same. With
`RECOMP_SOUND_TRACE=1` both mixers report each buffer's pitch, volumes, bins,
filter and placement: 121 of 122 sounds agree and the last could not be
paired, and 1,366 of 1,371 reports are of the same sound on the same voice.
Recordings of the two differed by up to 3 dB: the native mixer was without the
effects program's reverb and crosstalk filter (see "the effects program" below).

Not checked: other levels, multiplayer, split screen, and sounds that play an
effect's output (none was seen; the log would say so).

## 2026-12-31: speed, extras and Linux

**The game's own frame cap.** Sam limits itself to 500 fps by sleeping 1 ms at
a time. A Windows sleep of 1 ms can last a whole timer tick, so delays of 1 to
49 ms are now waited precisely (`precise_delay`, toolkit `kernel_thread.c`).
Measure speed with that cap lifted: at 500 fps it hides every gain.

**Lifted functions.** `tools/find_lifts.py` takes profiled addresses and lists
the functions that can be translated with registers and x87 slots in C locals;
618 are. One running game, the lifts switched on and off by turns, the cap
lifted (averages, DX12): Suburbs 1743 fps against 917, the temple of level 10
968 against 538. Not lifted: MMX, two switches, functions deeper than the x87
stack can be followed, and the C library's maths.

`RECOMP_LIFT_VERIFY` ran both versions of 456 functions in one level, and of
381 again after the checker was corrected. In the second run no register
differed. What memory differed was the clock at `0x401744`, heap addresses of
strings and sound buffers, and lists of the sound library, which a second run
changes by itself. The control (`_SELF=1`, the original against
itself) shows the same kinds but crashes after a while in the heap, because the
checker puts memory back under other threads; the check is evidence, not proof.
A difference that was real for the checker only: the x87 control word was not
put back between the two runs, which showed as a last-digit rounding.

**Layers.** Sam gives each layer a part of the depth range: sky 0.9 to 1,
world 0 to 0.9, the weapon 0 to 0.1; then blended draws, then the flat HUD
without a depth test. Ambient occlusion is drawn when the solid world ends:
at the first draw of another layer or view, or that is fixed-function, blended
and writes no depth. (The walls' later passes blend but write depth, and the
highlights of models come from vertex programs.) The sun's glare is flat,
depth-tested and comes before the weapon, so it must not end anti-aliasing.

**Quick save.** The main loop `sub_0004B380` looks at two console variables
each frame, `gam_bQuickSave` (`0x47F700`) and `gam_bQuickLoad` (`0x47F6FC`),
does it and clears them. Nothing on the Xbox sets them; F5 and F9 now do.
`RECOMP_QUICK_TEST="5s 15l"` saves and loads by itself.

The first action after such a load is empty. An action carries the view's angles
since the level began, and the player turns by the difference from the last, so
the empty one threw the view up to its limit and the next one down to the other.
`sub_0007DBC0` now gives that one action the player's own angles
(`pc_controls_action_begin`). The view before a save and after its load is the
same on Direct3D 12 and Vulkan. The small turn (2.7 and 1.4 degrees) when a
saved Suburbs game starts is in Beta v0.1.9 too.

**Profile-guided build.** `-DRECOMP_PROFILE=generate`, play, collect the counts
with `pgosweep`, then `use`. It gave about 3% in both scenes (Suburbs 1779 to
1802 fps in four runs, against 1729 to 1735).

**Boot.** 16 starts of 16 played the boot movies and reached the menu, on all
three renderers; the emulated graphics chip froze there in about 4 of 15.

**Linux.** `src/host_platform.h` stands in for `windows.h`. See `LINUX.md` for
what has been run. A disc image was imported by both builds and every file
compared equal to a known good copy.

Not checked: multiplayer, split screen, whole levels, and Linux on a real
graphics card.

## 2026-12-31: the effects program, walker shadows, wide menus

**The effects program.** `Data/dsstdfx.bin` is the XDK's standard image: an
I3DL2 reverb and a crosstalk filter for the placed voices. The game picks one
of 17 reverb presets (`0x4521D0`, 0x30 bytes each; the current one at
`0x452530`) for the area the player is in. The first native sound left all of
that out, and put half of each placed bin into the bass channel, which this
image does not do. The program is now done in C (toolkit `native_effects.c`),
with DirectSound's own settings. Against the image's program on the DSP
interpreter: 6000 blocks at three levels, with a change of settings, no sample
differs. Two faults of the interpreter came up on the way and are fixed there:
the parallel `IFcc` was done whatever the condition, and `macr x1,y0,b` rounded
the wrong value. Compare in the game with `RECOMP_NATIVE_SOUND=0`,
`RECOMP_APU_WAV` and `RECOMP_APU_DSP_PROBE`.

**Walker shadows.** A model's shadow is as strong as 0.9 of the light at its
feet plus 0.1 (`0x223213`). In a building's shade that leaves a tenth: a rule
of the game, the same on a console, and one point under a big walker decides
for all of it. A workaround that drew them in full is gone again.

**Wide menus.** The menu pages and NETRICSA's draw one green picture behind
everything, `sub_001A5D00` with `0x47019C` or `0x47FEF0`. On a wide screen it
is drawn three times, mirrored about a line 14 pixels inside its dark rim, and
the strips of digits as one wider piece. The renderer moves the rest of the
page to the middle as a whole (`nv2a_gpu_set_wide_layout`), 3D models and clip
boxes too. A 3D view counts as the page's if the game did not widen it, which
its scale shows: the NETRICSA logo is drawn in a full-screen view.

**The first start.** `src/shader_seed.inc` has the 42 pixel shaders seen in the
menus and seven levels; a last round through six of them added none. With an empty cache on
Vulkan, 26 shaders came over a quarter of a second late without the list and 2
with it. The game's own vertex programs are not in it, so three draws are about
0.3 s late when the first level opens.

**Menu animations.** All go by the clock, none by the frame. Sam's moves are
two tables of {time, animation, loop, fade, callback}: `0x3FC9E0` from the
start (rises at 2 s, gets up at 10.8 s, knocks on the glass at 45 s with the
sound at 46.75 s, at 60 s goes on to the second) and `0x3FC888` when a page
closes. After 50 s without a press a movie plays, and the first starts again.
A page change takes 0.5 s and starts with its sound. Against v0.1.9 every step
and sound was on time.

What moves in between was uneven: the engine's 50 ms tick (`sub_001A1DB0`, for
the menus' models and for play) comes from the XDK's `timeSetEvent`, a thread
over `KeSetTimerEx` and `KeQueryInterruptTime`. With Windows' 15.6 ms clock
under those, ticks came 30 to 77 ms apart. Timers without a DPC now have a
thread of their own on a high-resolution timer, and the interrupt time counts
in 1 ms steps: 48 to 52 ms, in the menus and in play.

Wide screens had single frames in the wrong shape, as the renderer changed it
only at a flip: the first of the main menu, of a level, and after the pause
menu. A change asked for before a frame's first draw now holds for that frame.
Options sliding away over the pause menu, and NETRICSA in its first 250 ms, were
laid out as the level. The bomb by the title is cut at the 4:3 edge as it
slides in; its glow (`0x470244`) waits for it.

The pause menu opened on Restart Level, not Continue Playing: play holds the
mouse in the middle of the window, and the menu took that place for a move of
the mouse. Where the pointer is as a page opens no longer selects.

**Left as it is: a bright frame after the briefing.** `sub_0005C080` fades the
briefing out for as long as 0.5 s have not passed, tested after the draw, and
only the low byte of the fade is used. The last frame is past 255 (0x107, so
7) and shows the briefing at full brightness, unless it falls in the 2 ms that
make exactly 255. A fault of the game's own code, also in v0.1.9.

## 2027-01-01: what reaches past the middle 4:3

**Menu entries over a level wrapped to the screen's edges.** The renderer takes
what touches the 4:3 edge for a fill and carries it on to the real one. Letters
of an entry sliding by were cut off there and drawn again, stretched, at the far
edge. For a title with its own wide view, one under a tenth of the screen's width
now stays with the rest (`viewport.w` under -1, `gs_main`). Entries
also started 640 to the side of their place, which a wide screen shows; they
start as much further out as it is wider (`sub_0001ACF9`).

**The level beside the sniper's scope.** The black to its sides is an opaque
fill, so a clear, and that is stretched with the screen: two strips at the
edges. They go on to the scope (`sub_001A3590`).

## 2027-01-01: a weapon wheel

Off by default (`weapon_wheel`). `pc_wheel.c` is its control, `weapon_wheel.c`
its drawing, over the renderer's overlay (`nv2a_gpu_overlay`), and
`weapon_pictures.c` draws the fifteen pictures from `Models\Weapons\*_Item.bmc`
and their textures in `Main.gro` (0.2 s, on a thread of its own).

The look is the game's: NETRICSA's green panels and scan lines, the green boxes
and coloured guns of `Textures\Interface\WeaponIcons`, and the menus' letters
(`Fonts\Boink.fnt`: yellow with a red rim; its small letters are its capitals,
drawn smaller). Green box: pointed to; yellow edge: in hand; red: no ammunition.

**The switch is the game's own.** An action has room for a weapon's number:
bits 16 to 20 of its buttons (+0x24), which `sub_00070810` fills from
`ctl_bSelectWeapon` (`0x480498`) and `sub_00078E90` hands to the weapons. The PC
game's number keys set it; no Xbox layout does. The number goes into the
tick's action (`sub_0007DBC0`), not into `ctl_bSelectWeapon`: actions are built
every frame and carried out every tick (50 ms), and only the last one built
counts, so a number set for one build was lost nearly every time.

**Ammunition and order** are the game's: counts at +0x300 to +0x340 of the
weapons, how much a shot takes from `sub_000CA520` (the double shotgun needs two
shells), and the ring in the order of Next weapon (`0x3B02DC`).

Black is kept from the game while the option is on and a level is played.
Layouts 1 to 3 have use and zoom (`0x1220`) on a stick's button too (the default
one checked in play); layout 4 has a favourite weapon on it.

Played with a scripted pad on Direct3D 12, Vulkan and Direct3D 11, at 4:3, 16:9
and 21:9: chosen weapons came, a tap while turning and a menu opened over the
wheel changed nothing, and with the option off Black does what it did.

## 2027-01-01: issue #7

**VSync waited twice.** With VSync on, menus waited for the emulated 59.94 Hz
blank (`sub_003041E0`) and then for the monitor: 36 fps on Vulkan at 144 Hz, 60 on
Direct3D 12. By the same sums a 60 Hz Steam Deck can fall to half rate. The
window's present is the only clock now. In the toolkit, the Vulkan swap chain is
no longer destroyed while its last present may still wait on it, nor made anew
each frame for a "suboptimal" that stays. Switched live five times on Direct3D
12 and Vulkan and four times on Direct3D 11. No Steam Deck was at hand.

**Advanced Controls** (page `0x46CAA8`, built by `sub_00015D20`). Its choice rows
are 0xF0 bytes: `sub_00025D86` constructs one, `sub_0002826D` places it,
`sub_00025CDD` adds a choice, `sub_000245DD` and `sub_000228DA` set and read its
value; +0xD8 lets it go round. Opened by `sub_00015B80` (loads the profile unless
`0x3FA8D8` is 0), kept by `sub_00015C60`, defaults by `sub_00015B40`. Three rows
are added under Sensitivity.

**A fault of the game's own, left as it is:** Default Settings does not change
this page. Yes (`sub_00013EB0`) closes the question, which loads the page again,
and only then sets the defaults; Back then stores the old rows over them. The
three added rows do take their defaults.

**Look speed.** Measured at full stick: 200 degrees a second sideways, 98 up and
down. The axes (`0x480480` to `0x48048C`) are scaled before `sub_00070810` builds
the action, and before the mouse is added to them. At 100/100: 200 and about 210.

**SMAA** (`nv2a_gpu_set_taa(3)`): the authors' shader at its High preset, where
the temporal resolve would be, so before the HUD and with no jitter or motion.

## 2027-01-02: view, crosshair, keys and names (issue #6)

**A name could not be typed.** The Player Name page (`0x466D70`) opens with Done
chosen. W, A, S, D and Space were menu keys there, other letters nothing, and
Backspace was Back, which left the page with the old name. The page's box
(`0x468B90`) takes a letter through `sub_0001EDCE`, which has the limit of 15, and
deletes one through `sub_0001A8B2`; the keyboard now calls those. The name was
found in the new `Profile.dat` after Done.

**View** (`src/pc_view.c`). The PC version's variables are still read and nothing
sets them: `plr_fFOV` `0x407B00`, one angle for each weapon from `0x483C70`, and
`hud_fCrosshairScale` `0x41E1F8`. They are written each frame once a choice is not
the original's. The sniper rifle (13) has its own angle at +0x140/+0x144 of the
weapons, and its zoom compares that with exactly 90, so it is left alone and the
chosen angle takes its place only in the view, at 90.

**Crosshairs and keys** replace the disc's pictures by their hash. The disc has
one crosshair. Keys are for menus only: in play the list of favourite weapons
shows X, which is the controller's there. NETRICSA's Statistics keeps the picture
of the black button.

**Default Settings / Delete player:** neither B nor Esc closes the question, as on
the Xbox.
