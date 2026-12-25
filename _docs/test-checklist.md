# Manual test checklist

The pass a person makes at the machine after a deploy, about ten minutes. It
covers what the unit tests and `scripts\smoke.ps1` cannot see: the UI, input
and Start's lifecycle. Terms are the glossary's (`_docs/glossary.md`).

Before starting:

```powershell
.\scripts\test.ps1     # unit tests and goldens pass
.\scripts\deploy.ps1   # build and install
.\scripts\smoke.ps1    # the new build is loaded and came up clean
```

Keep the log open in a second window while you go, and stop at the first
`failed` or `threw` line you did not expect. It needs the Write a log file
setting on:

```powershell
Get-Content "$env:ProgramData\Windhawk\Engine\ModsWritable\mod-storage\metrology-start-menu\$([Security.Principal.WindowsIdentity]::GetCurrent().User.Value)\start.log" -Tail 20 -Wait
```

`smoke.ps1` has already copied `layout.json` to a backup beside it. If a step
below damages the layout, close Start, copy the backup over
`%LOCALAPPDATA%\MetrologyStartMenu\layout.json` and deploy again.


## 1. Opening (1 min)

- [ ] Press the Windows key. Start opens with the rail, the All apps list and
      the tile groups, at its Start position, with no flash of Windows' own
      Start.
- [ ] Right after a deploy, with a Start taller than Windows' own (resize
      it up first), open Start: it is whole, not cut off at the top and
      bottom. If it is shorter than its layout, the log has a `[place]`
      line naming what held FrameRoot back.
- [ ] Press the Windows key again. Start closes. Open and close it five times
      quickly: it never sticks open, half drawn or blank.
- [ ] Click a tile. Its app launches and Start closes.
- [ ] Open Start and click the desktop. Start closes.


## 2. Dragging with the mouse (1 min)

- [ ] Drag a tile to another cell of its group. The other tiles make room as
      the pointer moves, and the tile lands where the preview showed.
- [ ] Drag a tile into another group, then into the empty space below the
      last group: a new group appears and takes it.
- [ ] Drag a group by the drag handle at the right of its header to another
      group column. It lands there and the other groups close up.
- [ ] Click a group name and type a new one. It is edited in place and kept.
- [ ] Click a tile without moving the mouse. It launches the app and does not
      start a drag.
- [ ] Drag an app row from the All apps list onto the tile area. It becomes a
      tile there.


## 3. Dragging by touch (1 min, on a touch screen)

- [ ] Hold a finger on a tile until it lifts, then move it to another cell.
      It follows the finger and lands.
- [ ] Hold a finger on a tile and let go without moving. The tile menu opens.
- [ ] Hold a group's drag handle and drag the group to another column.
- [ ] Swipe up and down over the tiles. The tile area scrolls and no tile is
      picked up.


## 4. Menus (1 min)

- [ ] Right-click an app tile. The tile menu opens inside Start's frame, not
      clipped at its edge. Resize the tile to Small, Medium, Wide and Large
      from it; the neighbors rearrange each time.
- [ ] On a Store app tile at Start's right edge, open More, then Uninstall.
      The confirmation opens in full, not clipped. Do not confirm. Repeat
      with Start at its narrowest: one group column, the All apps list
      hidden.
- [ ] From the tile menu, pin the app to the taskbar and unpin it again. The
      taskbar follows both times.
- [ ] Unpin a tile from Start, then pin the same app back from its app row's
      menu in the All apps list.
- [ ] Right-click Word or Notepad, then a Store app with a Jump List, such as
      Photos or Terminal. Files show their file type's icon, folders a
      folder, and tasks their own icons, in color and sharp. Every name reads
      as the taskbar's Jump List shows it: no GUID, no `ms-resource:` text.
- [ ] Turn off Settings > Personalization > Start > "Show recent items in
      Jump Lists and File Explorer" and right-click the same tile at once.
      Only Tasks show, as on the taskbar, and Recent files faces go blank on
      the next opening. Turn it back on: the recent items return. If nothing
      changes, send the mod log's `[trackdocs]` lines (#99).
- [ ] Right-click Phone Link, Wino Mail and Discord. No entry shows the
      app's id or its exe name; entries the mod cannot name are left out.
      Send the mod log's `[jumpname]` lines for them, which list each
      link's property keys (#116).
