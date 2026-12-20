# Windows 10 Start menu with Live Tiles, as a Windhawk mod

> **Status (2026-12-17, v0.5.0):** build steps 1 to 6 are done.
>
> Where the result differs from this plan:
> - **No explorer.exe data provider and no shared memory.** The spike showed
>   that Start is not an AppContainer process, so the mod reads the
>   notification database and fetches feeds itself, from a worker thread
>   inside Start.
> - **Storage:** the layout is a JSON file in
>   `%LOCALAPPDATA%\MetrologyStartMenu`, not chunked Windhawk mod storage.
> - **Deploy:** builds are installed by `scripts/deploy.ps1` through a
>   scheduled task, not pasted into Windhawk.
> - **Not built yet:** importing `LayoutModification.xml`.
> - **Touch dragging** is press and hold, then move, as in Windows 10, not
>   XAML's `CanDrag`, whose threshold started drags on clicks.
>
> CLAUDE.md records what was learned along the way.


## Context
Madelena wants the real Windows 10 Start menu on Windows 11, not a reskin: several named tile groups laid out in several columns, tiles in Small, Medium, Wide and Large sizes, and drag and drop to arrange them. Tiles should also be "live", showing new notifications from their app or an RSS feed.

The Start Menu Styler mod's Windows10 theme only moves Windows 11's uniform Pinned grid around, so restyling cannot get there. Two existing mods show that a mod can add its own UI instead:
- DanRotaru's **Start Menu Groups** mod injects new XAML (`VariableSizedWrapGrid`, flyouts) into `StartMenuExperienceHost.exe`, next to the Pinned list, which it can hide. It launches apps through `shell:AppsFolder` and `IApplicationActivationManager`, and saves its layout in Windhawk mod storage. It also loads into `explorer.exe`, because the Start process cannot host a settings window.
- m417z's **Start Menu Styler** watches the visual tree, which is how a mod finds Start's elements by name.

## Approach: a new mod, "Windows 10 Start Tiles"
The mod builds its own UI instead of rearranging Start's, so it depends on Start's layout as little as possible. It needs only one anchor, Start's root content element. It collapses everything Windows puts there and fills the space with its own tree: the All apps list on the left, the tile surface on the right, and the power and user buttons. It is one `.wh.cpp` file with two parts, one per process.

