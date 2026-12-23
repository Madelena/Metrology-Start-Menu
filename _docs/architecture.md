# Architecture

How `metrology-start-menu.wh.cpp` is put together: its threads, the UI tree
it builds, and how layout and live data move through it. It names functions,
not line numbers, so search the source for them. The reasons behind
individual decisions are in the comments next to the code, and the Windows
facts and XAML traps are in [CLAUDE.md](../CLAUDE.md). UI terms follow
[glossary.md](glossary.md).


## At a glance

- **One file, two processes.** Windhawk loads the DLL into
  `StartMenuExperienceHost.exe` and `SearchHost.exe`. In SearchHost,
  `Wh_ModInit` only starts `RunSearchThread`, which keeps Windows' search
  panel beside Start. Everything else runs in Start. The two sides talk
  through window properties on Start's CoreWindow; there is no helper
  process.
- **One UI thread, several workers.** Start's own UI thread does everything
  that touches XAML. Slow work runs on threads the mod owns.
- **One anchor.** The mod collapses Start's children of `Grid#FrameRoot`
  and appends its own root `Grid`. It also overrides some of FrameRoot's
  own properties to place Start, and leaves Windows' `AnimationRoot` up for
  the mobile device panel. `Remove` puts all of it back.
- **Rebuild, don't bind.** There is no data binding or view model. The UI is
  rebuilt from plain C++ structs whenever they change.

The source runs in this order, each part under its own banner:

| Sections | Hold |
| --- | --- |
| Constants and state, Tile placement | Structs, globals, `ArrangeTiles` |
| Logging and persistence | The log, `layout.json`, migrating old settings |
| Apps and actions, Taskbar pins, Package images | Enumerating, launching, shell verbs, taskbar pins |
| Steam games, App list refresh, Start settings | Worker-side app data |
| Jump lists, Recently added and most used | Jump Lists, the list's two sections |
| ICS calendars, Live data, Now playing, Galleries and notes | Worker-side live tile data |
| XAML helpers, Reveal | Icons, glass, shadows, tilt, drag plumbing, pointer lights |
| Left rail, App menus, All apps list | The rail, the menus, the list and its slide |
| Live tile faces, Website tiles, Tiles | Faces and flips, site reads, tiles, groups, drops |
| Dialog, Settings rows, Customize dialogs | The dialog layer and settings pages |
| Composition effects, Theme and motion | Backdrop, theme, frame |
| Open detection, Placement, Resize grips, Mobile device panel, Start button | Where Start sits and when it opens |
| Injection, Start UI thread access, Settings | Building and removing the UI |
| Windows search, Windhawk entry points | SearchHost's side, `RunWorker`, `Wh_ModInit` |



## Threads and data flow

```mermaid
flowchart LR
  subgraph W["Worker (STA)"]
    EA["EnumerateApps, RefreshApps"]
    PL["PollLiveData"]
    TK["every 2s: Inject"]
  end
  FT["Files thread"]
  JT["Jump thread"]
  MT["Media thread"]
  subgraph U["Start's UI thread"]
    AP["ApplyPending..."]
    R["RenderAppList, RenderTiles"]
  end
  EA -- "g_pendingApps" --> AP
  PL -- "g_pendingLive" --> AP
  MT -- "g_pendingMedia" --> AP
  JT -- "g_jumpCache" --> AP
  FT -- "g_pendingFiles" --> AP
  TK -- "WH_CALLWNDPROC hook" --> AP
  AP --> R
  R -- "g_feedUrls, g_tileApps" --> PL
  R -- "g_fileSources" --> FT
  R -- "g_thumbIds" --> JT
```

**The worker** (`RunWorker`) enumerates apps once, then loops until
`g_unloading`, waking every 2s or on `g_workerWake`, the app watchers or
the Start settings keys. Each turn it may:

1. Re-enumerate apps once a burst of changes is quiet (`RefreshApps`).
2. Read and publish changed Start settings (`PublishStartSettings`).
3. On the 2s pass, run `PollLiveData`, then find Start's CoreWindow
   (`FindStartWindow`) and run `Inject` on its thread through a one-shot
   `WH_CALLWNDPROC` hook (`RunFromWindowThread`), waiting for it.
4. Pick the Recently added and Most used apps again (`PickAppSections`).

**`Inject` is the heartbeat.** It is safe to call repeatedly. Every call
first drains what other threads published: `ApplyPendingStart`,
`ApplyPendingApps`, `ApplyPendingSections`, `ApplyPendingLive`,
`ApplyPendingJump`, `ApplyPendingFiles`. Only then does it look for
FrameRoot and build the UI if the mod's root is not there. So:

- New data reaches the screen within 2s, or at once from a thread that hops
  onto the UI thread itself.
- If Start rebuilds its frame, the next pass injects again, first dropping
  the timers, handlers and hooks of the old injection (`DropInjection`), and
  removing a root of the mod's name that is not its own.
- During a drag, each applier leaves its redraw to `FinishDrag`.

**The other threads**, started by `Wh_ModInit` and joined by
`Wh_ModUninit`:

| Thread | Runs | Does | Reaches the UI by |
| --- | --- | --- | --- |
| Files (STA) | `RunFilesThread` | Galleries and notes | `RunFromWindowThread(ApplyPendingFiles)` |
| Jump (STA) | `RunJumpThread` | Jump Lists and their icons, Recent files thumbnails, opening and pinning entries, opening Jump List tiles | `g_jumpCache`, the dispatcher |
| Media (MTA) | `WatchMedia` | Media sessions, every second | `g_pendingMedia` |
| Taskbar (MTA) | `RunTaskbarThread` | Taskbar pin states, pinning | `g_taskbarStates` |
| Button (MTA) | `RunButtonThread` | Start buttons, through UI Automation | `RunFromWindowThread(ApplyPlacement)` |
| One job each | `RunInBackground`, `FetchBigIcons` | Website reads, glass icons, a picture file, big icons | the dispatcher |

**Values that cross threads.** Everything else is UI thread only.