- [ ] In a tile's Jump List, right-click a recent file. If a small menu with
      Pin to Start opens, pin it; if not, send the mod log's `[jumppin]`
      lines. Then open the tile's More: Pin a recent file... and Pin a
      task... show, the Jump List ends without a Pin item, and Pin a task...
      pins a task such as New window. Each lands as a Medium tile at the end
      of the tile's group, named as in the Jump List, with the entry's icon
      and the app's icon in its branding row. An app whose Jump List has no
      tasks has no Pin a task... in its More, in the tile or app menu.
- [ ] Click both new tiles: the file opens in the app it came from, the task
      runs. If the task does not, send the mod log's `[jumppin]` lines: a
      "refused" line means the check that the task is its app's was too
      strict for it. Restart Start (redeploy) and click them again. More > Open file
      location on the file's tile shows the file in File Explorer.
- [ ] Rename or move that file, then reopen Start: its tile is dimmed, its
      tooltip ends "(not found)" and a click does nothing. Put it back and
      reopen Start: the tile is whole again.
- [ ] Right-click the empty tile area. The tile area menu opens with
      Customize, Full screen (unchecked) and the Add tile items.
- [ ] Click the account button and the power button on the rail, once each.
      Each menu opens on a single click and stays open until you pick an item
      or click away. Do not pick Sign out, Shut down or Restart.
- [ ] The power menu lists Sleep, Shut down and Restart, with Hibernate when
      Control Panel's "Show in Power menu" has it, and Update and shut down
      and Update and restart while Windows Update waits on a restart. The log's
      `[rail]` lines say whether it is Windows' own menu and, if not, why.
- [ ] Click a folder button on the rail, such as Settings. It opens and Start
      closes.


## 5. Dialogs (1.5 min)

- [ ] Tile area menu, Customize: Customize Start opens over a dimmed Start.
      Change Theme, Tile style and Background; each shows on Start at once.
      In Fluent, the rail buttons' hover highlight is a 40px rounded square
      inset 4px from the rail's sides, and the account picture is whole; in
      Metro it fills the rail's width.
      Press Cancel: everything goes back.
- [ ] Customize Start shows Appearance (Theme, Tile style, Tile blur,
      Tile backplate, Background, Icon style, Live tile animation), Layout
      (Group columns, Tiles per group), Layout file (Export layout, Import
      layout, Reset) and More settings (the two Windows settings
      rows) headings.
- [ ] Customize Start, Export layout: Export... opens a save picker in
      Documents offering "Metrology layout.json"; save, and the row says
      where it went. Reset..., then Reset: the welcome screen
      opens over the layout; Start with Life at a glance leaves the
      template's groups, the appearance unchanged. Import..., pick the
      file: the Import layout dialog counts its groups and tiles; Replace
      my layout, Import: the old groups and appearance are back, and
      layout.json matches the exported file apart from key order. Import it
      again with Add its groups: no tile is added twice.
- [ ] Customize Start, Import..., pick a file that is not a layout, such as
      `{}` or a package.json: the row says so, and Customize Start stays
      open. Pick a layout whose apps are all missing here: the row says it
      holds no app installed on this PC.
- [ ] Customize Start, type a bad path in Background picture, then
      Import..., pick a layout: Customize Start stays open with the path's
      error, and no Import layout dialog opens. The same for Start
      over...
- [ ] Customize Start, Import..., and while its picker is open, Export...:
      it is greyed out.
- [ ] Remove layout.json (smoke.ps1 backs it up) and open Start: the
      welcome screen shows its four choices, the Windows 10 one greyed out
      with "Looking" until it is read, then enabled, or greyed with the
      reason. Choosing Windows 11 greys it with "Reading" until its pins
      are read. Each choice, from a fresh start,
      makes a layout and saves it: Windows 11's pins as one Pinned group;
      Windows 10's tile grid at its sizes and places; a layout file with its
      appearance; the template. Escape on the welcome screen applies the
      template. Pick a file that is not a layout, or `{}`, from Open a
      Metrology layout file: the error shows and the choices stay.
- [ ] Write "not json" to layout.json and open Start: it is kept as
      layout.bad.json and the welcome screen shows.
- [ ] Reset, then Escape on the welcome screen: the layout is as it
      was.
