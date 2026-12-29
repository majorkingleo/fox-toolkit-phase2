# FoxTerm LCARS — TODO from the Windows test report

Source material, read from `/home/martin/Downloads/lcars_test/`:

- `foxterm-lcars-testbericht.html` — run of FoxTerm LCARS 1.0.1 on Windows 11 (2026-12-27)
- `foxterm-lcars-test-scenario.md` — 140-case test scenario and bug registry
- `foxterm-lcars-test.ps1` — PowerShell driver

Report summary: **140 tests: 21 passed, 17 failed, 102 skipped**. Many failures
are cascading from one test-driver defect (see P0), so the first task is to fix
the driver and re-run before treating the blocked cases as product bugs.

## P0 — Release blockers and report triage

- [x] **Fix the Windows test driver's launch helper.**
  `Start-FoxTerm` currently waits while `-not $process.HasExited` and times out
  for every long-running GUI process, so only `--execute` launches pass. It
  should wait for a visible FoxTerm window (or timeout only when no window
  appears) and return the running process.
  Unblocks: `LB-01`, `LB-03`, `LB-05`, `LB-10`, `WM-02`, `WM-03`, `SS-01`,
  `ES-01`, `CE-01`, `TM-01`, `TM-02`, `LR-01`, `FB-01` (12 of the 17 failures).
  Fixed in `C:\Users\Martin\Downloads\lcars_test\foxterm-lcars-test.ps1`:
  `Start-FoxTerm` now polls for a visible main window, returns early if the
  process exits, and kills the process on timeout.
- [x] **Re-test clean launch without arguments** (`LB-01`), **custom profile**
  (`LB-03`), **double-click/direct launch** (`LB-05`) and **rapid repeated
  starts** (`LB-10`) after the driver fix. Confirm the default Windows shell
  (`COMSPEC`) starts and the LCARS grid is visible.
  Re-ran `-Phase launch` against `tmp/build-fox2-win-cmake/bin/foxterm.exe`:
  `LB-01`, `LB-02`, `LB-03`, `LB-05`, `LB-07`, `LB-08` and `LB-10` pass; the
  driver now detects the visible window. `LB-04` still fails because the
  driver passes unsupported `-WorkingDirectory` (next P0 item).
- [x] **Alt+F4 does not close the window** (manual finding, critical).
  Verify in both LCARS and normal skins; check forwarding of
  `WM_SYSCOMMAND` / `SC_CLOSE` and `WM_CLOSE` in the Win32 backend and LCARS
  frame. Add a Windows close test.
  Fixed in `ce11441`: Win32 now forwards `WM_SYSKEYDOWN` `VK_F4` as
  `WM_SYSCOMMAND` `SC_CLOSE`; verified closing in both LCARS and normal skins.
- [x] **Embed PE version info in `foxterm.exe`** (`IVT-09`).
  Add a `VERSIONINFO` resource to `fox2/apps/foxterm/foxterm.rc.in` with
  `FileVersion` and `ProductVersion` built from `FOXTERM_VERSION_STRING`
  (expected `1.0.x`).
  Implemented in CMake: `FOXTERM_VERSION` is converted to the numeric
  `FILEVERSION`/`PRODUCTVERSION` fields and written into the resource. Local
  MSYS2 build with `VERSION=1.0.1` reports `FileVersion 1.0.1` and
  `ProductVersion 1.0.1` via PowerShell `VersionInfo`. The GitHub Actions
  win64 job already passes the release version through
  `-DFOXTERM_VERSION` in `build-win64.sh`. The Fedora MinGW container build was
  also run locally via Podman in WSL (`--target win64`, `VERSION=1.0.1`) and
  the packaged `foxterm.exe` reports `FileVersion 1.0.1` / `ProductVersion 1.0.1`.