| Value | Direction | Lock | Carries |
| --- | --- | --- | --- |
| `g_pendingApps` | worker to UI | `g_pendingMutex` | Apps with raw BGRA icon pixels |
| `g_pendingLive` | worker to UI | `g_liveMutex` | A `LiveSnapshot`, when its signature changed |
| `g_pendingMedia` | media to UI | `g_liveMutex` | The track each app tile shows |
| `g_feedUrls`, `g_tileApps` | UI to worker | `g_liveMutex` | Feeds and app tiles on the layout |
| `g_pendingStart`, `g_pendingSections` | worker to UI | `g_startMutex` | Start settings, the sections' pick |
| `g_fileSources`, `g_pendingFiles` | UI to files, back | `g_filesMutex` | Sources to read, what was read |
| `g_jumpQueue`, `g_jumpCache`, `g_thumbIds` | both ways | `g_jumpMutex` | Read requests and Jump Lists |
| `g_taskbarQueue`, `g_taskbarStates` | both ways | `g_taskbarMutex` | Pin tasks and states |
| `g_settings` | any | atomics | Windhawk settings (`LoadSettings`, nested names with a flat-name fallback) |

The pending slots hold a `shared_ptr` that the UI thread swaps out, so no
thread waits on the UI. Pixels cross as bytes in an `AppEntry` or
`JumpThumb`, since only the UI thread can make XAML objects. Events raised
elsewhere hop on through `g_dispatcher`.

**Unloading.** `Wh_ModUninit` sets `g_unloading`, joins every thread, then
runs `Remove` on the UI thread. `Remove` takes out the root, restores
Start's children and overridden properties, stops the timers, detaches tile
callbacks (`DetachTileCallbacks`) and drops the event handlers. When
`RunFromWindowThread` cannot reach the UI thread, the flip timer's first
tick after `Wh_ModUninit` returns runs `Remove` instead (`FinishUnload`),
leaving Start's children hidden and placed if a newer copy of the mod has
injected by then. Until then the timer does nothing, and `Inject` returns at
once, so a worker pass begun before the unload cannot rebuild the UI. The DLL stays
pinned; see CLAUDE.md, "Unloading".



## Injection

`FindFrameRoot` walks Start's visual tree breadth first, from
`Window::Current().Content()`, at most 64 elements deep. If FrameRoot is
missing, `Inject` returns and Start stays as Windows drew it. When it is
found, `Inject`:

1. Records each FrameRoot child and its visibility in `g_hidden` and
   collapses it, except an `AnimationRoot` holding the mobile device panel
   (`FindCompanion`).
2. Loads `layout.json`.
3. Builds `g_root`, named `Win10StartTilesRoot`, appends it, and places
   Start (`ApplyPlacement`). A dialog that was open is drawn again.
4. Starts the 1s flip timer, and subscribes to theme changes,
   `Window::Activated` and `Window::SizeChanged`.

If any step from 1 on throws, `AbandonInjection` runs `Remove`, so Windows'
Start shows again and the next pass builds from nothing. After three
failures in a row `Inject` stops building until the mod reloads.
`g_hidden` holds only visibilities Windows set: `RestoreHidden` puts them
back before `Inject` records them again.

**Opening and closing.** The `Activated` handler asks `DetectOpening`
whether Start just opened (see CLAUDE.md, "Window::Activated"), and if so
asks for fresh apps, Jump Lists, taskbar states and files, settles the
flips (`SettleFlips`) and refits Start. Actions close Start with
`CloseStart`, which presses the Windows key for the user.

**Open animation.** With Fade and zoom, `MarkHidden` puts full screen back
on its tiles and poses Start at the animation's start values as it hides
(`PrimeOpenAnimation`), and an opening plays it (`PlayOpenAnimation`):
composition `Opacity` on `g_root`'s visual and `Scale` on the tile area's
and, while it is shown, the All apps list's (`ZoomingParts`), centered
again after the opening's refits (`CenterOpening`). Any other
activation of a shown Start, or `ArmOpenRest` 1s after it shows, rests the
visuals, so a missed opening never leaves Start invisible.
`LogOpenMotion` traces the first two openings under `[openanim]`, to find
which layer plays Windows' slide up.



## UI tree

```
Grid Win10StartTilesRoot                                    Inject
├─ blur host and tint layer, all columns                   BuildBackdrop
├─ column 0, 48px: left rail                                BuildRail
├─ column 1, 0 to 280px: clipped Canvas                     BuildAppColumn
│  └─ search box, ScrollViewer > g_appList, jump grid       RenderAppList
├─ column 2, or 1 and 2 in full screen: tile area           BuildTileArea
│  └─ horizontal StackPanel g_tileColumns                   RenderTiles
│     └─ group column, one per column shown
│        ├─ group: insert bar, header, Canvas, gap strip    BuildGroup
│        │  └─ tile Grid at its cell                        BuildTile
│        │     ├─ shadow, Fluent only                       AddElevation
│        │     ├─ clipped host: static or live faces        AttachLiveFaces
│        │     └─ badge                                     SetBadge
│        └─ new group zone                                  BuildNewGroupZone
├─ frame stroke, Fluent only                                RoundFrame
├─ resize grips                                             BuildGrips
└─ dialog layer, all columns                                BuildDialogHost
```

- **Width** is computed, not measured. `SetListWidth` adds the rail, the
  list's column, `TileAreaLeft`, each group column shown and
  `TileAreaRight`; full screen mode uses the work area's width.
  `FitStart` sets it on every render.
- **Height** comes from `FitHeight`: the layout's, clamped to the monitor
  without saving the clamp.
- **All apps slide.** The list sits in a Canvas, so narrowing its column
  moves it rather than squashing it. `SlideAllApps` steps `SetListWidth`
  on `CompositionTarget::Rendering` (`StepSlide`).
- **Page slide.** In full screen mode the tile area spans columns 1 and 2
  (`EndSlide`), so it covers the same area as the All apps view. While
  `SlidePages` runs, `EndSlide` keeps both laid out, and composition
  `Translation` animations on `g_tileColumns` and `g_appColumn` move them,
  clipped by the tile area's ScrollViewer and the list's Canvas; the page
  leaving is not hit-testable. A timer then rests both (`EndPageSlide`),
  as does `MarkHidden` when a slide or the All apps view is left over.
  `EstimatePageProgress` finds where a reversed
  slide starts.
- **Jump grid zoom.** `ShowJumpOverlay` animates composition `Scale` on
  `g_appScroll` and `Scale` and `Opacity` on `g_jumpOverlay`
  (`ZoomJumpGrid`), each from its value now, so a reversal is smooth; the
  list's 5% fade stays its XAML `OpacityTransition`. A closing grid stops
  taking clicks at once and collapses on a timer. Escape closes it from
  anywhere in `g_root` (`WatchJumpEscape`, handled events too), and
  opening it parks focus on `g_focusSink` when nothing has focus, since a
  letter header takes none.