- [ ] Reset, Import from Windows 11 Start: within a few seconds the
      groups become one Pinned group of Medium tiles in Windows' Pinned
      order. The log's `[import]` lines name the pins left out, and list
      Start's item lists.
- [ ] Reset, Import from Windows 10 Start, on a PC where
      ExplorerPatcher's Windows 10 Start has tiles: the groups take their
      group columns, each tile at its size and place as Windows 10 showed
      them. The log's `[import]` line for the tile grid lists no other tile
      fields. On a PC without one, the choice is greyed out and says why.
- [ ] Customize Start, Import..., pick a `LayoutModification.xml` from
      Windows 10's `Export-StartLayout`: its groups import with their names,
      tile sizes and places, the groups taking the group columns in turn;
      desktop app tiles map to the right apps.
- [ ] Customize Start, Background: pick Wallpaper. Start shows the desktop
      wallpaper sharp, under the tint, lined up with the desktop around it
      with no seam at its edges. Resize Start and move it with the Start
      position settings: it stays lined up. Try Fill, Fit, Stretch, Tile,
      Center and Span (Settings > Personalization > Background), a solid
      color, and a second monitor with another wallpaper; change the
      wallpaper and reopen Start: the new one shows, replacing the old one
      with no flash of flat color. Open Start on the second monitor: its
      own wallpaper shows within a moment, without moving or resizing
      Start. Pick Wallpaper with Transparency effects off: until it shows,
      Start is flat color, not untinted acrylic.
- [ ] Customize Start, Background, Shade: with Picture or Wallpaper, turn
      it off: the background shows untinted, in light and dark. Turn it on:
      the tint is back. Turn it off and press Cancel: the tint is back. With
      Acrylic, Mica or Flat color the switch is greyed out.
- [ ] Open Customize Start again, move the Group columns slider, press OK.
      The column count stays after Start is closed and opened.
- [ ] Customize Start, Tile blur: dimmed and untouchable in Metro, and
      Tab skips its switch, as it does Background picture's box unless
      Background is Picture. In Fluent, with Background Picture, turn it
      on: the picture behind every tile blurs at once, inside its rounded
      corners, and Start still opens quickly. Press a tile: it tilts with its blur. Drag a tile: it moves
      with its blur and drops cleanly. With 3D flip, a turning live tile's
      card carries the blur, leaving no flat square behind. Press Cancel:
      the tiles are sharp again. Turn it on and press OK: it stays after
      Start is closed and opened. With Background Acrylic, turn Windows'
      Transparency effects off: the tiles go sharp; pick Background
      Picture: they blur again. Repeat the opening and flip checks with a
      full layout in both Slide and 3D flip: no black or fill-only tiles,
      and no slower to the eye than with Tile blur off.
- [ ] Customize Start, Tile backplate: dimmed and untouchable in Metro.
      In Fluent, with Background Picture or Wallpaper, turn it on: every
      tile darkens behind its icon in the dark theme and lightens in the
      light theme, at once, and the picture shows through less. Turn Tile
      blur on too: the blur shows under the backplate. Live faces with a
      picture, such as feed and gallery faces, look as before; faces
      without one show the backplate. Press, drag and 3D flip a tile: the
      backplate moves and turns with it. Press Cancel: the tiles are as
      before. Turn it on and press OK: it stays after Start is closed and
      opened. Switch to Metro: tiles look as before.
- [ ] Customize Start, Live tile animation: pick the other one; live tiles
      flip the new way at once. Press Cancel: they flip the old way again.
- [ ] Customize Start, Tiles per group: pick 4 Medium tiles; the groups
      widen and their tiles reflow at once. Pick 3 again: every tile is back
      exactly where it was. Pick 4 and press Cancel: same. Pick 4 and press
      OK: groups stay 8 cells after Start is closed and opened.
- [ ] After updating from 0.18.0 or earlier: live tiles keep the animation
      and groups keep the width the old Windhawk settings had.
- [ ] Windhawk's Settings tab shows the Live tiles, Dimensions, Start
      position and Full screen mode sections, and no Live tile animation or
      Tiles per group. Values set before the sections existed, such as a
      fixed Start position, still apply before the page is saved.
- [ ] After updating, with no font size or weight saved on the Settings
      tab: tile names, live faces and the All apps list look exactly as
      before, and group names only a size larger (14px, was 13), rows and
      groups at the same heights and spacing.