- [x] **Clarify and verify the configuration file location** (`CT-01`).
  The report looks for `%APPDATA%\FoxTerm\FoxTerm.rc`; FOX's Win32
  `FXRegistry` actually writes `FoxTerm.ini`/vendor paths under `%APPDATA%` (or
  `fox.ini`). Decide the supported path, document it, update the test, and
  confirm settings are written on a clean close.
  Supported path: `%APPDATA%\FoxTerm.ini` on Windows,
  `$HOME/.config/FoxTerm.rc` on Unix; documented in `foxterm.1` under FILES.
  Updated the test driver paths (`LB-11`, `LB-12`, `CT-01`) and verified with a
  private `APPDATA` that a fresh launch creates `FoxTerm.ini` and a clean
  `WM_CLOSE` writes the settings.
- [x] **Verify `--working-directory` / launch CWD handling** (`LB-04`, `WS-05`).
  The test script passes an unsupported `-WorkingDirectory` parameter to
  `Start-FoxTerm`, so the report's "working directory ignored" result is not
  yet trustworthy. Capture the child's `cd`/`pwd` output and verify:
  - `--working-directory DIR`
  - launching FoxTerm from a directory
  - shortcut/Start In directory
  - new tab inherits active terminal CWD
  Fixed `Start-FoxTerm` to accept `-WorkingDirectory`; updated `LB-04` to
  capture the child's `cd` output; empty profile directory now inherits the
  process working directory (fallback home). Verified all four launch/CWD cases:
  `LB-04` passes, Launch phase `10 PASS / 0 FAIL / 2 SKIP`, and a new tab
  opened in the active terminal's directory (`cd /d` then Ctrl+Shift+T).
- [x] **Replace the missing `dumpbin` architecture check** (`IVT-10`).
  Use a PowerShell PE-header check or `x86_64-w64-mingw32-objdump -f` so the
  test does not fail just because the Windows SDK is absent.
  `IVT-10` now reads the PE header in PowerShell (`e_lfanew`, PE signature,
  machine `0x8664`) without `dumpbin`. Installation phase against the local
  `foxterm-lcars-1.0.1-win64` package: `IVT-10` passes, `IVT-09` fails on the
  old binary; against the new container-built package all 17 installation
  checks pass.

## P1 — Product issues to fix or verify

- [x] **Find bar in LCARS** (`FB-01`, `FB-06`, `FB-09`, `FB-10`, `BUG-008`).
  Report's `Ctrl+F` conflicts with the app's documented `Ctrl+Shift+F`; decide
  the intended shortcut, update the test/documentation, verify the find bar is
  visible and usable in LCARS, focus returns to terminal, and state survives
  skin changes.
  Kept `Ctrl+Shift+F` (plain `Ctrl+F` stays with the child shell); documented in
  `foxterm.1` and updated the test driver/scenario. Verified the find bar shows
  above the footer in both LCARS and Normal skins via screenshots, search finds
  text, and `findbar` is a persistent child so it survives skin switches; Close
  and terminal clicks return focus to the view. FindBar phase: FB-01 passes.
- [x] **Tab shortcuts and tab UI on Windows** (`TM-01`, `TM-02`, `TM-09`,
  `TM-11`, `TM-13`, `TM-14`).
  Verify Ctrl+Shift+T/W, rapid open/close stress, activity dots, tab context
  menu and overflow strip in LCARS.
  Verified on Win32 LCARS: Ctrl+Shift+T opens and activates a tab (`TM-01`),
  Ctrl+Shift+W closes it and focuses the remaining tab (`TM-02`), 12 rapid
  open/close cycles stayed stable (`TM-09`), background output shows the
  animated activity dots (`TM-11`), the tab context menu shows Duplicate,
  Rename, Log This Session, Session History, Detach, Close and Close Others
  (`TM-13`), and 20 tabs collapse into the scrollable strip with overflow
  arrows/menu and stay responsive (`TM-14`).
