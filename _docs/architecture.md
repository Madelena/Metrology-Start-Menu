# Architecture

How `metrology-start-menu.wh.cpp` is put together: its threads, the UI tree
it builds, and how layout and live data move through it. It names functions,
not line numbers, so search the source for them. The reasons behind
individual decisions are in the comments next to the code, and the Windows
facts and XAML traps are in `CLAUDE.md`. UI terms follow
[glossary.md](glossary.md).


## At a glance

- **One file, one process.** Windhawk compiles the file into a DLL and loads
  it only into `StartMenuExperienceHost.exe`. Nothing runs in Explorer, and
  there is no helper process or shared memory.
- **Two threads.** A worker thread that the mod owns does the slow work:
  enumerating apps, reading the notification database, fetching feeds. Start's
  own UI thread does everything that touches XAML.
- **One anchor.** The mod finds `Grid#FrameRoot`, collapses Start's children
  of it, and appends its own root `Grid`. Nothing else in Start's tree is
  touched, so removing the mod restores Start exactly.
- **Rebuild, don't bind.** There is no data binding or view model. The UI is
  rebuilt from plain C++ structs whenever they change.

The source is laid out in this order, each part under its own banner:

| Section | Holds |
| --- | --- |
| Constants and state | Sizes, the layout structs, and every global |
| Logging and persistence | The mod log, `layout.json` load, save and seeding |
| Apps and actions | AppsFolder enumeration, launching |
| Live data | Worker side of live tiles: database, feeds, snapshot |
| XAML helpers | Brushes, icons, hover, tilt, render scheduling, dragging |
| Left rail | Rail buttons and their menus |
| All apps list | Search box, app rows, letter headers, jump grid |
| Live tile faces | UI side of live tiles: faces, badge, flip timer |
| Tiles | Tiles, groups, group columns, drop handling, feed bar |
| Theme and motion | Dark mode, backdrop, accent, entrance animation |
| Injection | Finding FrameRoot, building and removing the UI |
| Start UI thread access | Getting from the worker onto Start's UI thread |
| Windhawk entry points | `Wh_ModInit`, `Wh_ModUninit` |



## Threads and data flow

```mermaid
flowchart LR
  subgraph W["Worker thread (STA)"]
    EA["EnumerateApps<br/>once at start"]
    PL["PollLiveData<br/>every 10s"]
    TK["every 2s:<br/>FindStartWindow,<br/>RunFromWindowThread"]
  end
  subgraph U["Start's UI thread"]
    INJ["Inject"]
    AA["ApplyPendingApps"]
    AL["ApplyPendingLive"]
    R["RenderAppList,<br/>RenderTiles"]
  end
  EA -- "g_pendingApps" --> AA
  PL -- "g_pendingLive" --> AL
  TK -- "WH_CALLWNDPROC hook" --> INJ
  INJ --> AA
  INJ --> AL
  AA --> R
  AL --> R
  R -- "g_feedUrls" --> PL
```

**The worker** starts in `Wh_ModInit`. It enumerates apps once, then loops
every 2s until `g_unloading` is set:

1. On every fifth pass (10s), `PollLiveData` reads notifications and any
   feeds that are due.
2. `FindStartWindow` finds Start's `Windows.UI.Core.CoreWindow`.
3. `RunFromWindowThread` installs a one-shot `WH_CALLWNDPROC` hook on that
   window's thread and sends it a message, so `Inject` runs on the UI thread
   while the worker waits.

**`Inject` is the heartbeat.** It is safe to call repeatedly, and every call
first drains whatever the worker has published (`ApplyPendingApps`,
`ApplyPendingLive`). Only then does it look for FrameRoot and build the UI if
the mod's root is not already there. So:

- New live data reaches the screen up to 2s after the poll that found it.
- If Start rebuilds its frame, the next tick injects again.
- Before Start has a window, published data waits in the pending slots.

**Three values cross threads.** Everything else is touched only on the UI
thread.

| Value | Direction | Lock | Carries |
| --- | --- | --- | --- |
| `g_pendingApps` | worker to UI | `g_pendingMutex` | Apps with raw BGRA icon pixels |
| `g_pendingLive` | worker to UI | `g_liveMutex` | A `LiveSnapshot`, only when its signature changed |
| `g_feedUrls` | UI to worker | `g_liveMutex` | Feed URLs of the RSS tiles on screen, set by `RenderTiles` |

The pending slots hold a `shared_ptr` that the UI thread swaps out, so a
snapshot is applied once and the worker never waits on the UI.