- [ ] Dimensions, Tile name font size: set 20 with Start open. Tile names
      grow at once, on static faces and in live faces' branding rows, the
      row taller so the name is not cut, and live face text stays above it.
      Set 12 again: as before.
- [ ] Dimensions, Live face heading font size: set 24. Feed, toast,
      calendar, note, Now playing, recent file and Steam headlines and Large
      tile headings grow; captions and descriptions do not. Set 15 again: as
      before.
- [ ] Dimensions, Live face text font size: set 18. Captions, descriptions
      and note text grow, headlines do not; a feed face with Show
      description keeps whole description lines. Set 12 again: as before.
- [ ] Dimensions, Group name font size: set 24. Group names grow, are not
      cut, and groups move apart to make room; drag a tile and a group, and
      drops land where the insert bar shows. Set 14 again: as before.
- [ ] Dimensions, All apps list font size: set 20. App names, letter
      headers and the Recently added and Most used titles grow, rows grow
      taller, hover highlights follow the rows, and the jump grid scrolls
      to the right letter. Repeat in full screen mode's All apps view. Set
      14 again: as before.
- [ ] Each font size setting typed as 2 or 50 reads as 8 or 32.
- [ ] Dimensions, Tile name font weight: set Bold with Start open. Tile
      names turn bold at once, on static faces and in live faces' branding
      rows. Set Regular again: as before.
- [ ] Dimensions, Live face heading font weight: set Bold. Feed, toast,
      note and Steam headlines and bold note text turn bold, a Large tile's
      heading Semibold, captions and descriptions stay Regular. Set Semibold
      again: as before.
- [ ] Dimensions, Live face text font weight: set Semibold. Captions,
      descriptions and note text turn semibold, headlines stay as they are.
      Set Regular again: as before.
- [ ] Dimensions, Group name font weight: set Semibold. Group names turn
      semibold, also while one is being edited. Set Regular again: as
      before.
- [ ] Dimensions, All apps list font weight: set Bold. App names turn bold
      in the list and in full screen mode's All apps view; letter headers
      and the Recently added and Most used titles keep their weight. Set
      Regular again: as before.
- [ ] In Customize Start, change Theme, then press Open on Windows Start
      settings: Settings > Personalization > Start opens and Start closes.
      Open Start: Customize Start is still open with the new Theme showing.
      Press Cancel: the Theme goes back.
- [ ] Customize Start, Open on Windows color settings: Settings >
      Personalization > Colors opens and Start closes.
- [ ] Each label listed under Windows Start settings and Windows color
      settings matches the words Settings uses on this build.
- [ ] Tile menu, Customize: Customize tile opens with the tile preview. Type a
      new name; the preview and the tile follow. Turn Show live tile content
      off and on. Press OK.
- [ ] Customize tile opens on Destination for every kind of tile: an app
      tile names its app and its package or exe, a Steam tile its
      steam:// link, a gallery tile its folder, a
      Jump List tile its file or task. A website tile's Link is there, and a
      new link still works.
- [ ] On an RSS tile, Destination, Opens: The headline shown, then click a
      headline face: its item opens. Set The site and click a headline face:
      the feed's site opens. Either way the icon face opens the site, not the
      feed's XML.
- [ ] In Customize tile, open the Tile size and Size dropdowns. Each list
      opens under its row and is not cut off by Start's frame.
- [ ] In Customize tile, Add source, RSS feed: type a feed address and press
      OK. Open the dialog again and Remove it.
- [ ] Press Escape in a dialog, and click the dimmed area of another. Both
      close without saving.


## 6. Live tiles and website tiles (1.5 min)

- [ ] Leave Start open for half a minute over a tile with live content (an
      RSS tile, a calendar, or an app with notifications). It flips between
      its faces, and no tile shows a blank face.
- [ ] Tile area menu, Add RSS feed tile: type a feed address. The
      tile appears and shows a headline within a refresh. Click the headline:
      it opens in the browser.
- [ ] Tile area menu, Add website tile: type a site, for example
      `example.com`. The tile appears with the host as its name, then takes
      the site's name and icon within a few seconds. Click it: the page
      opens.
- [ ] Play music or a video in any app with a tile. Its tile shows the track
      (Now playing) and goes back when playback stops.