- **Animation effects.** `AnimationsOn` reads Windows' setting for the open
  animation, the page slide and the jump grid's zoom.
- **Folded columns.** `CountShownColumns` cuts `g_layout.columns` to what
  fits (`FitColumns`), and `StackColumns` stacks the rest at the end of the
  last column shown.

If the composition backdrop fails, `g_tintLayer` stays null and
`ApplyTheme` paints `g_root` with an XAML `AcrylicBrush`, or the background
picture (`ShowFallbackPicture`).



## Rendering

Two functions draw everything that changes:

- `RenderTiles` syncs the grid to the settings and Tiles per group
  (`SyncGrid`), then rebuilds
  every group column, group and tile from `g_layout` and the live data. It
  also tells the other threads what to read: `g_feedUrls` and `g_tileApps`,
  `g_thumbIds`, `PublishFileSources` and `RequestWebsites`. Last, it
  refreshes an open settings page (`RefreshSettingsPage`).
- `RenderAppList` rebuilds `g_appList` from `g_apps`, filtered by
  `g_filter`, with the two sections and letter headers only unfiltered.

| Trigger | Calls |
| --- | --- |
| A layout edit, through `Commit` | `RenderTiles`, later (see below) |
| A preview in a Customize dialog | `RedrawTiles` |
| New live data or tracks (`ApplyPendingLive`) | `RenderTiles`, or only `UpdateBadges` |
| New galleries, notes or thumbnails (`ApplyPendingFiles`, `ApplyPendingJump`) | `RenderTiles` |
| Apps enumerated (`ApplyPendingApps`) | `RenderAppList`, `RenderTiles` |
| A new sections pick (`ApplyPendingSections`) | `RenderAppList`, while Start is hidden |
| New folders or account (`ApplyPendingStart`) | `RebuildRail` |
| Appearance change (`ApplyAppearance`) | `ApplyTheme`, `RedrawTiles` |
| Theme or accent change (`OnColorValuesChanged`) | `ApplyTheme`, `RedrawTiles` |
| A different column count fits (`RefitColumns`) | `RenderTiles` |
| Typing in the search box | `RenderAppList` |

Because everything is rebuilt, handlers capture plain indices (group `gi`,
tile `ti`) into `g_layout`, and `TileAt` checks that an index still holds
the expected id before a menu acts on it.

**`Commit`** is the one way to change the layout: it saves `layout.json`,
then `ScheduleRender` queues `RenderTiles` at low priority, so the handler
that made the change finishes before its element is destroyed.
`RedrawTiles` is the same without the save. During a drag both only set
`g_renderPending`. Renaming a group saves without rendering.



## Layout model and persistence

```cpp
Layout { columns; allApps; height; theme, tileStyle, background,
         fullScreen, iconStyle; picture; shade; unset; groups; }
Group  { name; column; tiles; missing; key; }
Tile   { id; size; live; row; col; label; image; siteName; siteIcon;
         sources; feeds; notes; galleries; feedLook; ... }
```

A tile's id names what it shows:

- `rss:` and a feed URL, an RSS tile
- `url:` and a page URL, a website tile (`SiteUrl`)
- `gallery:` and a folder path, a gallery tile (`GalleryFolder`)
- `steam://rungameid/` and an appid, a Steam tile (`SteamAppId`), the id
  of Steam's own Start menu shortcut
- anything else, an AppsFolder parsing name, launched as
  `shell:AppsFolder\<id>`

`IsAppless` is true for the first three.

- **Cells.** Each tile keeps its own cell (`row`, `col`). `ArrangeTiles`
  enforces Windows 10's rules, and its header is the reference.
  `AppendTile` puts a new tile below the rest; `ReflowTiles` repacks a
  group when the cells across a group change.
- **Sources.** `sources` is a set of `kSource` bits, or -1 for the default,
  which `TileSources` resolves. Added sources live in `feeds` (RSS feeds
  and `ics:` calendars, each with a `FeedLook`), `notes` and `galleries`.
- **Groups** are one flat list. Each names its column, and list order is
  order within a column. `missing` keeps tiles whose app is gone, at their
  cells, for `kMissingDays` (`ReconcileMissingTiles`). `key` is a
  session-only id, so the tile area menu can find its group after a
  redraw (`MenuGroupTiles`).

`layout.json` mirrors the structs, writing optional fields only when they
differ from their default:

```json
{
  "version": 1, "columns": 2, "cells": 6,
  "allApps": true, "allAppsWindows": true,
  "theme": "automatic", "backgroundPicture": "",
  "groups": [
    { "name": "Life at a glance", "column": 0, "tiles": [
      { "id": "MSEdge", "size": 2, "live": true, "row": 0, "col": 0 },
      { "id": "url:https://example.com/", "size": 1, "live": true,
        "row": 2, "col": 0, "siteName": "Example",
        "feeds": [ { "url": "ics:https://example.com/a.ics", "on": true } ] }
    ] }
  ]
}
```

- `SaveLayout` drops empty groups, as Windows 10 did, but keeps one with
  missing tiles. It arranges each group first, so new tiles get cells.
  It writes `layout.json.part` and renames it over the file
  (`WriteFileAtomic`), so an interrupted or failed save leaves the old
  file whole.
- `LoadLayout` clamps values, migrates old settings, syncs the grid to the
  layout's Tiles per group, reflows groups saved at another `cells`, and
  answers one of three ways. Loaded sets
  `g_layoutLoaded`. Absent means there is no file, or one that did not
  parse (an empty one, or a value of the wrong type), which it has moved
  aside to `layout.bad.json` (`BadLayoutPath`). Unreadable means the file
  could not be opened, read (`ReadWholeFile`) or moved aside now: it is left
  alone and tried again on every pass. `version` is written but not read.
- `SaveLayout` writes nothing while `g_layoutLoaded` is false, so no caller
  can replace a layout that was never read.
- `LayoutToJson` and `LayoutFromJson` hold the JSON itself, each tile's
  in `TileToJson` and `TileFromJson`, with no file access or globals, so
  `tests/` can round-trip them.
- `SeedLayout` runs from `ApplyPendingApps`, through `EnsureLayout`, only
  when `LoadLayout` answered Absent and apps are known. It keeps the
  choices made before (`FirstLayout`) but saves nothing, and sets
  `g_welcomeDue`, which stops `EnsureLayout` from loading again;
  `ShowWelcomeIfDue`, from `ApplyPendingApps` and `Inject`, shows the
  welcome screen, whose choice becomes the layout through `ApplyImport`
  and is the first save.