### Part 1: renderer, in `StartMenuExperienceHost.exe`
1. **Find Start's root**, and only that, with the same visual tree watcher technique the Styler and Start Menu Groups use. Collapse its native children, insert the mod's own root `Grid`, and widen the root to make room. If the anchor is missing, do nothing and log why.
1b. **Own All apps list:** enumerate `FOLDERID_AppsFolder` with icons, and show it in a `ListView` grouped by letter in Windows 10 style, with a jump-list of letters. A rail on the left holds the user, Documents, Settings and Power buttons. Power actions use `ExitWindowsEx`/`SetSuspendState`, or `shell:::` verbs.
2. **Tile surface:** a horizontal `ScrollViewer` of group columns. Each group is:
   - an editable header (`TextBox` styled as Windows 10's group title, so a click renames it)
   - a `VariableSizedWrapGrid` with 6 columns of 50px cells and a 4px gap. Small is 1x1, Medium 2x2, Wide 4x2, Large 4x4.
3. **Tiles:** square corners, accent or app colour fill, icon, and a label. A right-click `MenuFlyout` offers Resize (4 sizes), Unpin, Live tile on/off, Set RSS feed, and Open file location.
4. **Drag and drop** with XAML `CanDrag`/`AllowDrop`:
   - reorder tiles within a group, or move them across groups
   - drag a group header to reorder groups
   - drop a tile on empty space to start a new group
   - drag an app from All apps to pin it
5. **Launching** through `IApplicationActivationManager` for packaged apps and `ShellExecuteExW("shell:AppsFolder\<AUMID>")` for the rest. The Start Menu Groups source is the reference.
6. **Layout persistence:** JSON (groups, then tiles with AUMID, size, position and live settings) in Windhawk mod storage, split into chunks like Start Menu Groups' `startOrder0…`. On first run, seed the layout from the native Pinned list. Optionally, also import a Windows 10 `LayoutModification.xml` or `Export-StartLayout` file.
7. **Live tile faces:** each live tile gets a second face. A `Storyboard` slides between the faces every 6 to 10 seconds with random offsets, like Windows 10's peek. A badge count sits in the corner.

### Part 2: data provider, in `explorer.exe`
Data gathering runs in Explorer, because Start runs sandboxed (AppContainer). It may not be able to open the notification database or the network. Step 1 of the build confirms this.
- **Notification database:** poll `%LOCALAPPDATA%\Microsoft\Windows\Notifications\wpndatabase.db` read-only, through Windows' own `winsqlite3.dll` loaded with `LoadLibrary`, so no SQLite has to be bundled. Rows are joined to `NotificationHandler` to get the AUMID, and each is used according to its `Type`:
  - **`tile`** rows are real live-tile content. Apps that still call `TileUpdateManager`, such as Wino Mail, which ExplorerPatcher's Windows 10 Start shows, still deliver these. Parse the adaptive tile XML and pick the `<binding>` that matches the tile's size (`TileSmall`/`TileMedium`/`TileWide`/`TileLarge`). Render a practical subset: text and its hint-styles, images, groups and subgroups, and peek or background images. Keep the notification queue, up to 5, to cycle through.
  - **`badge`** rows give the count or glyph.
  - **`toast`** rows are the fallback face for apps that publish no tile content: up to 5 recent toasts by default (the Recent toasts setting), newest first, one face each with its title and body; a Large tile lists the 3 newest on one face.
  - The spike step confirms that Windows 11 still stores `tile` rows. ExplorerPatcher's working Windows 10 Start says the platform still delivers them.
- **RSS and Atom:** fetch with WinHTTP on a timer of 15 minutes or more, parse with Windows' `xmllite.dll`, and keep the latest 5 items with their titles and images.
- **Transport to Start:** one named shared-memory section plus an event, created with a DACL that grants `ALL APPLICATION PACKAGES` read access, so the sandboxed Start host can open it. The payload is a small versioned JSON blob, and the renderer re-reads it when the event is signalled.

## Build order: each step leaves something testable
1. **Spike.** Inject one hard-coded `VariableSizedWrapGrid` with 3 tiles into Start, and log three things:
   - whether the Start process can read `wpndatabase.db`
   - whether it can reach the network
   - the `Type` values and a sample `tile` payload found in the database, with Wino Mail installed

   This settles the sandbox and live-tile questions before anything else is built.
2. Group and tile rendering from a hard-coded JSON layout, plus the mod's own All apps list, the left rail, and launching apps.
3. Drag and drop, the resize and unpin menu, renaming groups, and persistence.
4. The Explorer data provider and shared memory, then notification faces and badges.
5. RSS tiles.
6. Visual polish: acrylic background, accent colours, tile press tilt, the open animation, and dark and light themes.

## Files
- Scratch folder: `windows10-start-tiles.wh.cpp`, the mod. Madelena loads it through Windhawk, either with **Create a new mod** and a paste, or as a local mod. Windhawk compiles it.
- The code follows the comment conventions in her global CLAUDE.md: file and function headers, and no em-dashes in comments.

## Verification
- After each step, compile in Windhawk, restart Start with `Stop-Process -Name StartMenuExperienceHost` (it relaunches itself), and read the mod's log in Windhawk.
- Manual checks:
  - Open Start and see the groups.
  - Drag a tile between groups, close and reopen Start, then reboot, and confirm the layout persists.
  - Resize each of the 4 sizes.
  - Launch both a packaged app and a Win32 app.
  - Pin Wino Mail, receive a mail, and see its native tile content appear.
  - Send a test toast with `New-BurntToastNotification`, or from any app, and see a non-tile app flip to its toast face within one poll interval.
  - Add an RSS feed URL and see the headlines cycle.
- Regression check: disable the mod and confirm the stock Start menu returns intact.

## Risks
- Microsoft keeps redesigning Start, most recently in 26100.8521+. Because the mod builds its own UI on one root anchor, a redesign should at most move that anchor. If the anchor is missing, the mod fails safe and leaves Start untouched.
- Only some apps still send real tile updates, Wino Mail among them. Apps that don't get the toast and badge fallback. The adaptive tile renderer covers a subset of the schema, not all of it.
- The schema of `wpndatabase.db` is undocumented and could change.
- Touch dragging is left out of v1.