Icons cross as pixel bytes rather than bitmaps because XAML objects can only
be created on the UI thread; `ApplyPendingApps` turns them into
`WriteableBitmap`s.

Two other events arrive off the UI thread and hop onto it through
`g_dispatcher`: `UISettings.ColorValuesChanged` (`OnColorValuesChanged`) and
the completion of `StartDragAsync` (in `EnableDrag`).

**Unloading.** `Wh_ModUninit` sets `g_unloading`, joins the worker, then runs
`Remove` on the UI thread, which takes out the mod's root, restores the
recorded visibility of Start's children, stops the flip timer, and drops the
event handlers.



## Injection

`FindFrameRoot` walks Start's visual tree breadth first, from
`Window::Current().Content()`, looking at no more than 64 elements for one
named `FrameRoot`. If it is missing, `Inject` returns and Start stays as
Windows drew it.

When it is found, `Inject`:

1. Records each FrameRoot child and its visibility in `g_hidden`, then
   collapses it.
2. Loads `layout.json`.
3. Builds `g_root`, named `Win10StartTilesRoot`, and appends it to FrameRoot.
4. Starts the 1s flip timer, and subscribes to theme changes and to
   `Window::Activated` for the entrance animation.

The name `Win10StartTilesRoot` is how later calls know the UI is already in
place.



## UI tree

```
Grid  Win10StartTilesRoot          680px tall, bottom left, width set by RenderTiles
├─ blur host                       composition host backdrop, spans all columns   BuildBackdrop
├─ tint layer                      themed colour over the blur, spans all columns BuildBackdrop
├─ column 0, 48px:  left rail                                                     BuildRail
├─ column 1, 280px: app column                                                    BuildAppColumn
│  ├─ search box
│  ├─ ScrollViewer > StackPanel g_appList    letter headers and app rows          RenderAppList
│  └─ jump grid g_jumpOverlay, over the list                                      BuildJumpOverlay
└─ column 2: tile area                                                            BuildTileArea
   ├─ feed bar, collapsed until "Add RSS feed tile..."                            BuildFeedBar
   └─ ScrollViewer > horizontal StackPanel g_tileColumns                          RenderTiles
      └─ group column, one per layout.columns (1 to 4)
         ├─ group                                                                 BuildGroup
         │  ├─ group header: name TextBox, drag handle
         │  └─ VariableSizedWrapGrid, 6 cells of 52px
         │     └─ tile                                                            BuildTile
         │        ├─ clipped host with the static face or the live faces          AttachLiveFaces
         │        └─ badge
         └─ new group zone                                                        BuildNewGroupZone
```

If the composition backdrop cannot be created, `g_tintLayer` stays null and
`ApplyTheme` paints `g_root` with an XAML `AcrylicBrush` instead.

The root's width is computed, not measured: rail, list, and 344px for each
group column (a 312px group plus a 32px gap), plus 24px of padding.
`RenderTiles` sets it every time, so changing the column count resizes Start.



## Rendering

Two functions draw everything that changes:

- `RenderTiles` clears `g_tileColumns` and the flip list, rebuilds every group
  column, group and tile from `g_layout` and `g_live`, and publishes
  `g_feedUrls`.
- `RenderAppList` clears `g_appList` and rebuilds it from `g_apps`, filtered
  by `g_filter`. Letter headers appear only when there is no filter.

What triggers them:

| Trigger | Calls |
| --- | --- |
| Any layout edit, through `Commit` | `RenderTiles`, later (see below) |
| A new live snapshot (`ApplyPendingLive`) | `RenderTiles` |
| Apps enumerated (`ApplyPendingApps`) | `RenderAppList`, `RenderTiles` |
| Theme or accent change (`OnColorValuesChanged`) | `ApplyTheme`, `RenderAppList`, `RenderTiles` |
| Typing in the search box | `RenderAppList` |

Because everything is rebuilt, event handlers capture plain indices (group
`gi`, tile `ti`) into `g_layout` rather than references. An index is valid
until the next render, and every change that could invalidate one also
renders.

**`Commit`** is the one way to change the layout: it saves `layout.json`, then
calls `ScheduleRender`, which queues `RenderTiles` on the dispatcher at low
priority so the handler that made the change finishes before its element is
destroyed. During a drag, `Commit` only sets `g_renderPending`, and
`FinishDrag` renders when the drag ends. Renaming a group is the one edit that
saves without rendering.



## Layout model and persistence

