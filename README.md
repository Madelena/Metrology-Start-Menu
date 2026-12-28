# Metrology Start for Windhawk

A faithful re-creation of the Windows 10 style Start menu with Live Tiles, made for [Windhawk](https://windhawk.net) on Windows 11.

![Metrology Start with its tiles flipping to new content, switching from the Metro style to Fluent and back](_docs/images/metrology-start-poster.gif)

> [!NOTE]
> **A word from Madelena**: Obviously I can't write C++ 😅 and so I want to be clear that this is mostly coded by Claude. What I put effort on is the decisions on the user experience, visual design, and product requirements, so that the Start menu looks as beautiful and authentic to the original, if not even better! I use basic code maintenance best practices to ensure every update is traceable. Claude Fable was used for the code architecture, security, and performance audits.
> 
> If you like this project, please consider supporting its maintenance by [sponsoring me](https://github.com/sponsors/Madelena) and [keeping my Claude well fed](https://ko-fi.com/Madelena)!

## Install

1. Install [Windhawk](https://windhawk.net), if you don't have it yet.
2. In Windhawk, open **Explore** and search for [Metrology Start Menu](https://windhawk.net/mods/metrology-start-menu).
3. Select **Details**, then **Install**, and accept the prompt.
4. Open Start, and choose where your tiles come from: the apps pinned in Windows 11, tile groups from Windows 10, a Metrology layout file, or the "Life at a glance" template.
5. Make it yours: right-click an empty part of the tile area and choose **Customize...**.

To go back to the Windows 11 Start menu, turn the mod off in Windhawk.

## Features

### 🧱 Menu layout

- **Tile groups:** Name them, arrange them in up to 6 columns, and drag them to reorder.
- **Four tile sizes:** Resize them to Small, Medium, Wide and Large.
- **Drag and drop:** Move tiles within or between groups, drop one on empty space to start a new group, or drag an app from All apps to pin it.
- **Pin anything that can launch:** Pin Windows desktop apps, Windows Store apps, websites, picture folders, recent files, Jump List tasks, and Steam games.
- **All apps list:** Search and launch apps in your Start menu folder with a letter jump grid and the Recently added and Most used sections. Hide it when you only want tiles.
- **Left rail:** Access your account, the folders you chose in Windows Settings, and power menu quickly.
- **Jump Lists:** Right-click a tile or app to open its recent files and tasks, or pin any of them as a tile of its own, such as a document you're working on or New private window.
- **Fullscreen mode:** Cover the screen entirely with the menu.
- **Phone Link support**: Keep the Phone Link panel on the Windows 11 Start menu on the side.

### 📰 Live tiles

Live content can be customized to show on every tile with data from multiple sources:
- **Notifications and badges:** See an app's own tile content where it still sends any, or its latest notifications, with a badge count, using Windows 11's notifications center data.
- **Now playing:** Show the album art, title and artist of the currently playing song from your music players.
- **RSS and Atom feeds:** Flip through headlines, and have them show pictures or descriptions optionally.
- **Calendars:** Add an ICS calendar for upcoming events.
- **Notes:** Show individual or a folder of Markdown notes with full formatting.
- **Gallery:** Show a picture folder or its subfolders to any app's tile.
- **Steam games:** Show recent news and your play time with game art and logo automatically downloaded from Steam.

### 🎨 Customization

- **Built-in settings**: Customize Metrology Start and its tiles directly through right-click menus and their own settings dialogs.
- **Two tile styles:** Choose from Metro, with square tiles in your accent color, or Fluent, with rounded, translucent tiles.
- **Light and dark themes:** Follow Windows, or pick one.
- **Backgrounds:** Use Acrylic, Mica, a flat color, your wallpaper, or any picture.
- **Your own tiles:** Change a tile's name, icon, icon size and picture shading, or turn every icon into glassy white icons.
- **Size and position:** Drag the edges to resize Start, choose where it opens, or go full screen.
- **Authentic fast and fluid motion:** Tiles tilt when pressed, and flip with the Windows 10 slide or the Windows Phone 3D turn.
- **Fine-tuning:** set tile sizes, gaps, fonts and refresh intervals in Windhawk.

### 🚚 Easy setup and migration

- **From Windows 11:** import your pinned apps the first time you open Start.
- **From Windows 10:** import your tile groups, with their sizes and positions, from a `LayoutModification.xml` or from the Windows 10 Start that ExplorerPatcher runs on this PC.
- **From scratch:** start with "Life at a glance", a template of common apps.
- **Backup and transfer:** export your groups, tiles and appearance to a file, and import it on this PC or another.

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

Your layout is saved as `layout.json` in this mod's folder in Windhawk's storage, `C:\ProgramData\Windhawk\Engine\ModsWritable\mod-storage\metrology-start-menu\<your SID>\data`.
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

### Compile in Windhawk

1. Install [Windhawk](https://windhawk.net).
2. In Windhawk, choose **Create a new mod**.
3. Replace all the text with the contents of `metrology-start-menu.wh.cpp`.
4. Click **Compile Mod**, then **Exit Editing Mode**.
5. Open Start. The first time, it asks where your tiles come from: Windows
   11's pinned apps, Windows 10's tile groups, a Metrology layout file, or a
   "Life at a glance" template of a few common apps.

### Deploy a clone for development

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

## License

MIT. See [LICENSE](LICENSE).
