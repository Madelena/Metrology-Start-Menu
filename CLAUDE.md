# Metrology Start Menu

A Windhawk mod (`metrology-start-menu.wh.cpp`, one file) that hides the
Windows 11 Start menu's content and builds a Windows 10 style Start in its
place, inside `StartMenuExperienceHost.exe`: a left rail, an All apps list,
tile groups in columns with four tile sizes, drag and drop, live tiles fed by
the Windows notification database, and RSS tiles. The original design is in
`_docs/plan.md`; its status note says which parts were superseded.
`_docs/architecture.md` describes how the code is built today: threads, the
UI tree, rendering, layout, drag and drop, and live tiles.
`_docs/glossary.md` names the parts of the UI and the actions on them: use
those names in issues, comments and conversation. Open work is tracked as
GitHub issues.

The comment conventions in the user's global CLAUDE.md apply to every file
here, including the PowerShell scripts.

## Build, deploy, verify

```powershell
.\scripts\deploy.ps1 -BuildOnly   # compile only, prints warnings and errors
.\scripts\deploy.ps1              # compile and install, no admin prompt
.\scripts\test.ps1                # unit tests and goldens, no deploy needed
.\scripts\test.ps1 -Update        # rewrite the goldens from today's output
.\scripts\smoke.ps1               # after a deploy: is it loaded, and clean?
```

VS Code has the same as tasks: Build mod, Deploy mod (default build task),
Run tests, Tail mod log.

- `test.ps1` builds `tests\run.cpp`, the whole mod as a console exe with the
  Windhawk API stubbed, and tests its pure logic: parsers, tile placement,
  URL normalizers, layout JSON. The tests pin today's behavior; a known
  defect is asserted as it is under a `TODO:` naming its issue, for the fix
  to flip. `tests\fixtures` is synthetic: never copy a real layout.json in.
- `smoke.ps1` backs up layout.json beside it, ends SearchHost, then checks
  the module, version, log, Start's process id and crash events since
  `-Since`, 2 minutes ago by default. The UI has no tests:
  `_docs/test-checklist.md` is the manual pass.
- Builds go to `%TEMP%\windhawk-mod-build\<hash of the mod file's path>`, a
  folder per checkout, so worktrees can build at once.
- The test exe runs in seconds, but piping `test.ps1` through `Select-Object`
  in Claude Code's PowerShell tool once took over 10 minutes. From Bash, run
  `powershell -NoProfile -File scripts/test.ps1`. To run the exe yourself,
  pass `--fixtures tests\fixtures`: without it, every golden test fails.
- Edit the mod file with Python exact replacements (`encoding='utf-8',
  newline=''`, assert one match). PowerShell's `Get-Content`/`Set-Content`
  mangled its glyph literals, and the file's line endings are LF. A write
  while a build has the file open fails; wait for the build.
- Merging two branches nearly always conflicts on the `@version` line only:
  take the higher version, then bump it.
- The mod is in the Windhawk catalog's review (ramensoftware/windhawk-mods
  #9244, #120), whose PR validation refuses or flags: a missing or
  mismatched `@github`, any line containing `InternalWh` (call `Wh_Log` and
  friends only), a symbol hook array whose module is not named by a comment
  above it, and `WH_HOOK_SYMBOLS_OPTIONS` or `noUndecoratedSymbols`: name
  symbols by their undecorated form, without `__ptr64`. Its
  `/ready-for-reviewer` needs an `/ai-review` of the current head.

- Deploy needs the `MetrologyStartMenu-Deploy` scheduled task, created once by
  `scripts\setup-dev-deploy.ps1` (one admin prompt). It runs a copy of
  `scripts\install.ps1` kept in admin-only `C:\ProgramData\MetrologyStartMenu`.
  **After editing `install.ps1`, rerun the setup script**, or the task keeps
  running the old copy.
- `install.ps1` pins the mod id, `Include` and `Architecture` instead of
  reading them from the staged source, because the staging folder is
  user-writable. Changing `@include` in the mod header therefore does nothing
  until `install.ps1` changes too. Keep it that way: it is what stops a deploy
  from injecting into elevated processes.