- **Welcome screen.** `ShowWelcome` opens a settings page with no OK or
  Cancel (`SettingsPage::buttons`), whose rows (`FillWelcomeRows`) are four
  large buttons (`WelcomeChoice`). It reads Windows 10's tile grid at once
  through `ReadImportAsync`, refilling the rows when it answers
  (`WelcomeState`), but Windows 11's pins only once chosen, as their COM
  class is undocumented. A choice goes through `ApplyWelcome`, a layout
  file by `kImportReplace` and the rest by `kImportGroups`, and is refused
  when it holds no installed app (`CountInstalledTiles`). An import from
  elsewhere first (`ApplyImport`) clears `g_welcomeDue` and closes a first
  run's screen (`ForgetFirstWelcome`).
  Dismissing it on first run applies the template (`TemplateOffer`:
  `SeedGroup` and `PlayGroup`); from Start over (`ShowStartOver`) it keeps
  the layout.
- **Layout files.** `ExportLayout` writes g_layout with `LayoutToJson`, and
  `ReadLayoutFile` reads one with `ParseLayoutText`, which `LoadLayout`
  shares, refusing JSON with no `groups` array. `ImportLayout` merges a
  read layout by `ImportMode` (Add, Replace, or groups only for Windows
  11's pins), leaving out apps not installed, except that Replace keeps a
  tile the file hid as missing, and, with Add, apps already pinned, and
  repacking groups that lost a tile or were arranged for other cells; it
  is pure, so `tests/` round-trips it. Group keys come from an atomic
  counter, as the import threads make groups too.
- **Reading imports.** `ReadImportAsync` runs a reader on a thread of its
  own, COM initialized, with a copy of the apps' names, and hands its
  `ImportRead`, an `ImportOffer` or an error, back on the UI thread.
  `ResolveStartPins` matches pins to apps for every reader: by id, a
  shortcut's app id or target, or its name (`MatchStartPin`).
- **Windows 11's pins.** `ReadWindowsPins` exports Windows' Pinned list
  (`ExportStartPins`, see CLAUDE.md, "Pinned list") and parses it
  (`ParseStartPins`); `ImportWindowsPins` offers the apps as one group
  through the same Import layout dialog, with `kImportGroups` for Replace.
- **Windows 10's layouts.** `ReadWindows10Start` reads either Start's own
  tile grid from the CloudStore (`ReadTileGridBlob`, `ParseTileGrid` with
  its `BondReader`, see CLAUDE.md, "Windows 10 tile grid") or a
  `LayoutModification.xml` (`ParseStartLayoutXml`, with Windows'
  `XmlDocument`), both into a `Win10Layout`, whose tiles keep their sizes
  and cells; `BuildWin10Groups` makes the groups, spreading an XML file's
  across the group columns, which has none of its own, and the tile grid's
  offer carries its column count (`ImportOffer::columns`), taken unless
  adding. Both pure parsers are tested on synthetic input.

**Settings that Start sets.** The appearance choices are plain values in
`Layout`, described in `kChoices`, and with the column count, tiles per
group (`groupCells`, saved as `cells`) and background picture they live in
layout.json alone (CLAUDE.md, "Settings
that Start also changes"). `LayoutFromJson` marks each one the file lacks
in `unset`, ignoring the `*Setting` last-seen keys older versions wrote,
and `MigrateSettings` fills those once from the old Windhawk values
(`ReadOldSettings`, `CopyOldSettings`); `LoadLayout`, `EnsureLayout` and
`Inject` call it. `ReconcileAllApps` keeps the All apps choice in step with
Windows' `ShowAllAppsSection`, run by `LoadLayout` and
`ApplyPendingStart`.



## Apps, menus and Start settings

- **Enumerating.** `EnumerateApps` walks `FOLDERID_AppsFolder` on the
  worker, keeping each name, parsing name and a `kIconPx` icon, then adds
  installed Steam games (`AddSteamGames`).
- **Staying current.** `WatchApps` watches package events, the Start Menu
  Programs folders and Steam's libraries, and `RefreshApps` re-enumerates,
  reading icons only for new or updated apps. `ApplyPendingApps` fills
  `g_names` and `g_icons`, keeps Steam games without a shortcut only in
  `g_steamGames`, and hides or restores tiles (`ReconcileMissingTiles`).
- **Icons.** `AppImage` draws from `g_icons`, and `FetchBigIcons` reads a
  sharper one for a large tile. Images in notifications are resolved on the
  worker (`ResolveImageUri`), so the UI only loads web and file URIs.
- **Menus.** The tile menu (`BuildTile`) and app menu (`BuildAppRow`) are
  filled only when first requested or pressed by touch or pen, and refilled
  on opening (`AttachMenu`). `AddJumpItems` heads them with the Jump List from
  `GetJumpList`, which waits up to `kJumpWait` for a fresh read;
  `OpenJumpEntry` launches on the jump thread, which holds the entries'
  COM objects. The jump thread also reads each entry's icon
  (`FillJumpIcons`) and saves it as a PNG in
  `%LOCALAPPDATA%\MetrologyStartMenu\jumpicons` under a hash of its pixels
  (`SaveJumpIcon`), since `BitmapIcon`, the only menu icon system XAML draws
  in color, loads only from a URI; `PruneJumpIcons` deletes those unused for
  30 days. A menu re-reads a Jump List when Windows' recent items setting
  (`TrackDocsOn`) has changed since its last read. Each entry has its own
  `ContextFlyout` (`JumpEntryMenu`), and Pin a recent file... and Pin a
  task... under More (`AddJumpPickItems`, `ShowJumpPicker`) list them all;
  either queues `RequestJumpPin`, whose `PinJumpEntry` finds the entry in
  the kept reads (`FindKeptEntry`, by its key once its own read is gone),
  copies what a later launch needs out of its COM object into a `JumpPin`
  (`DescribeJumpPin`), saves the entry's icon at tile size in the sites
  folder, and hands both to `AddJumpTile` on the UI thread. A Jump List
  tile, `jump:` and a hash of its app and entry (`JumpTileId`), keeps its
  `JumpPin` under `jump` in layout.json; `RunJumpTile` opens a file with
  `OpenJumpFile` and a task through a link made again (`MakeJumpLink`), and
  `CheckJumpTiles` marks the files gone on each opening (`g_jumpGone`).
  Since layout.json can come from anyone, `RunJumpTile` never opens a file
  of a dangerous type, and `CheckJumpTask` runs a task only as its app's:
  a packaged app's by activation context alone, a desktop app's only on a
  target inside its exe's folder (`JumpTargetInApp`).
  `AddAppItems` adds More from the shell's verbs (`ReadAppActions`), with
  Uninstall last inside it. `AddTaskbarItem` reads `GetTaskbarState`, and
  `RequestTaskbarPin` queues a change (see CLAUDE.md, "Taskbar pinning").
- **Start settings.** `WatchStartSettings` arms notifications on the
  registry keys; the worker reads them (`ReadStartSettings`), and
  `ApplyPendingStart` rebuilds the rail (`RebuildRail`) and reconciles the
  All apps list. A hamburger click writes back (`WriteAllAppsSetting`).
- **Power menu.** `ShowPowerMenu` looks for Windows' own in Start's hidden
  tree (`FindStartFlyout`, `SearchStartTree`), logging a survey of the tree
  when it is not there (`SurveyStartTree`), and otherwise fills the mod's
  own with the same choices (`ReadPowerState`, `PowerChoices`,
  `FillPowerMenu`).
- **Recently added and Most used.** `PickAppSections` uses
  `ReadInstallTimes` and `ReadLaunchCounts`. `ApplyPendingSections`
  applies a pick only while Start is hidden.



## Drag and drop

XAML's own drag and drop, with the mod's state on the side:

1. **Start.** `EnableDrag` starts a mouse drag after `kDragSlop` (12px), a
   pen drag after a hold, and leaves a finger to XAML's touch drag.
   `BeginDrag` sets `g_dragActive`, which pauses rendering, and shows the
   new group zones.
2. **Describe.** `DragStarting` fills `g_drag`: `App` and its id for an app
   row, `TileItem` and its indices and grab offset for a tile, `GroupItem`
   for a drag handle. The `DataPackage` gets placeholder text only.
3. **Hover.** `AcceptDrag` accepts and dims the dragged tile. Over a
   group, `DropCell` turns the pointer into a cell and `PreviewDrop` shows
   the drop slot and slides the tiles it would push, in place. A group
   drag shows an insert bar (`MarkGroupInsert`). `TrackDragHover` opens
   spare rows or a new group zone after a 1s dwell, and edge scrolls for
   touch.
4. **Drop.**

   | Dropped on | Calls | Result |
   | --- | --- | --- |
   | a group canvas or gap strip | `DropAt(gi, row, col)` | The tile lands at that cell, pushing tiles down |
   | a group header | `DropAt(gi, -1, -1)` | The tile lands where a new pin goes; a group moves in front |
   | a gap strip, with a group | `DropGroupAt(InsertBelow(gi))` | The group moves below |
   | a new group zone | `DropInNewGroup(column)` | A new group at the column's end; a group moves there |

   Each ends with `Commit`, deferred while the drag is active.
5. **Finish.** `FinishDrag` clears `g_drag` and the preview, closes the
   zones, and runs the deferred render. `OnFlipTick` finishes any drag
   older than 15s, in case XAML never reports one.



## Live tiles

### Worker side

`PollLiveData` builds a `LiveSnapshot` on each worker pass that has
something due:

- **`apps`**, every `notificationPollSeconds`, from `ReadNotifications`.
  It reads unexpired `tile`, `badge` and `toast` rows from
  `wpndatabase.db` through Windows' `winsqlite3.dll`, newest first.
  `ParseTilePayload` keeps `kTileQueueMax` `LiveBinding`s per tile size
  (`TemplateSize`), `ParseToastPayload` keeps `kToastsRead` toasts per app
  id, and `ResolveAppImages` resolves their images.
- **`webOrigins`** (`WebAppOrigin`) and **`steam`** (`ReadSteamTiles`),
  with the notifications.
- **`feeds`**, for each key in `g_feedUrls` older than
  `feedRefreshMinutes` (`FeedDue`): `FetchFeed`, or `FetchCalendar` for an
  `ics:` key. A failed refresh keeps the last items or events.

A snapshot is published only when its signature changes
(`LiveFingerprint`). `ApplyPendingLive` compares fingerprints without
badges, and calls only `UpdateBadges` when nothing else changed. It also
applies `g_pendingMedia`, compared by `MediaFingerprint`.

### Feeds and calendars

`RenderTiles` collects every feed key: an RSS tile's own feed, feeds and
calendars added to a tile, and a Steam tile's news (`SteamNewsUrl`).

- **RSS and Atom.** `FetchFeed` gets the feed with `HttpGet` (WinHTTP),
  parses it with `Windows.Data.Xml.Dom` (`ParseFeed`), and keeps 5 `FeedItem`s with
  title, link, image, date (`FeedDate`) and description.
  `FeedDescription` takes the description or content as plain text
  (`HtmlToText`: `StripTags`, `DecodeEntities`, whitespace collapsed), cut
  to `kDescriptionMax`. A `FeedLook` says how a feed's faces look;
  `WriteFeedLook` saves only what differs from the default.
- **ICS calendars.** The key is `ics:` and an https URL (`CalendarUrl`),
  and only its host is logged (`CalendarHost`). `FetchCalendar` calls
  `IcsEvents` for the occurrences from a day ago to 8 days ahead:
  `IcsLines` unfolds the text, `IcsParseRule` and `IcsRecur` expand
  `RRULE`s, `EXDATE`, `RDATE` and `RECURRENCE-ID` adjust them, and
  `IcsZones` turns wall times into Unix seconds by the calendar's
  VTIMEZONE blocks, else ICU's zone of that name (`Icu`, Windows'
  `icu.dll`), else local time. `UpcomingEvents` and `CalTimeText` serve
  the face. `CalendarKey` stores what the face would show in
  `Feed::shown`, so it redraws when an event ends or the day turns.

### Steam tiles

- **Games.** `AddSteamGames` reads Steam's libraries with a KeyValues
  parser (`ParseVdf`) and adds each game but tools as an `AppEntry` with
  `steam` set.
- **Art.** `ReadSteamTiles` finds each `kSteamArt` kind in Steam's library
  cache (`ListSteamCache`), else downloads it from Steam's CDN into
  `%LOCALAPPDATA%\MetrologyStartMenu\steam\<appid>` (`DownloadSteamArt`).
  `PruneSteamArt` drops unpinned games' art.
- **Play stats** come from the account's `localconfig.vdf`. **News** is a
  feed, cut by age (`SteamNewsMaxAge`).

`SteamArtFace` builds the static face over the icon face, which shows
until the art loads.

### Now playing

`WatchMedia` polls the media sessions every second (`PollMedia`).
`MatchSession` maps each to an app tile by id, package family or exe
(`TileExe`), and `ReadArt` caches album art in
`%LOCALAPPDATA%\MetrologyStartMenu\art`.

### Galleries and notes

`PublishFileSources` lists the gallery and notes sources on the layout as
`FileSource`s and wakes the files thread. `RunFilesThread` reads a source
when it is new, when its folder changes and the changes pause
(`kFilesQuietMs`), and when Start opens (`RequestFilesRead`), watching each
folder with `FindFirstChangeNotificationW`, its subtree for Include
subfolders.

- `ReadGallery` lists the folder (`ListFolder`), skips an unchanged
  listing (`SignListing`), orders it, and reads the first `kGalleryMax`
  pictures as shell thumbnails (`ReadPicture`) at a `kGalleryPx` side that
  covers the tile (`GalleryPx`), reusing those already read.
- `ReadNotes` reads a Markdown file, or a folder's `kNotesMax` newest, and
  `ParseNote` keeps the lines and spans a note face draws.

The thread runs `ApplyPendingFiles` on the UI thread at once.
`FindGallery` looks a gallery up by `GalleryKey`, falling back to a read at
another size until the new one arrives.

### Website tiles

`RenderTiles` calls `RequestWebsites`, which starts `ReadWebsite` on
`RunInBackground` for each website tile not read yet:

1. Get the page and read its head (`ReadSiteHead`): its names, title,
   first feed, icon links and manifest. The name kept is cut to a label's
   length and cleaned of control characters (`CapSiteName`).
2. Try icons until one saves, at most `kSiteIconTries`: apple-touch-icons,
   the manifest's (`ReadManifestIcons`), `rel="icon"` links, then
   `/favicon.ico`. `SaveSiteIcon` checks that it decodes, turns an ICO
   into a PNG (`IcoToPng`), and caches it in
   `%LOCALAPPDATA%\MetrologyStartMenu\sites` under a hash of its bytes.
3. Back on the UI thread, `ApplyWebsites` writes `siteName` and `siteIcon`
   into every tile of that URL, adds the page's feed, and commits, waiting
   while a dialog is open, since Cancel would undo it.

A page with no answer is tried again after `kSiteRetryMs`, and a new Link
in Customize tile clears `siteName`, so the page is read again.
`PruneSiteIcons`, run from `ScheduleRender` at most hourly, deletes the
icon files in `sites` that no tile uses any more.

### UI side: faces

`BuildTile` makes a `TileChrome` and the icon face (`TileIcon`,
`AddBranding`), or `SteamArtFace`, and hands that static face to
`AttachLiveFaces`. `BuildLiveFaces` builds the live faces of the sources
`TileSources` turns on, in this order:

1. Now playing (`NowPlayingFace`).
2. Tile notifications for this size, each after its peek image.
3. Toasts (`RecentToasts`, which also looks under the package's other ids
   and a web app's origin), or on Large one face listing 3.
4. Recent files (`RecentFileFace`).
5. The tile's own feed: Steam news, a gallery tile's pictures
   (`GalleryFace`), or an RSS tile's headlines.
6. Added feeds, by their `FeedLook`; an untitled item shows its
   description from the top (`DescriptionBody`).
7. One face for all the tile's calendars (`CalendarFace`).
8. Added galleries, then notes (`NoteFace`).
9. Play stats (`SteamStatsFace`).
10. The static face, after content that is not the tile's own, or as
    Show icon between content (`Tile::iconFace`) says.

Every face with a picture, and a Fit tile static face showing one (not the
globe or folder glyph; `TileIcon` reports it as an `IconPicture`), shades
it through `ShadePicture`, handing it the source's own look for Auto;
`ResolveShade` turns that and the tile's `TileShade` (`TileChrome::shade`),
Auto or Custom's checked effects at their strengths, into a `ShadeLook`, the
layers drawn in one grid over the picture: Blur, Accent color, Darken,
Gradient. Blur (`BlurLayer`) lays a sprite over the picture that captures
it as drawn (`CompositionVisualSurface`) through `BlurBrush`, so its
strength follows the face's size (`ShadeBlurSigma`, scaled by the strength
over 50) whatever the picture's source or decoded size. A Steam tile's art
face keeps its own look.

No faces leaves the tile static. A tap opens the link at the current
face's index in `FlipState::links`. `SetBadge` puts the badge in the
corner, clear of the branding rows, and `UpdateBadges` updates every
tile's in place.

### UI side: flipping

`AttachLiveFaces` stacks the faces in a clipped host and registers a
`FlipState` in `g_flips`. `OnFlipTick` runs every second and flips each
tile whose time has come, next after `FlipDelay`. The Live tile animation
(`Layout::tileAnimation`) is read when tiles render, since each animation
builds the faces differently, so a change redraws them (`ApplyAppearance`):

- **Slide.** `Flip` runs a Storyboard moving the old face's
  `TranslateTransform` up and out and the new one into place, in 700ms.
- **3D flip.** Each face is wrapped in a card with the tile's fill and, in
  Fluent, its stroke (`ElevationStroke`); the tile keeps a clear fill for
  hit-testing. The cards sit in a stage whose composition visual carries
  the perspective. `TurnFaces` rotates the old face's visual to 90 degrees
  and the new one's from -90, 350ms each, in a scoped batch whose
  completion hides the old face, and fades a Fluent tile's shadow as the
  card goes edge-on. `StopTurn` lays every face flat.

`SettleFlips` stops every flip and shows each current face at rest when
Start opens. `DetachTileCallbacks` stops flips and revokes their handlers
before each render.



## Dialogs and settings pages

`BuildDialogHost` builds the dialog layer, which dims Start, takes
pointers, and cancels on a tap outside the card or on Escape. Dialogs live
in the mod's tree because popups are clipped at Start's frame (see
CLAUDE.md, "Popups").

- **`DialogSpec`** describes a dialog and holds no XAML, since a file
  picker's thread may release it. `ShowDialog` sets `g_dialogSpec`, and
  `DrawDialog` builds the card. The card's parts are globals, so handlers
  do not keep it alive in a cycle.
- **Text dialogs.** `BuildDialogCard` draws a text box, any Browse buttons
  or pick list, and an error line. `SubmitDialog` hands the text to
  `DialogSpec::submit`, which returns an error or "" to close. Used by
  `ShowFeedDialog`, `ShowWebsiteDialog`, `ShowPathDialog` and
  `ShowSteamPicker`. `BrowseForPath` opens Windows' picker without blocking
  the UI thread.
- **Settings pages.** A `SettingsPage` holds `fill`, which builds its rows,
  an optional `preview`, and `ok` and `cancel`. `BuildSettingsCard` lays
  out the scrolling rows with the preview beside them, or above them below
  `kSideBySideWidth`.

The settings controls:

- `SettingsRow` and `RowCard` make a row, the control right or below
  (`kRowBelow`), a child row indented (`kRowChild`). `SettingsGroup` makes
  an expander, open by key in `SettingsPage::open`.
- `SettingsSwitch`, `SettingsCheck`, `SettingsSlider`, `SettingsNumberBox`,
  `SettingsDropdown` and `SettingsTextBox`. A dropdown's list is drawn by
  `ShowDropList` into the dialog layer, not as a ComboBox popup.
- A text box commits on Enter, on losing focus, on a Browse pick, before
  OK, and with `live` when typing pauses (`FlushSettings`). Its commit
  returns an error to show.
- A row's description can be a status function, which
  `RefreshSettingsPage` words again on every `RenderTiles`.
  `RefillSettings` rebuilds the rows when an edit adds or removes some.

Every control edits `g_layout` directly, so changes show at once. OK keeps
them (`SubmitSettings`); Cancel runs the page's `cancel`.

- **Customize Start** (`ShowCustomizeStart`): Appearance, Layout and More
  settings sections. A choice calls `PreviewAppearance`, which sets its
  value and runs `ApplyAppearance`; a picture goes through
  `ChooseBackgroundPicture`. Tiles per group goes through
  `PreviewGroupCells`, which syncs the grid and reflows the tiles itself, so
  that `RenderTiles` saves nothing, and on a return to the opening value
  puts back the cells each tile had on opening (`RestoreTileCells`), so a
  tile pinned, unpinned or gone missing meanwhile stays so. Cancel restores
  every value as it was on opening, the cells included. More settings'
  two rows only `Launch` `ms-settings:personalization-start` and
  `ms-settings:colors`. The Layout file section (`FillLayoutFileRows`)
  browses with the `kPickLayoutSave` and `kPickLayout` pick kinds, a
  picked `.xml` going to `ImportWindows10Start`, then
  closes Customize Start as OK would before opening the Import layout
  dialog (`ShowImportDialog`, applied by `ApplyImport`) or Start over
  (`ShowStartOver`), each a settings page whose OK button is relabelled
  through `ShowSettings`' `action`. Neither opens while a text box refuses
  its text and keeps Customize Start open, and `OfferImport` drops a slow
  read's offer while another dialog shows, as replacing it would skip its
  cancel. Export and Import join `g_dialogBrowse`, so an open picker greys
  them out.
- **Customize tile** (`ShowCustomizeTile`) keeps a `TileEdit`, with a copy
  of the tile's group from before. `FillTileRows` builds the rows for that
  tile: Website (Link) on a website tile, Appearance, the sources it
  offers, a group per added source, and Add source. Each edit goes through
  `PreviewTileEdit`, which finds the tile again (`FindEditedTile`), applies
  the edit and redraws. The preview is `BuildTilePreview`, `BuildTile` with
  `preview` set. Statuses come from `SourceStatus`, `FeedStatus`,
  `GalleryStatus`, `NotesStatus` and `SteamStatus`. OK drops blank and
  repeated sources (`DropBlankSources` and kin) and commits; Cancel runs
  `RestoreEditedTile`.



## Theme and motion

- **Theme.** `IsDarkMode` reads the theme choice, or in Automatic the app
  mode from `UISettings`. `ApplyTheme` sets the requested theme, the
  backdrop and tint, the frame corners (`RoundFrame`), the rail buttons'
  Fluent inset (`InsetRail`) and Reveal's colours (`RestyleReveal`), and
  redraws an open dialog.
- **Backdrop.** `BuildBackdrop` hosts a composition sprite under a tint
  layer, and `SwitchBackdrop` gives it the Background choice's brush:
  acrylic (`BackdropEffectBrush`, blurred and saturated), Mica (the
  blurred wallpaper brush, else acrylic), flat (none, also while
  Transparency effects is off), the picture (`PictureBrush`) or the
  wallpaper (`ShowWallpaper`). The picture file is read off the UI thread
  (`ReadPictureStream`) and decoded no larger than the monitor needs
  (`PictureCap`); one that fails (`FailPicture`) shows acrylic.
- **Wallpaper.** `RequestWallpaper` asks `IDesktopWallpaper`, off the UI
  thread and on an STA (`ReadWallpaper`), for the wallpaper of Start's
  monitor, its position and the background color, and `PaintWallpaper`
  paints the whole monitor as Windows shows it into a BMP canvas, placed
  by `CropWallpaper`, the pure crop math the tests pin. `TakeWallpaper`
  loads it, and once it has loaded `AdoptWallpaper` puts it in
  `g_wallpaperVisual`, a child sprite of the backdrop sprite over the
  desktop's color, so the old wallpaper stays up until then.
  `AlignWallpaper`, from every `PublishStartRect`, offsets it by the
  monitor's place relative to Start, clips it to Start, and reads again
  when Start is on another monitor than the one last asked for. A key of
  the file's path, time, size, position, color and monitor
  (`g_wallpaperKey`) skips painting when an opening finds nothing changed.
  Until a first read succeeds, and after one fails (`FailWallpaper`),
  `SwitchBackdrop` shows acrylic, under acrylic's tint.
- **Shade.** `PictureTint` gives the tint's opacity over a picture or the
  wallpaper, 0 while `Layout::shade` is off, saved as `backgroundShade`
  only when off; `ApplyTheme` uses it for the composition tint and for
  `ShowFallbackPicture`'s.
- **Tile style.** `TileFill` is `MetroFill`, the darker accent, in Metro,
  where tiles request the dark theme for white text, and the theme's
  surface colour in Fluent. Fluent tiles get rounded corners and elevation
  (`AddElevation`): a nine-grid shadow (`ShadowBitmap`) and a 1px stroke.
  With Tile blur on, `AddTileBlur` moves a Fluent tile's fill, or each 3D
  flip card's, onto a rounded Border over a sprite whose brush is a backdrop
  brush through acrylic's effects (`BackdropEffectFactory`, compiled once
  into `g_tileBlurFactory`), one brush per tile so the blur tilts, drags
  and turns with it. Tile backplate is folded into `TileFill` itself
  (`LayerColors` over `BackplateColor`), which draws as a layer under the
  fill would, so it sits over the blur with no element of its own.