```cpp
Layout { int columns; vector<Group> groups; }   // columns: 1 to 4
Group  { wstring name; int column; vector<Tile> tiles; }
Tile   { wstring id; int size; bool live; }     // size: 0 Small, 1 Medium, 2 Wide, 3 Large
```

A tile's id is either:

- an AppsFolder parsing name, an AUMID for packaged apps, launched as
  `shell:AppsFolder\<id>`
- `rss:` followed by a feed URL, for an RSS tile

Groups are one flat list. Each names its group column, and their order in the
list is their order within a column.

`layout.json` mirrors the structs:

```json
{
  "version": 1,
  "columns": 2,
  "groups": [
    {
      "name": "Life at a glance",
      "column": 0,
      "tiles": [
        { "id": "MSEdge", "size": 2, "live": true },
        { "id": "rss:https://example.com/feed.xml", "size": 1, "live": true }
      ]
    }
  ]
}
```

- `SaveLayout` drops empty groups before writing, as Windows 10 did.
- `LoadLayout` clamps `columns` and `size`, and returns false when the file is
  missing or does not parse. `version` is written but not yet read.
- `SeedLayout` runs from `ApplyPendingApps` when there is still no layout once
  apps are known, because it picks from installed apps: a fixed list of
  well-known ids, topped up alphabetically to 6 tiles.



## Apps and launching

`EnumerateApps` runs on the worker. It walks `FOLDERID_AppsFolder` and keeps
each item's display name, its parsing name as the id, and a 48px icon from
`IShellItemImageFactory`, converted to premultiplied alpha. The list is sorted
by name and enumerated once per load, so apps installed later appear only
after Start or Windhawk restarts.

`Launch` takes either an AppsFolder id or a shell target with a scheme
(`ms-settings:`, `shell:Personal`), and opens it with `ShellExecuteW`. The rail
uses `LockWorkStation`, `SetSuspendState` and `shutdown.exe` for its menus.
`g_names` maps ids to names, and `g_icons` maps ids to bitmaps, for the tiles.



## Drag and drop

Dragging uses XAML's own drag and drop, with the mod's state on the side:

1. **Start.** `EnableDrag` watches the pointer and calls `StartDragAsync` once
   it has moved 12px while pressed. It sets `g_dragActive`, which pauses
   rendering.
2. **Describe.** The element's `DragStarting` handler fills the global
   `g_drag`: an app row sets `App` and the app id, a tile sets `TileItem` and
   its indices, a drag handle sets `GroupItem` and the group index. The
   `DataPackage` gets placeholder text only, because reading it back is async.
3. **Accept.** `AcceptDrag` makes a panel accept any drag while `g_drag` is
   set.
4. **Drop.** The drop target decides what happens:

   | Dropped on | Calls | Result |
   | --- | --- | --- |
   | a tile | `DropAt(gi, ti)` | Tile or app inserted before it; a group moves in front of its group |
   | a group header or the empty part of a group | `DropAt(gi, INT_MAX)` | Tile or app appended; a group moves in front |
   | a new group zone | `DropInNewGroup(column)` | A new group at the end of that column; a group moves there |

   Both call `Commit`, which defers the render because the drag is still
   active.
5. **Finish.** When `StartDragAsync` completes, `FinishDrag` clears `g_drag`
   and runs the deferred render. `OnFlipTick` also finishes any drag older
   than 15s, in case XAML never reports one.



## Live tiles

### Worker side: collecting

`PollLiveData` builds a new `LiveSnapshot` every 10s:

- **`apps`**, by app id, from `ReadNotifications`. It opens `wpndatabase.db`
  read-only through the system `winsqlite3.dll`, selects unexpired `tile`,
  `badge` and `toast` rows newest first, and parses each payload:
  - `tile`: `ParseTilePayload` turns each `<binding>` into a `LiveBinding` for
    its tile size (`TemplateSize` maps adaptive and legacy template names),
    keeping up to 5 per size. Text, inline images, groups and subgroups
    become `LiveNode`s; background and peek images are kept separately.
  - `badge`: the newest value only.
  - `toast`: `ParseToastPayload` keeps the first two texts and an image, up
    to 3 per app id.
- **`feeds`**, by URL, for each URL in `g_feedUrls`. `FetchFeed` downloads
  with WinHTTP and parses RSS or Atom with `Windows.Data.Xml.Dom`, keeping 5
  items. A feed is refetched after 15 minutes; otherwise the previous copy is
  reused.

The snapshot is published only when its signature (badge values, queue
lengths, toast arrival times, feed sizes and first headlines) differs from the
last one, so an unchanged poll does not redraw anything.