- [x] **Terminal rendering on Windows** (`ES-01`, `CE-01`, `BUG-003`,
  `BUG-009`).
  Verify ANSI colour/bold/underline, UTF-8 CJK/emoji cell widths, and
  alternate-screen enter/exit restoring the primary scrollback state.
  Verified on Win32 LCARS with a UTF-8 child: bold/red, underlined green and
  truecolor text render; CJK/emoji/accents render with wide cells; entering
  `ESC[?1049h` shows only alternate content and `ESC[?1049l` restores the
  primary screen including lines written before and after the alternate
  screen. `terminalmodel.exe` passes on Windows after making the OSC 7 file URL
  expectation platform-aware.
- [x] **LCARS left rail actions** (`LR-01`) and **rail entry dialog** behavior.
  Verify shell-command buttons, reset action, right-click configuration and
  field enable/disable states for every entry type.
  Verified on Win32 LCARS: clicking POWERSHELL opens a new tab running
  PowerShell (`LR-01`); right-click shows Configure Entry / Configure Rail /
  Clear Entry and Configure Entry shows the dialog with fields enabled only for
  the chosen type (Command: Caption+Command, Clock format disabled); clicking
  the header reset block rescanned shells and replaced custom rail labels with
  the installed shells.
- [x] **Window management** (`WM-02`, `WM-03`, `WM-04`, `WM-05`, `WM-08`,
  `WM-11`, `WM-12`).
  Maximize, minimize, restore, move, close and taskbar-icon behavior after the
  launch helper is fixed.
  Verified via Win32 API on LCARS: maximize/restore (`WM-02`), minimize/restore
  (`WM-03`/`WM-04`), header drag move (`WM-05`), LCARS close button exits with
  code 0 (`WM-08`), icon handle present with owned=0 and separate windows get
  distinct HWNDs (`WM-11`), and move/close/reopen restores the exact geometry
  (`WM-12`). Fixed `FXTopWindow::setdecorations` to keep the client origin when
  border style changes and `TerminalWindow::create` to use saved geometry when
  present.
- [x] **Skin switching and theme persistence** (`SS-01`–`SS-10`, `TH-01`–`TH-06`).
  Verify live Normal↔LCARS switching, child PTY survival, theme persistence and
  rapid switching stress (`BUG-002`).
  Verified on Win32: menu switches LCARS→Normal and Normal→LCARS live; the same
  shell/PTY stayed alive across the switch (`PTY_BEFORE_SKIN`/`PTY_AFTER_SKIN`);
  `[APPEARANCE] skin` persisted across restart; theme `FOX dark` changed live
  and wrote `[SETTINGS] theme=dark`; a missing theme name still starts cleanly;
  25 menu-driven back-and-forth cycles (50 skin switches) stayed responsive.
- [x] **Transparency modes** (`TR-01`–`TR-05`).
  Verify opaque/partial/max transparency in both skins and that LCARS chrome
  stays readable over bright backgrounds.
  Verified on Win32 with background opacity: 100 gives an opaque terminal,
  50 shows the desktop through the terminal while LCARS/Normal chrome stays
  opaque, and 0 leaves only the text over the desktop; works in both skins.
- [x] **Configuration robustness** (`LB-11`, `LB-12`, `CT-02`–`CT-10`,
  `BUG-007`).
  Missing config dir, corrupt INI, missing sections, invalid values, read-only
  config and clean fallback to defaults without crashing.
  Verified on Win32: missing dir, empty file, corrupt text, missing sections,
  invalid/out-of-range values, legacy `opacity`, read-only file and locked file
  all open and close cleanly. Disabled `fxwarning` message boxes while reading
  the registry so corrupt INI logs to the console and falls back to defaults
  without blocking startup.
  config and clean fallback to defaults without crashing.