- **Glass icons.** While `GlassIcons` is on, icons are drawn white with
  their brightness as opacity (`GlazePixels`), glazed off the UI thread:
  app icons by `MakeGlassIcons`, custom icons by `DecodeGlassUris`.
  `ForgetGlass` drops them when icons change, and `PruneGlassUris`, after
  a scheduled render, the custom ones that render did not ask for.
- **Reveal.** Each region (`g_tileReveal`, `g_railReveal`, `g_listReveal`,
  `g_jumpReveal`) holds composition lights per item, which `AimReveal`
  moves with the pointer and `DimReveal` darkens when Start hides or a
  drag starts.
- **Tilt** (`AddTilt`) and the touch lift (`LiftElement`) set the tile's
  composition `TransformMatrix`.



## Placement and size

- **Placement.** `ChoosePlacement` picks where Start sits in its window
  from the Start position settings, full screen mode, a resize, and the
  Start button (`StartButtonRect`). `ApplyPlacement` writes it into
  FrameRoot's properties with `OverrideProperty`, which saves Windows'
  value and writes the mod's back when Windows changes it.
- **Overrides that do not hold.** A local value loses to an animation or a
  visual state setter, so `ApplyPlacement` ends with `CheckOverrides`,
  which compares each property's effective value with the mod's. On the
  first check, and on any loss, `ScanStates` walks up from every overridden
  element, watches each visual state group (`WatchStateGroup`) and takes
  the setters and storyboard animations of a held property out of every
  state (`NeutralizeState`); a lost property is also pinned by an animation
  of the mod's own (`PinOverrides`), which, begun last, outranks Windows'.
  `RestoreOverrides` stops the pins and puts the states back
  (`ReleaseStates`). As a safety net `FitHeight` keeps Start within
  FrameRoot's effective height (`FrameHeightLimit`), so Start is smaller
  rather than cropped.