### UI side: faces and flipping

`BuildTile` makes the static face (icon and label) and passes it to
`AttachLiveFaces`, which asks `BuildLiveFaces` for the live faces. The first
source that has content wins:

1. **RSS tile:** one feed face per item, each with its link.
2. **Tile notifications for this tile's size:** one face per binding, each
   preceded by a face of its peek image when it has one.
3. **A toast** (not on Small tiles): the static face, then a face with the
   newest toast. `LatestToast` also searches other ids in the same package,
   since some apps post toasts under per-feature ids.
4. **Nothing:** the tile keeps its static face.

A tile with live tile turned off skips this and shows no badge.

The faces are stacked in a clipped host, and a `FlipState` is registered in
`g_flips`. `OnFlipTick` runs every second and flips each tile whose time has
come: `Flip` slides the current face up and out and the next one up into
place over 700ms, and the tile's next flip is set 6 to 10s later. Tapping a
feed tile opens the link of the face currently showing.

`MakeBadge` shows a count, capped at 99+, or a glyph for a named badge value.



## Theme and motion

- **Theme.** `IsDarkMode` reads the app background colour from `UISettings`.
  `ApplyTheme` sets `g_root`'s requested theme and the tint colour.
- **Tiles** always request the dark theme and use the `AccentDark1` colour at
  90% opacity, so their text stays white in both themes.
- **Hover highlight** (`AddHover`) swaps a panel's background for a translucent
  overlay while the pointer is over it.
- **Tilt** (`AddTilt`) sets the tile's composition visual `TransformMatrix`
  from where it was pressed, and resets it on release.
- **Entrance animation** (`PlayEntrance`) raises and fades in each group
  column, 40ms apart. The `Activated` handler set up in `Inject` plays it only
  after Start has been out of focus for more than 1s.



## Constants

| Constant | Value | Meaning |
| --- | --- | --- |
| `kCell` | 52px | One cell; a Small tile is 48px plus 2px margin each side |
| `kGroupCells` | 6 | Cells across a group |
| `kSpanCols`, `kSpanRows` | 1x1, 2x2, 4x2, 4x4 | Small, Medium, Wide, Large |
| `kRailWidth` | 48px | Left rail |
| `kListWidth` | 280px | All apps list |
| `kStartHeight` | 680px | Height of Start |
| `kIconPx` | 48px | Icon size requested from the shell |
| `kTileQueueMax` | 5 | Tile notifications kept per size |
| `kToastsMax` | 3 | Toasts kept per app id |
| `kFeedRefreshMs` | 15 minutes | Feed refetch interval |

Timings that are not named constants: injection check 2s and live poll 10s
(`Wh_ModInit`), flip timer 1s and flips every 6 to 10s (`OnFlipTick`), drag
threshold 12px (`EnableDrag`), drag timeout 15s (`OnFlipTick`).



## Build and deploy

`scripts/deploy.ps1` compiles the file with Windhawk's own clang and flags,
stages the DLL in `C:\ProgramData\MetrologyStartMenu\staging`, and starts the
`MetrologyStartMenu-Deploy` scheduled task. The task runs an admin-only copy
of `scripts/install.ps1`, which copies the DLL into Windhawk's mods folder,
registers it under `HKLM\SOFTWARE\Windhawk\Engine\Mods`, and restarts
Windhawk. `scripts/setup-dev-deploy.ps1` creates the task once. `CLAUDE.md`
has the commands and how to verify a deploy.



## Where to change what

| To change | Start at |
| --- | --- |
| What a tile looks like | `BuildTile` |
| What a group or its header looks like | `BuildGroup` |
| A tile's right-click menu | `BuildTile` |
| The tile area menu | `BuildTileArea` |
| An app row or the app menu | `BuildAppRow` |
| Rail buttons, account or power menu | `BuildRail` |
| What a drop does | `DropAt`, `DropInNewGroup` |
| Which live faces a tile gets, and their order | `BuildLiveFaces` |
| How adaptive tile content renders | `RenderLiveNodes`, `StyleText` |
| Which notifications are read | `ReadNotifications` |
| Feed parsing | `FetchFeed` |
| Fields saved in `layout.json` | `Tile`/`Group`/`Layout`, `SaveLayout`, `LoadLayout` |
| The first layout | `SeedLayout` |
| Colours and backdrop | `ApplyTheme`, `BuildBackdrop` |
| Where the mod attaches to Start | `FindFrameRoot`, `Inject` |
| Poll and injection intervals | the worker loop in `Wh_ModInit` |