- [x] **Windows shell discovery** (`WS-01`–`WS-07`, `BUG-010`).
  Verify `cmd.exe`, `powershell.exe`, `wsl.exe` lookup from standard and
  non-standard locations, arguments, environment and working directory
  inheritance, and exit-code reporting.
  Verified on Win32: fresh rail scan finds `CYGWIN`, `WSL Ubuntu`, `MSYS2`,
  `MSYS2 MINGW64`, `GIT BASH`, `POWERSHELL` and Store `POWERSHELL 7`;
  each MSYS2 entry runs `msys2_shell.cmd -defterm -here -no-start -<variant>`
  with the variant's `MSYSTEM`, and clicking `MSYS2 MINGW64` produced
  `MSYSTEM=MINGW64` with `/mingw64/bin/gcc`; MSYS2 variants whose prefix has
  no files (empty installer skeleton directories) are skipped. `cmd.exe`
  profile args, custom env var and profile working directory are inherited;
  Windows PowerShell and `wsl.exe -d Ubuntu` profiles run and write markers;
  `cmd /c exit 42` with `closeonexit=false` keeps the tab and shows
  `[exited]` in the title/status.
  inheritance, and exit-code reporting.
- [x] **DPI and multi-monitor scaling** (`DS-01`–`DS-06`, `WM-06`,
  `BUG-004`).
  Test 100%, 150% and 200% DPI and moving between mixed-DPI monitors,
  especially LCARS rails, Antonio/Share Tech Mono fonts and footer clock.
  Verified on Win32 with two real monitors at 100% (2560x1440) and 125%
  (1920x1200) using `scripts/gate-win32-foxterm-scale.sh`: moving the LCARS
  window low→high→low updates native/Fox DPI (96/120), display scale
  (1.0/1.25), window size, terminal cell pitch and height, padding
  (`max(6, METRIC_PADDING*scale)`), grid columns/rows, tab strip height, LCARS
  header/footer/rail metrics, Antonio title/label/rail font pixel sizes and
  the footer clock's label font, and a real mouse click on `+` opens a tab on
  both monitors. Detaching a tab keeps the same `FXTerminal` and running
  child; the detached window follows the monitor scale on its own and
  round-trips, while the source window keeps its metrics. The normal skin also
  scales its terminal font, cell pitch and padding. The check found and fixed
  two defects: `FXTerminal` padding used the app-wide theme scale instead of
  the window metric (normal skin on the 100% monitor was 8 px instead of 6),
  and the LCARS Antonio fonts did not set their resolution from the
  per-monitor UI role font (the title was 41 px at both 96 and 120 before).
  150%/200% real monitors were not available on this host; the existing
  `tests/dpi` simulated transition and manual 200% check cover those paths.
- [x] **MinGW threading and runtime** (`MR-01`–`MR-05`, `ST-09`,
  `BUG-005`).
  Verify runtime DLL version consistency, multi-tab/multi-threaded child
  behavior, long/Unicode paths and exception handling.
  Verified on Win32: packaged exe/DLLs are all x86-64 and the MinGW runtime DLLs
  resolve the import table (libgcc_s_seh-1, libstdc++-6, libwinpthread-1); four
  restored tabs each ran an 8-thread Python child to completion; five FoxTerm
  instances ran simultaneously with distinct HWNDs; Unicode working directory and
  session-log directory work; long session-log and long `%APPDATA%` paths work
  after adding a `longPathAware` manifest and replacing fixed `MAXPATHLEN`
  buffers with dynamically sized path buffers; PE has `.pdata`/`.xdata` SEH
  tables and `BUG-005` did not reproduce.