- **Resize grips.** `BuildGrips` adds eight strips; `UpdateGrips` shows
  those on free edges. `ResizeTo` takes the height freely and the width in
  whole group columns.
- **Full screen mode.** The grid zooms (`GridFromSettings`), Start covers
  the work area (`FullScreenSize`), and the All apps list becomes a view
  in place of the tiles (`ShowFullView`).
- **Mobile device panel.** `PlaceCompanion` stands Windows' panel beside
  Start, and `CompanionRoom` tells `FitColumns` its width.
- **Windows search.** `g_root`'s `LayoutUpdated` runs `PublishStartRect`,
  which writes Start's rect into properties of its CoreWindow. In
  SearchHost, `AttachSearch` subclasses Search's window, and `FitSearch`
  moves it to `SearchTarget`. Any process can set those properties, so
  `ReadStartRect` clips the rect to the virtual screen and `SearchTarget`
  keeps Search on the work area of Start's monitor.



## Constants

| Constant | Value | Meaning |
| --- | --- | --- |
| `TileGrid` | 48px tiles, 4px gaps, 6 cells | Grid sizes, Windhawk settings but the cells, which are Tiles per group (`Layout::groupCells`) |
| `kSpanCols`, `kSpanRows` | 1x1, 2x2, 4x2, 4x4 | Small, Medium, Wide, Large |
| `kRailWidth`, `kListWidth` | 48px, 280px | Left rail, All apps list |
| `kStartHeight`, `kMinStartHeight` | 680px, 400px | Default and least height |
| `kMaxColumns`, `kIconPx` | 6, 96px | Most group columns, icon size enumerated |
| `kTileQueueMax`, `kToastsRead` | 5, 20 | Tile notifications per size, toasts per app |
| `kGalleryMax`, `kNotesMax` | 30, 5 | Pictures a gallery cycles, notes per folder |

