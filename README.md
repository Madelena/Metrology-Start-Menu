# Metrology Start Menu for Windhawk

A [Windhawk](https://windhawk.net) mod that turns the Windows 11 Start menu
into a Windows 10 style Start menu.

> [!NOTE]
> **A word from Madelena**: Obviously I can't write C# 😅 and so I want to be clear that this is mostly authored by Claude. I only decide on the user experience, design, and product goals, and I use basic code maintenance best practices to ensure every update is traceable. Claude Fable was used for the code architecture, security, and performance audits.

This is not a reskin of the Windows 11 Pinned grid. The mod builds its own Start
layout:

- **Tile groups:** name them, arrange them in up to 6 columns (as many as
  fit on the screen), and drag them to reorder.
- **Four tile sizes:** Small, Medium, Wide and Large.
- **Drag and drop:** move tiles within or between groups, drop a tile on
  empty space to start a new group, or drag an app from All apps to pin it.
- **Live tiles:**
  - Apps that still send tile updates, such as Wino Mail, show their own
    tile content.
  - Other apps show their latest notification and their badge count.
- **RSS and Atom tiles:** the tile cycles through a feed's headlines, and
  clicking it opens the current headline.
- **Jump Lists** in the tile and app menus, and any entry, a file or a task
  such as New private window, pinned as a tile of its own.
- **An All apps list** with search and a letter jump grid.
- **A left rail** with Lock, Sign out, Documents, Pictures, Settings and Power.
- **Light and dark themes** that follow Windows, using your accent colour.
- **Layout files:** export your groups, tiles and appearance to a file, and
  import one on this PC or another, from Customize Start. Windows 11's
  Pinned list and Windows 10's tile groups, from its Start on this PC
  (ExplorerPatcher) or a `LayoutModification.xml`, import there too.
- **Windows 10 motion:** tiles tilt when pressed and animate in when Start
  opens.

> **Status: early and personal.** Tested only on Windows 11 build 26300 (x64)
> with Windhawk 1.7. Microsoft changes Start often, and an update can break
> the mod. If it does, disable the mod in Windhawk and Start returns to
> normal.

## Install

### The simple way, in Windhawk's editor

1. Install [Windhawk](https://windhawk.net).
2. In Windhawk, choose **Create a new mod**.
3. Replace all the text with the contents of `metrology-start-menu.wh.cpp`.
4. Click **Compile Mod**, then **Exit Editing Mode**.
5. Open Start. The first time, it asks where your tiles come from: Windows
   11's pinned apps, Windows 10's tile groups, a Metrology layout file, or a
   "Life at a glance" template of a few common apps.

### From a clone, with the deploy script

For working on the mod. Requires Windhawk in its default location.

```powershell
git clone https://github.com/Madelena/Metrology-Start-Menu
cd Metrology-Start-Menu
.\scripts\setup-dev-deploy.ps1    # once: one admin prompt
.\scripts\deploy.ps1              # build and install, no prompt
```

`setup-dev-deploy.ps1` registers a scheduled task named
`MetrologyStartMenu-Deploy`. The task runs a fixed installer, kept in an
admin-only folder, with admin rights. That installer can only replace this
mod's DLL. It always loads the mod into Start and never anywhere else. To
undo the setup, delete the task and the folder:

```powershell
Unregister-ScheduledTask MetrologyStartMenu-Deploy -Confirm:$false
Remove-Item C:\ProgramData\MetrologyStartMenu -Recurse   # run as admin
```

## Use

- **Pin:** right-click an app in the list and choose **Pin to Start**, or drag
  it onto the tiles.
- **Resize, unpin, or turn a live tile off:** right-click the tile.
- **Rename a tile, or change its icon, live content or how the pictures on
  it are shaded:** right-click it and choose **Customize...**.
- **Rename a group:** click its name.
- **Move a group:** drag the grip at the right of its name.
- **Change the theme, tile style, tile blur, tile backplate, background,
  icon style, live tile animation, number of columns or tiles per group:**
  right-click an empty part of the tile area and choose **Customize...**.
  These are set in Start, not on the mod's Windhawk Settings tab, which
  keeps the finer settings in five sections: Live tiles, Dimensions (font
  sizes and weights included), Start position, Full screen mode and
  Troubleshooting.
- **Turn full screen on or off, or add an RSS tile:** right-click an empty
  part of the tile area.

Your layout is saved in `%LOCALAPPDATA%\MetrologyStartMenu\layout.json`.
To report a bug, turn on **Write a log file** under Troubleshooting on the
mod's Settings tab. The log is kept in
`C:\ProgramData\Windhawk\Engine\ModsWritable\mod-storage\metrology-start-menu\<your SID>\start.log`,
readable only by you, and is removed with the mod.

## Develop

Open the folder in VS Code and install the recommended clangd extension. It
uses Windhawk's own clangd, so headers and errors match the real build.

| Task | What it does |
| --- | --- |
| **Build mod** | Compiles with Windhawk's compiler and shows errors in Problems. |
| **Deploy mod** | Builds, installs, and restarts Windhawk (Ctrl+Shift+B). |
| **Tail mod log** | Follows the mod's log. |

Report bugs and suggest features in GitHub Issues.

## License

MIT. See [LICENSE](LICENSE).