- [ ] Customize the RSS tile and open Tile shade: its four rows are dimmed
      while it says Auto. Pick Custom: the rows enable, Darken checked at
      45%, and the preview's headline faces darken. Check and uncheck each
      of Darken, Gradient, Accent color and Blur, and drag each slider: the
      preview follows at once, each effect alone and stacked, the drag
      stays smooth, and an unchecked effect's slider dims. Recheck one: its
      strength is as it was. Press Cancel: the tile is back on Auto,
      looking as before.
- [ ] Custom with everything unchecked shows the picture bare. Press OK,
      reopen Customize tile: Custom, with the same checks and strengths.
- [ ] On Gradient, check headlines at the top of a face (RSS, toasts,
      Recent files' names) are still readable over the clear top.
- [ ] On Blur at 50%, compare a Medium Steam tile's play stats face with the
      game's `library_hero_blur.jpg`: the face is blurred, not blank or
      black, and about as strong; 100% is stronger, 0% not blurred.
- [ ] Set an RSS tile's Size to Fit tile with no custom icon and pick
      Custom: the globe is not shaded. Give it a custom icon from a URL:
      the shade shows only once the icon has loaded.
- [ ] Unpin the tiles you added.


## 7. All apps and search (1 min)

- [ ] Scroll the All apps list. Click a letter header: the jump grid opens,
      the list shrinking slightly as it fades and the grid growing into
      place as it fades in; pick a letter and the grid zooms away as the
      list zooms back in, already at that letter, with no jump or flicker.
- [ ] Open the jump grid and click its background: it zooms back the same
      way. Open it from a letter header and press Escape: it closes and
      Start stays open. Open it, click inside the search box, and press
      Escape: it closes. Open and close it fast: a click during the zoom lands on the
      view opening.
- [ ] With Windows' Animation effects off (Settings > Accessibility >
      Visual effects), the jump grid only fades, with no zoom.
- [ ] Click the hamburger button. The list slides away and Start narrows;
      click it again and the list slides back. Windows' own All apps option
      in Settings > Personalization > Start does not change, and changing it
      there does not show or hide the list.
- [ ] Type in the "Type here to search" box. The list filters as you type,
      and Enter launches the first match.
- [ ] Open Start and just start typing. Windows' search opens, centered
      across Start with its panel's bottom on Start's bottom edge, not
      somewhere else on the screen.
- [ ] Press Escape in search, then the Windows key. Start opens as before.


## 8. Resizing and full screen (1 min)

- [ ] Move the pointer over Start's top and free side edges. It shows resize
      arrows. Drag the top edge up and down: Start's height follows and the
      opposite edge stays still.
- [ ] Drag a side grip outward and inward. Group columns are added and
      removed as they fit.
- [ ] Close and open Start. It keeps the size you left it.
- [ ] Right-click the empty tile area and choose Full screen. Start covers the
      screen above the taskbar; the rail starts with its Pinned tiles and All
      apps buttons, with no hamburger button, and they switch views; there
      are no resize grips.
- [ ] In full screen, click All apps: the tiles slide up and out of the top
      as All apps slides up from below, with no gap between them, nothing
      over the rail and no flash. Click Pinned tiles: the reverse. Click
      the other button mid-slide: it reverses from where it is. After each
      slide, scroll, click and drag on the page shown: all work. With
      Animation effects off, the switch is instant.
- [ ] Close and open Start: it is still full screen. Right-click an empty
      part of the tile area: Full screen is checked. Choose it again. Start
      returns to its window and size, and the hamburger button is back and
      toggles the All apps list.


## 9. Disable and enable (1 min)

- [ ] In Windhawk, disable the mod. Press the Windows key: Windows 11's own
      Start shows, complete and usable, and typing still opens search.
- [ ] Enable the mod. Within a few seconds Start shows the mod again, with
      the same layout as before.
- [ ] The log shows `[uninit] done` then `init` and `[inject] done`, with no
      `failed` or `threw` line between them.
- [ ] `Get-Process StartMenuExperienceHost` shows the same process id as
      before the disable: Start did not crash on the way.


## When something fails

Note the step, copy the last 40 lines of the log, and check whether Start's
process restarted (`Get-Process StartMenuExperienceHost | Select Id, StartTime`).
CLAUDE.md's "XAML traps already hit" lists the causes found so far for most
of these steps.