- Installing restarts Windhawk, which restarts Start. The mod re-injects every
  2s, so Start shows the mod within a few seconds. Windhawk does not inject
  into a running SearchHost, so end `SearchHost.exe` after a deploy; Windows
  restarts it.
- Verify after a deploy:
  - `(Get-ItemProperty HKLM:\SOFTWARE\Windhawk\Engine\Mods\metrology-start-menu).Version`
  - `(Get-Process StartMenuExperienceHost).Modules | ? ModuleName -like 'metrology*'`
  - The mod log, `start.log` in
    `C:\ProgramData\Windhawk\Engine\ModsWritable\mod-storage\metrology-start-menu\<your SID>\`
    (the Tail mod log task follows it). It is written only while the
    Troubleshooting > Write a log file setting is on, which stays on across
    deploys; turn it on once on a dev machine. Wh_Log output is lost unless
    Windhawk's log viewer is open, hence the file. It moves to `.log.old`
    once it passes 4MB (`RotateLog`).
- The user's layout and caches are in the data folder,
  `C:\ProgramData\Windhawk\Engine\ModsWritable\mod-storage\metrology-start-menu\<SID>\data`
  (`LayoutPath`), beside the logs. Versions before 1.0.4 used
  `%LOCALAPPDATA%\MetrologyStartMenu`, which `MoveOldData` moves from once.
- Mod settings are in the `==WindhawkModSettings==` block and stored under
  the mod's registry key in `Settings`, which `install.ps1` never touches, so
  they survive a redeploy. A deploy writes no defaults either, and Windhawk
  stores only values changed on the settings page, so `LoadSettings` must
  give every missing value its default. A missing value reads 0 or "", so
  an on-by-default switch is a string with `$options`, not a boolean, which
  could not tell missing from off. Windhawk here is
  1.7.3, so 2.0-only annotations such as `$min` go behind `#! ` markers.
- The settings are in sections, Windhawk's nested settings: `liveTiles`,
  `dimensions`, `position`, `fullScreenMode` and `troubleshooting`, each value stored as
  `section.key`, such as `liveTiles.flipSeconds`. Values set before the
  sections existed are stored under the bare key. `LoadSettings` reads the
  bare keys straight from the registry (`StoredSetting`) until any nested
  name is stored (`SectionedSettingsStored`, `PickSettingName`), then reads
  only nested names, so after its first save the settings page alone
  decides: the page may store only values changed from their defaults, and
  a bare key read per value would then keep beating a default picked there.
  The full screen section is not `fullScreen`, which is still stored as an
  old string value.

## Settings that Start also changes