Timings that are settings: notification poll (10s), feed refresh (15
minutes), flips (6s plus up to 4s, `FlipDelay`). Timings in code: worker
pass 2s (`RunWorker`), flip timer 1s and drag timeout 15s (`OnFlipTick`),
flip 700ms (`Flip`, `TurnFaces`), media poll 1s (`WatchMedia`).



## Build and deploy

`scripts/deploy.ps1` compiles the file with Windhawk's own clang and flags,
stages the DLL in `C:\ProgramData\MetrologyStartMenu\staging`, and starts
the `MetrologyStartMenu-Deploy` scheduled task. The task runs an admin-only
copy of `scripts/install.ps1`, which copies the DLL into Windhawk's mods
folder, registers it under `HKLM\SOFTWARE\Windhawk\Engine\Mods` with both
processes in `Include`, and restarts Windhawk.
`scripts/setup-dev-deploy.ps1` creates the task once. CLAUDE.md has the
commands and how to verify a deploy.



## Where to change what

| To change | Start at |
| --- | --- |
| A tile, or the tile menu | `BuildTile`, `TileIcon`, `AddAppItems` |
| A group, or the tile area menu | `BuildGroup`, `BuildTileArea` |
| An app row or the app menu | `BuildAppRow` |
| Rail buttons and menus | `BuildRail` |
| Where tiles may sit | `ArrangeTiles` |
| What a drop does | `DropAt`, `DropInNewGroup`, `DropGroupAt` |
| Which live faces a tile gets, and their order | `BuildLiveFaces`, `TileSources` |
| The flip animations | `Flip`, `TurnFaces`, `AttachLiveFaces` |
| Notification, feed or calendar reading | `ReadNotifications`, `ParseFeed`, `IcsEvents` |
| Steam games and art | `AddSteamGames`, `ReadSteamTiles` |
| Galleries and notes | `ReadGallery`, `ReadNotes` |
| What a website tile reads | `ReadWebsite` |
| Customize Start or Customize tile rows | `ShowCustomizeStart`, `FillTileRows` |
| Fields saved in `layout.json` | `Tile`/`Group`/`Layout`, `LayoutToJson`/`LayoutFromJson`, `TileToJson`/`TileFromJson` |
| An appearance choice, or its migration | `kChoices`, `MigrateSettings` |
| Colours, backdrop and frame | `ApplyTheme`, `SwitchBackdrop`, `RoundFrame` |
| Where Start sits | `ChoosePlacement`, `ApplyPlacement` |
| Where the mod attaches to Start | `FindFrameRoot`, `Inject` |