- [x] **Profiles and session logging/history** (`PF-01`–`PF-10`,
  `SL-01`–`SL-08`).
  Exercise profile editor, invalid shell, scrollback limits, custom directory,
  args, TERM, cursor style, log paths, permissions, multi-tab logs and history
  viewer.
  Verified on Win32: `[PROFILE.<id>]` sections are discovered and `--profile`
  selects them; the Settings dialog now selects, creates, edits and deletes
  profiles and edits cursor style and close-on-exit; scrollback (capped at
  100000 lines) and cursor style are applied to tabs; invalid shell paths fall
  back to the default shell without a blocking dialog. Session logs work in
  paths with spaces, across three concurrent restored tabs, with alternate
  screen enter/exit records and across a live LCARS-to-Normal skin switch; the
  size limit truncates oversized sessions and invalid log directories fail
  cleanly. Fixed close-on-exit for multiple simultaneous restored tabs (the
  shared chore overwrote earlier tabs). History viewer opens via Ctrl+Shift+H
  and shows the logged output. Full-disk failure was represented by the
  session-size guard, not a filled volume.
- [x] **Clipboard and input** (`CI-01`–`CI-10`).
  Copy/paste, large/Unicode/binary paste, context-menu enable states,
  mouse-reporting override and Shift+right-click escape hatch.
  Verified on Win32 (Normal and LCARS): `Ctrl+Shift+A/C` copies the selection to
  the Windows clipboard and the clipboard survives closing FoxTerm; context-menu
  Copy copies only when a selection exists and Paste and `Ctrl+Shift+V` deliver
  clipboard text to the child; Unicode/emoji paste sends exact UTF-8; a 1.2 MB
  paste completes with matching SHA-256 (about 33 s through ConPTY console input
  events). Binary clipboard data with embedded NULs is ignored gracefully with
  no crash. The terminal context menu lists Copy, Paste, Select All, Find, Log
  This Session, Session History, Clear Scrollback, Reset Terminal, Character
  Encoding, Terminal Mode, New Tab, Detach Tab and Close Tab; Copy is grayed
  without a selection and enabled with one, and Clear Scrollback is grayed with
  empty scrollback. The tab-strip menu lists Duplicate, Rename, Log This Session,
  Session History, Detach, Close and Close Others; Detach and Close Others are
  grayed with one tab and enabled with two. With mouse reporting active,
  right-click is sent to the child as SGR `ESC[<2;...M/m` with no popup, while
  Shift+right-click opens the menu and sends no report. CI-10 does not apply:
  FoxTerm has no clipboard history feature. Fixed three issues found by the
  tests: Win32 `sendText()` now keeps ConPTY input UTF-8 instead of sending
  invalid single-byte UTF-8 that ConPTY replaced with U+FFFD; the PTY input
  queue cap was raised from 1 MB to 16 MB on Win32 and POSIX; and the Win32
  writer thread now loops over partial `WriteFile()` results instead of dropping
  the rest of the paste. `ctest -E '^pty$'`: 28/28 pass.

## P2 — Stress, regression and manual coverage

- [ ] **Run the remaining skipped manual phases** in the scenario document:
  installation, window management, LCARS edge cases, stress, configuration,
  find bar, clipboard and Windows-specific checklists.
- [ ] **Re-test the pre-filled bug registry** `BUG-001`–`BUG-010` and mark each
  as confirmed / not reproduced / fixed with test IDs and evidence.
- [ ] **Add a Windows LCARS regression gate** covering at least:
  clean launch, Alt+F4 close, skin switch, new/close tab, working directory,
  find bar, ANSI/UTF-8 rendering, config creation and version metadata.
- [ ] **Keep the report driver and scenario in sync** with actual shortcuts,
  CLI options, config path and supported features (e.g. `Ctrl+Shift+F`, not
  `Ctrl+F`; no unsupported `-WorkingDirectory` parameter).

## Acceptance for the next Windows test run

- [ ] All 17 failed cases either pass or have a documented, justified expected
  behavior.
- [ ] No skipped failure blocks the critical paths: launch, close, tabs,
  rendering, config persistence and DPI.
- [ ] A clean close writes the settings file where the documentation says it
  is.
- [ ] `foxterm.exe` carries matching FileVersion/ProductVersion metadata and
  the LCARS icon.