A mod cannot write its own Windhawk settings, so a setting that Start's own
UI also changes would disagree with it. Each such setting therefore has one
home: what Start sets lives only in layout.json, never also on the Windhawk
settings page. The group column count, theme, tile style, background,
background picture, icon style, full screen mode, live tile animation and
tiles per group left the settings page for this reason (#103); give a new
one the same treatment. A layout.json missing any of them takes the old
Windhawk value once (`MigrateSettings`), read straight from Windhawk's
registry storage (`ReadOldSettings`). Tiles per group is layout.json's
`cells`, which always held the old setting's value, so only a layout saved
before `cells` existed takes it.

Windows' own All apps option (`ShowAllAppsSection`) is not followed: the
hamburger button's choice lives only in layout.json's `allApps`. The mod
used to read and write Windows' value, which the windhawk-mods review
refused, as the write outlived the mod (#134).

## Design rules

- **Tile arrangement:** follows Windows 10. The rules live in `ArrangeTiles`'
  header; change them there, not in its callers.
- **UI text** follows the Microsoft Writing Style Guide and its Windows app
  writing style: setting names and descriptions, dialogs, menus, errors
  and the readme. In practice:
  - A description is one short line, as Windows Settings' are: a fragment,
    verb-first where it fits, with no period ("Blur what's behind Fluent
    tiles"). How a setting works belongs in the glossary, not under it.
    A Windhawk setting's ends in its default ("Default: 6"), since that
    page shows none.
  - Periods end full sentences only: errors, and the prose of the welcome
    and Reset screens. Labels, buttons and empty states ("No item
    matches") take none.
  - Sentence case for titles, labels and buttons; "..." on a command that
    opens a dialog.
  - No possessive product names: "the Windows notification database", not
    "Windows' notification database".
  - Contractions: "Couldn't read the file.", "don't".
  - "Select", not "click", where touch also works; "Enter" for text boxes.
  - Speak to "you", never "my".
  - Errors say what to do: "Enter a web page URL that starts with http://
    or https://."
  - "URL", not "address" or "http(s)"; US spelling; "notification", not
    "toast".
  - Text copied from Windows on purpose stays as Windows words it: "Type
    here to search", the power and account menus, Uninstall's warning.

  When a string changes, change the glossary, test checklist and comments
  that quote it.

## Facts about Start that the code depends on

Found by experiment on Windows 11 build 26300. Recheck them after a Windows
update breaks something.

- **Start is not sandboxed.** `StartMenuExperienceHost` is not an AppContainer
  process. It reads `%LOCALAPPDATA%\Microsoft\Windows\Notifications\wpndatabase.db`
  (through Windows' own `winsqlite3.dll`) and reaches the network directly, so
  no helper process is needed. The plan's explorer.exe provider was dropped
  for this reason.
- **Anchor:** `Window::Current().Content()` is `StartMenu.StartBlendedFlexFrame`,
  and the mod uses its `Grid#FrameRoot`. FrameRoot's children are
  `Grid#AnimationRoot` and `Button#CloseStartAccessibleButton`. The mod
  collapses them and appends `Win10StartTilesRoot`. Start has no XAML
  backdrop layer of its own to reuse.
- **Thread access:** the UI thread is reached with a one-shot `WH_CALLWNDPROC`
  hook on Start's `Windows.UI.Core.CoreWindow` (the Start Menu Groups mod's
  pattern).
- **Start settings:** Settings > Personalization > Start is taken to write
  `HKCU\Software\Microsoft\Windows\CurrentVersion\Start`: `VisiblePlaces`
  (16-byte folder GUIDs in display order, listed in `kStartPlaces`),
  `ShowRecentList`, `ShowFrequentList`, `ShowAllAppsSection` and
  `HideUserInformation`; Most used also needs `Start_TrackProgs` in
  `Explorer\Advanced`. The folders, account picture, All apps and both
  lists work end to end, but which toggle writes which value was inferred,
  never watched. Start writes `SearchBoxOffsetX/Y` and other values to the same
  key, so a change notification alone means nothing. The account picture
  files are listed under
  `HKLM\SOFTWARE\Microsoft\Windows\CurrentVersion\AccountPicture\Users\<SID>`.
  The mod ignores Start policies on purpose.
- **Recent items setting:** Jump Lists follow `Start_TrackDocs` in
  `Explorer\Advanced` and the `NoRecentDocsHistory` policy (`TrackDocsOn`),
  but this build's toggle is worded "Show recent items in Jump Lists and
  File Explorer" and may write another value, so turning it off may change
  nothing in the mod's Jump Lists; unverified until the `[trackdocs]` log
  lines, which name every value in those keys that changes, find it (#99).
- **Jump List logos:** packaged apps such as Phone Link give a Jump List
  entry no icon but an `ms-appx://` logo in
  `PKEY_AppUserModel_DestListLogoUri` (`{9F4C2855-...}`, 29), resolved in
  the package's folder (`ReadJumpLogo`, `PackageDirs`) and decoded with WIC
  at twice the slot's pixels (`DecodeImageFile`), or it shows blurred.
- **Taskbar pinning:** `TaskbarPinnableSurface`, in-process in
  `windows.internal.shell.broker.dll`, comes from its factory's `GetCurrent`
  (activating it answers E_NOTIMPL) and pins only packaged `Family!App` ids;
  a desktop id gets E_INVALIDARG. Desktop apps go to the helper it calls,
  `TaskbarPinHelper::SetTaskbarPin`, resolved by symbol, with an AppsFolder
  item that must be made on an STA: AppsFolder answers E_NOINTERFACE on
  the taskbar thread's MTA.
- **Power menu:** Windows' own power menu was never reached from the mod
  (#97); `FindStartFlyout` and `SurveyStartTree` log what Start's tree holds.
  The mod's own menu reads Sleep and Hibernate from
  `HKLM\SOFTWARE\Microsoft\Windows\CurrentVersion\Explorer\FlyoutMenuSettings`
  and `GetPwrCapabilities`, and an update waiting from
  `HKLM\SOFTWARE\Microsoft\WindowsUpdate\Orchestrator\ShutdownFlyoutOptions`
  (nonzero, inferred, 0 seen with none waiting) or WindowsUpdate's
  `RebootRequired` key; its Update and choices call `InitiateShutdownW`
  with `SHUTDOWN_INSTALL_UPDATES`.
- **Pinned list:** Windows 11's Pinned list is in `start2.bin` in Start's
  package `LocalState`, encrypted: a 16-byte GUID, 16 more bytes, a FILETIME
  and the length of the high-entropy rest. `Export-StartLayout` reads it
  through a COM class in `StartTileData.dll`,
  `{75AB852C-0441-46D4-A205-EF0A33F98255}`, whose IUnknown interface
  `{0BAC4102-61E9-48A5-93DD-D295ABA65369}` has `ExportStartLayout(LPCWSTR)`
  first; its desktop id variant answers E_NOTIMPL. The file is
  `{"pinnedList":[...]}` of `packagedAppId`, `desktopAppId` and
  `desktopAppLink` (a `.lnk` path with environment variables), flat, with
  no folders. The welcome screen uses it, Export-StartLayout in PowerShell
  if the class fails in Start. Whether Start's own tree holds the folders is
  unknown; `SurveyStartItems` logs its item lists.
- **Windows 10 tile grid:** Windows 10's Start, which ExplorerPatcher runs on
  Windows 11, keeps its tiles in the `Data` value of
  `HKCU\...\CloudStore\Store\Cache\DefaultAccount\$de${<GUID>}$start.tilegrid$windows.data.curatedtilecollection.tilecollection\Current`
  (`ReadTileGridBlob` finds the GUID's folder by its suffix):
  a 4-byte version, a FILETIME, 4 zero bytes, `43 42 01 00` ("CB" 1) and
  Bond Compact Binary v1. Field 0 holds the cells across a group (20) and
  the groups' keys (141); field 10 maps tile keys to tiles, whose id is 10 (`P~` and an
  AUMID, or `W~` and a desktop AppsFolder id), cell 20 (`{0: column,
  1: row}`) and size 30 (`{0: width, 1: height}` in cells); field 20 maps
  group keys to groups, with name 10, place 30 (`{0: group column, 1: first
  cell row}`) and tile keys 61. Bond leaves out fields that are 0. Decoded
  from one machine's grid, which had no tile folder, so a folder's shape is
  unknown: `ParseTileGrid` logs tile fields it does not know under
  `[import]`.
- **Settings links:** `ms-settings:appsfeatures-app?<family name>` opens
  Installed apps and ignores the app, even with Settings closed, and no
  other link reaches an app's Advanced options, so the menus have no App
  settings item. Windows 11's own Start has none either.
- **Search:** typing in Start opens Windows' search, a CoreWindow titled
  "Search" in `SearchHost.exe`, an AppContainer process; at 150% it is
  858x890 DIPs, centered on the work area's bottom. `EnumWindows` skips
  other processes' CoreWindows, so they are found with `FindWindowExW`.
  Start publishes its rect as properties of its CoreWindow
  (`PublishStartRect`), and the mod in SearchHost fits Search to it
  (`FitSearch`): centered across Start at its own size, with its panel's
  bottom on Start's. Search's page lays `RootGrid` out at a fixed size that
  no property of the grid changes, so Search is not resized to Start.
  SearchHost's log is `search.log` in a `search` folder beside Start's
  `start.log`, the only folder there that AppContainers may open. Windhawk loads
  into a SearchHost started after the mod's `Include` gained it.
- **Steam:** `HKCU\Software\Valve\Steam\SteamPath` (forward slashes) is
  Steam's folder; `steamapps\libraryfolders.vdf` lists the libraries, and
  each installed app has a `steamapps\appmanifest_<appid>.acf` there, tools
  included (`kSteamTools`). A game's Start menu shortcut, when Steam made
  one, has the AppsFolder id `steam://rungameid/<appid>`, the mod's tile id.
  Art is in `appcache\librarycache\<appid>\`, partly in hashed subfolders,
  and on `shared.akamai.steamstatic.com/store_item_assets/steam/apps/<appid>/`.
  Play stats are under `UserLocalConfigStore > Software > Valve > Steam >
  apps` in `userdata\<account id>\config\localconfig.vdf`, which also
  holds the friends list, so only that subtree is parsed. The shortcut id
  and the art and stats were read from cached data, with no game installed.
- **Notification database:** the types are `badge`, `tile`, `toast` and
  `toastCondensed`, and `toastCondensed` payloads are empty. Apps keep their
  last 20 toasts. `ExpiryTime` 0 means never expires. Join `HandlerId` to
  `NotificationHandler.RecordId` to get the AUMID.

## XAML traps already hit

- **AcrylicBrush:** a `HostBackdrop` AcrylicBrush turns solid whenever Start
  loses focus, which happens on every launch and every drag. The backdrop is
  therefore a composition visual with a tint layer over it (`BuildBackdrop`).
  A `CreateHostBackdropBrush` there showed nothing of the desktop behind
  Start, only the tint. Acrylic is now a `CreateBackdropBrush` blurred and
  saturated by composition effects (`BackdropEffectBrush`), but that recipe
  is unverified in Start, and Tile blur (`AddTileBlur`) shares it. If it
  shows black or only the tint, try the host backdrop brush again after
  `DwmSetWindowAttribute` sets `DWMWA_USE_HOSTBACKDROPBRUSH` (17) on the
  CoreWindow, logging its HRESULT.
- **PlaneProjection:** XAML hit-tests through a PlaneProjection, so tilting a
  pressed tile with one starts phantom drags. The tilt sets the composition
  visual's `TransformMatrix` instead (`AddTilt`).
- **Handoff visuals and XAML transitions:** an element with an
  `OpacityTransition` (or another of UIElement's own animated properties)
  refuses `GetElementVisual`, so a composition animation on it fails
  silently. The jump grid zoom therefore uses `Scale` and `Opacity` with
  their transitions (`ZoomJumpGrid`).
- **Matrix helpers:** the MinGW `Foundation.Numerics` headers declare
  `make_float4x4_rotation_x/y` and `make_float4x4_scale` but do not define
  them, so linking fails. Build those matrices by hand.
- **Window::Activated:** it also fires on clicks inside Start, so
  `DetectOpening` counts an activation as an opening only when it is the first
  since Start's CoreWindow was cloaked or its Window reported
  `VisibilityChanged(false)`. Until either hide signal has fired once, more
  than 1s out of focus counts instead. Within 1s of `CloseStart` or its late
  check asking for a close, only an activation after a newer hide signal, with
  Start uncloaked and visible again, counts (#31).
- **Rail menus:** the click that opens a flyout also re-activates Start,
  which light-dismisses it, so it showed only on a double click.
  `TrackRailMenu` refuses a close within 500ms of opening.
- **Focus on activation:** a click that re-activates Start focuses the
  first tab stop, which turned the first group name into a text box. Group
  names are tab stops only once clicked, and `g_focusSink`, an invisible
  first tab stop, takes focus back (`ParkFocus`).
- **Popups:** Flyouts and other popups are clipped at Start's frame edge, so
  UI is drawn in the mod's own tree instead, like the dialog (`ShowDialog`).
- **Touch drag:** a held finger always lost its pointer capture before
  moving, even with `CancelDirectManipulations` and every ScrollViewer's
  panning disabled. `EnableDrag` turns `CanDrag` on for a finger only and
  adopts XAML's own drag in `DragStarting`; mouse and pen keep
  `StartDragAsync`, since XAML's drag starts on so small a move that clicks
  dragged (#2).
- **Rebuilding during a drag:** rebuilding tiles mid-drag destroys the drag
  source, and the drag never ends. `Commit` defers `RenderTiles` until
  `FinishDrag`.
- **Overrides outranked:** after a deploy Start was cropped top and bottom
  to about 890 DIPs: FrameRoot's effective MaxHeight was Windows' though
  the mod's local value was infinity, so something with animation
  precedence, an animation or a visual state setter, held it, and the
  property-changed callback saw the local value still the mod's and
  ignored it. `CheckOverrides` compares effective values after every
  placement, removes matching setters and animations from Windows' visual
  states and pins the rest with the mod's own animation (`PinOverrides`);
  `FitHeight` never lets Start outgrow FrameRoot. It was the
  `StartSizes` group's `LargeStart*` states, setting MaxHeight 890; the
  `StartHeightReflow` group's `FullHeight` also sets Margin and Padding.
- **Unloading:** XAML releases a removed tree's event handlers on a later
  tick, as late as Start's next opening, and each release calls into the DLL
  that made them. Unmapping the DLL with them attached crashed Start on every
  deploy, so the DLL used to be pinned. Now every handler goes through `ON`,
  which records it for `RevokeHandlers`; dispatcher calls go through `Post`,
  async operations through `TrackOp`, routed handlers (`AddHandler`)
  through `TrackRouted`, and one-off threads through `RunDetached`, which
  `Wh_ModUninit` joins (`JoinDetached`). A handler attached any other way
  is a crash on unload, as 1.0.5's unrevoked `AddHandler` handlers were.
  `Wh_ModUninit` waits for all of it (`WaitInFlight`), and nothing pins the
  DLL (#129). Code that can still run after `Wh_ModUninit` must check
  `g_unloading`.
- **Weak references to event sources:** `winrt::make_weak` of a source that
  is not a `DependencyObject` crashed Start inside `from_com_ref` instead of
  throwing, so `TrackHandler` holds such sources strongly.
- **Weak references:** XAML drops the WinRT wrapper of an element with no
  event handlers of its own, so a `winrt::make_weak` of it, such as a
  label or a TextBlock, resolves to null and the update silently does
  nothing. Hold such elements strongly, or reach them through the event's
  sender (a dropdown finds its label through the clicked button).
- **Compile errors that were missing headers or libraries:**

  | Error | Fix |
  | --- | --- |
  | "deduced return type" on `begin` | include `winrt/Windows.Foundation.Collections.h` |
  | "deduced return type" on `Position` | include `winrt/Windows.UI.Input.h` |
  | "deduced return type" on `Toggle` | include `winrt/Windows.UI.Xaml.Automation.Provider.h` |
  | undefined `FOLDERID_*` | link `-luuid` |

## Known gaps

- Package images are matched against files on disk only. Names that exist
  only in `resources.pri` are not resolved, and `lang-` qualified variants are
  not matched to the display language.
- Recently added and Most used approximate Windows' own data: install time
  is the package's `%LOCALAPPDATA%\Packages` folder's or the Start menu
  shortcut's creation, and launch counts come from UserAssist. Start
  policies are ignored.
- Steam tiles have no Playing now or Updating face, no player count and no
  achievements, though Steam keeps the signed-in user's achievements in
  `userdata\<account id>\config\librarycache\<appid>.json`. Their news
  is Steam's English feed. Tools are told from games by a fixed list of
  appids and the word Redistributable, not by Steam's own app type.
- The Wallpaper background ignores a picture's EXIF orientation, and
  Windows Spotlight on the desktop was never tried: `IDesktopWallpaper`
  may give no file for it, which shows as the solid background color.
- Values set on the Windhawk settings page before it had sections still
  apply, but the page shows their defaults. Its first save, of any change,
  makes every value the page's own, so the others fall back to the defaults
  it showed: re-enter them before that save.
