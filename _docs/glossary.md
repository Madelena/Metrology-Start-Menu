# Glossary

The names to use for the parts of Start, what they do, and the actions on them, in conversation, issues and code comments. If a term is missing or ambiguous, add it here before using it.

Terms marked *(planned, #n)* describe something that does not exist yet; the issue defines it.


## Start as a whole

| Term | Meaning |
| --- | --- |
| **Start** | The whole Start menu window the mod draws, inside Windows' `StartMenuExperienceHost.exe`. |
| **Window frame** | Start's outer edge. Its corners are square in Metro style and rounded in Fluent style. |
| **Window padding** | The space between the window frame and Start's content. |
| **Backdrop** | The material behind everything, set by the Background setting or Customize Start: **Acrylic** (the blurred desktop behind Start), **Mica** (the blurred wallpaper, Windows 11 only; acrylic where Windows lacks it), **Flat color** (no blur) or **Picture** (the background picture). Acrylic and Mica show as flat color while Windows' Transparency effects is off; a picture shows either way. |
| **Background picture** | The picture the Picture backdrop shows, an image file's path or an http(s) URL, set by the Background picture setting or the Background picture row under Background in Customize Start. It fills Start, cropped and centered, refitting as Start resizes, under a tint fixed at an opacity that keeps text readable. A picture that is missing or does not load shows Acrylic until it is chosen again or Start rebuilds its UI. |
| **Tint** | The color layer over the backdrop that follows the theme. |
| **Theme** | Light or dark, set by the Theme setting or Customize Start: **Automatic** follows Windows' app mode; **Light** and **Dark** stay put when Windows' mode changes, though accent changes still apply. |
| **Tile style** | The overall look, set by the Tile style setting or Customize Start: **Metro** (accent-filled tiles with white text, square corners) or **Fluent** (surface-filled tiles with text in the theme's color, rounded corners on tiles and the window frame). |
| **Elevation** | A Fluent tile's lift off the backdrop, as on a Windows 11 card: a soft drop shadow just outside the tile, mostly below it, and a faint 1px stroke along its edge. Metro tiles have none. |
| **Surface color** | A Fluent tile's fill: translucent white, faint in the dark theme and strong in the light one. Live faces show it too; a face with a background image keeps white text. |
| **Dialog** | A card over the middle of Start, lifted by a soft drop shadow, with all of Start dimmed behind it: either a text dialog, where text is typed (Add RSS feed tile, Add gallery tile with Browse buttons and Include subfolders, and Pin a Steam game, whose text filters a list of games to pick from), or a settings dialog (Customize Start, Customize tile). Enter or its primary button applies; Escape, Cancel or a click on the dimmed area cancels. Its corners follow the tile style. It replaced the edit bar, once called the feed bar. |
| **Settings dialog** | A dialog of settings rows, as in Windows 11's Settings, whose body scrolls when Start is short: Customize Start and Customize tile. Every change shows on Start at once; OK saves them to the layout, unless a text box holds text it refuses, which stays open and focused with its error. Cancel, Escape or a click on the dimmed area puts everything back as it was, except a Customize Start choice whose Windhawk setting changed while the dialog was open. |
| **Settings row** | One setting in a settings dialog: its name and description on the left, its control on the right (a switch, checkbox, dropdown, slider, button or text box), or under them for a wide text box. A **settings group** is a row with a chevron that expands to show indented child rows beneath it, collapsed when the dialog opens; a row under a heading such as Appearance belongs to that section. A text box applies on Enter, when it loses focus, or on OK; a tile's name also applies after a pause in typing. |
| **Dropdown** | A settings row's control that shows its choice and opens a list of choices under it, drawn in Start's own tree so the frame edge never clips it. |
| **Tile preview** | The tile being customized, drawn at its size in Customize tile, beside the rows when Start is 840px wide or more and above them otherwise, flipping its live faces and following every change as it is made. |
| **Customize Start** | The settings dialog from Customize... in the tile area menu: Theme, Tile style, Background (a settings group with Background picture, a path or http(s) address with Browse, usable while Background is Picture), Icon style and Group columns (a slider, 1 to 6). Each choice holds until its Windhawk setting next changes. |
| **Customize tile** | The settings dialog from Customize... in the tile menu, with the tile preview. **Appearance:** Name (a text box and Reset, with Show name under it), Icon (Change icon... and Reset, with Custom icon, Size, and on a Steam tile Show game logo and Show game art under it) and Tile size. **Live tile content sources:** Show live tile content, which hides the rest while off, then Show icon between content, then the tile's sources, each with its source status under its name: on a Steam tile only Steam news and Steam play stats (Show or Hide); on an app tile Now playing media, Notifications, Badge, Legacy live tile content, and Recent files with Number of recent files, Show overlay and Show file name; an RSS tile's own feed and a gallery tile's own Pictures as groups; then a group for each added gallery, notes, RSS feed and calendar, each with its own switch, its settings and Remove, followed by **Add source...**, a dropdown of Gallery, Notes, RSS feed and Calendar that adds one and opens its group. A source added and left blank is dropped on OK. |
| **All apps slide** | The All apps list sliding out to the left as the hamburger button hides it, Start narrowing and the tile area moving left with it, or the reverse as it shows. About 280ms, decelerating; a click mid-slide reverses it from where it is. Start always opens with the list already in place. |
| **Full screen mode** | Start covering the screen above the taskbar, as Windows 10's "Use Start full screen" did, square-cornered in either tile style, turned on and off by the Full screen Windhawk setting only. The tile area shows the layout's group columns, as many as fit across the screen, from the left after the rail. The All apps list is not beside the tiles but in the **All apps view**, which replaces them, opened from the rail; Start always opens on the tiles. Start position and resize grips do not apply. |
| **Start position** | Where Start opens, on the screen whose taskbar opened it, set by the Start position setting:<br>- **Start button** (the default): Start's left edge meets the Start button's, wherever the taskbar alignment puts it, as in Windows 10, moved left only as far as Start must to stay on the screen<br>- **Windows default:** where Windows 11 puts its own Start<br>- **Fixed position:** left, center or right, and bottom, middle or top |
| **Edge padding** | The space Start keeps from the screen's edges and the taskbar with Start button and Fixed position, a setting. 0 by default, flush as in Windows 10. |
| **Resize grip** | A strip 6px thick along each edge of Start that is free to move, away from the sides its Start position anchors it to: the top and right edges for a Start at the bottom left, the top and both sides for a centered one, and the corners between them. With Start button, a Start pushed back from the screen's edge is anchored to that edge instead, and one with no room left to grow away from the button has grips on both sides. While a grip is dragged, the opposite edge stays still; Start settles at its Start position when the grip is let go. The pointer over it shows resize arrows. None in full screen mode. |


## Left rail

The narrow column of buttons on Start's far left.

| Term | Meaning |
| --- | --- |
| **Rail button** | One icon button in the rail. |
| **Account button** | Opens the account menu: Lock, Sign out. It shows the account picture in a circle, with the account name as its tooltip, or a person glyph while Windows' Start settings hide the account name and picture, or when the account has no picture. |
| **Folder buttons** | The folders chosen under Folders in Windows' Start settings, in Windows' order, between the account button and the power button: any of File Explorer, Settings, Documents, Downloads, Music, Pictures, Videos, Network and Personal folder. None when none are chosen. |
| **Settings button** | The folder button that opens Windows Settings. |
| **Power button** | Opens the power menu: Sleep, Shut down, Restart. |
| **Mobile device button** | Above the Account button, shown only while Windows offers its own mobile device toggle, which the mod hides with the rest of Windows' Start. It shows or hides the mobile device panel through that toggle, so Windows keeps the choice. |
| **Hamburger button** | Top of the rail. It shows and hides the All apps list, or in full screen mode switches between the tiles and the All apps view. Its tooltip says which a click will do. |
| **Pinned tiles and All apps buttons** | Under the hamburger button in full screen mode only, as in Windows 10: they show the tiles or the All apps view. |


## All apps list

The scrolling, alphabetical list of every installed app, between the rail and the tile area. It follows installs and uninstalls while Start runs, within a few seconds of the change or at the latest when Start next opens. A Steam game shows here only by the Start menu shortcut Steam may make for it, as in Windows. The hamburger button hides it, together with its search box, with the All apps slide; Start then narrows by the list's width. It stays in step with the All apps option in Windows' Start settings (`ShowAllAppsSection`) both ways: a hamburger click changes Windows' option too, and a change there shows or hides the list live, without a slide. A layout saved before the mod followed Windows' option keeps its choice and writes it to Windows.

| Term | Meaning |
| --- | --- |
| **Search box** | The "Type here to search" box above the list. Typing filters the list, and Enter launches the first match. |
| **App row** | One app in the list: icon and name, the icon on an icon plate while the icon style is Glass in the Metro tile style. Click to launch, right-click for the app menu, drag to pin. |
| **Icon plate** | The square of the Metro tile fill, the accent, behind each app row's icon while the icon style is Glass in the Metro tile style, as Windows 10 drew its list's app icons, so the white icons show in the light theme too. |
| **Letter header** | The letter above each alphabetical section. Click it to open the jump grid. |
| **Jump grid** | The overlay grid of letters that scrolls the list to a section. It has no backdrop: the list behind it fades to 5% over 200ms instead, and back as it closes. Letters with no apps are dimmed. |
| **Recently added** | A section at the top of the list, as in Windows 10, while Windows' Show recently added apps is on: up to 3 apps first installed in the last 7 days, newest first. A packaged app's install time is when its data folder in `%LOCALAPPDATA%\Packages` was made, which updates leave alone; a desktop app's is its Start menu shortcut's. Hidden while the list is filtered. |
| **Most used** | A section under Recently added, as in Windows 10, while Windows' Show most used apps is on: up to 6 apps launched in the last 30 days, most launched first, by the counts Windows keeps in UserAssist. Hidden while the list is filtered. Both sections are picked again each time Start hides, and never redrawn while Start shows, so a launch counts from the next opening. |
| **Section header** | The title above Recently added or Most used, styled as a letter header but taking no clicks. |


## Tile area

Everything to the right of the All apps list, or of the rail while the list is hidden: the scrolling surface that holds the groups.

| Term | Meaning |
| --- | --- |
| **Group column** | A vertical stack of groups. The layout asks for 1 to 6, set by the Group columns setting, Customize Start or resizing Start's width, and the tile area shows as many of those as fit across the monitor Start opens on, beside the rail and the All apps list. Not to be confused with a cell column inside a group. |
| **Folded columns** | Group columns the layout asks for that do not fit on the monitor Start opened on. Their groups show at the end of the last column that fits, by column and then in layout order, and take drags and drops as usual. The layout keeps their column numbers, so a wider monitor shows them in place again. Only the columns shown have a new group zone and insert bars. |
| **Group** | A named set of tiles within a group column. |
| **First group** | The group at the top of the leftmost group column with any groups, as shown on screen, which is not always the first one stored. Pin to Start, Add RSS feed tile and Add gallery tile add to its end. |
| **Group header** | The row above a group: the group name, and the drag handle at its right. 32px tall. |
| **Group name** | Editable in place: click it and type. Empty shows "Name group". |
| **Drag handle** | The grip at the right of a group header that drags the whole group. The code calls it `grip`. |
| **New group zone** | The rest of a group column below its groups, a drop target only during a drag. Hovering there with a tile or app row for 1s opens it to show "Drop here to start a new group". A dragged group shows the insert bar there instead. |
| **Drop slot** | The outlined empty square that marks where a dragged tile or app row would land, while the dragged tile stays home, dimmed. |
| **Spare rows** | Two empty cell rows that open below a group after a 1s hover there during a tile drag, so a tile can land below the group's last row. |
| **Insert bar** | The line that marks where a dragged group would land: in the gap above a group, or below a column's last group. |
| **Cell** | The grid unit inside a group: a Small tile plus the gap between tiles, 52px by default (a 48px tile and a 4px gap). A group is 6 or 8 cells wide, 3 or 4 Medium tiles across. All of these are Windhawk settings. |
| **Group spacing** | The space between one group's tiles and the next group's below: half a tile gap, the gap strip, the group header and half a tile gap, 60px by default. Outside full screen mode the tiles keep it from the top and bottom of the tile area, from Start's right edge, and, while the All apps list is hidden, from Start's left edge, the rail included. |
| **Gap strip** | The empty strip below each group, as tall as the gap between groups setting (24px by default). During a drag it is part of the group's drop target, and its dwell opens the spare rows. |


## Tiles

| Term | Meaning |
| --- | --- |
| **Tile** | One pinned app, feed or picture folder in a group. Click to launch. |
| **Tile size** | **Small** 1x1 cells, **Medium** 2x2, **Wide** 4x2, **Large** 4x4. |
| **App tile** | A tile for an app, identified by its AppsFolder id (an AUMID for packaged apps). |
| **RSS tile** | A tile for a feed. Its id starts with `rss:`. Click opens the current item's link. |
| **Gallery tile** | A tile for a picture folder, `gallery:<folder path>`, added from the tile area menu as a Wide tile. Live, it flips through up to 30 JPG, PNG, GIF, BMP, WebP or HEIC pictures directly in the folder, or with **Include subfolders** (Customize tile, or the box in Add gallery tile) also in its subfolders, such as a camera roll's month folders, as gallery faces, in its **Order**: by name (the default, sorting numbers as File Explorer does), by date modified or by date created, newest first, or shuffled, a new pick when the folder changes or after an hour. Pictures are read at about the tile's size and again when the folder changes or Start opens. HEIC needs Windows' HEIF extension. Its static face, also all it shows while the folder is missing or empty, is a folder glyph and the folder's name. Click opens the folder in File Explorer. |
| **Steam tile** | An app tile for an installed Steam game, `steam://rungameid/<appid>`, the same id as Steam's own Start menu shortcut for the game, launched through Steam. Its static face is the game's art filling the tile, from Steam's library cache or else Steam's CDN: the header on Wide, the logo over the hero on Medium (the blurred hero) and Large, the cover's top on Small, each falling back to the others, and to the icon when there is none. **Show game art** and **Show game logo**, per-tile switches in Customize tile, both on by default, change that: art alone puts the hero under the icon and name; the logo alone shows it on the tile's fill color; neither leaves the icon face. The name shows over the art and logo only while Show name is on, which is off by default while the logo shows. A custom icon replaces the art and logo, and greys out both switches. Live, it flips between the game's news from the last 7 days (the Steam news age limit setting), its Play stats face and the art; a Small Steam tile shows the art alone. |
| **Web app tile** | An app tile for a site installed as an app from Edge, such as Proton Mail (`mail.proton.me-A095E971_t5g3qc2xefh5c!App`). Its badge comes under its own id, but Edge files the site's toasts under Edge's id plus the site's origin, so its toast faces are collected from there. The origin comes from the start URL in the web app's package manifest, else from the host its package name starts with. Edge's own tile does not show the sites' toasts. |
| **Static face** | The tile's normal look: icon and label on the fill color, or a Steam tile's art. A live tile shows it once per cycle after its live faces as its **Show icon between content** (Customize tile) says: **Automatic**, the default, after toast, recent file, added feed, calendar, note and Steam faces but not after the app's own content; **Always**; or **Never**, where a tile with one live face stays on it. A tile with no live content shows only its static face. |
| **Live tile** | A tile with live tile turned on, which cycles through live faces. Turned on or off per tile, with Show live tile content in Customize tile. |
| **Live face** | A face showing live content, from one of these sources:<br>- **now playing face:** the track the tile's player is playing or has paused, as two faces in turn: the album art alone, unshaded, then the title and artist (and album on Large) over the darkened art; without art, only the second, on a plain face. A Small tile shows the art alone<br>- **tile face:** the app's own tile notification<br>- **toast face:** one of the app's most recent toasts (5 by default, the Recent toasts setting), shown in turn, newest first; a Large tile lists the 3 newest on one face instead. By default only for apps that send no tile content<br>- **recent file face:** one of the files most recently opened, 5 unless Number of recent files in Customize tile says 1 to 10, with the app, from its Jump List: the file's thumbnail filling the face, under a 45% shade, black, or the accent color in Metro, while the tile's Show overlay is on (the default), and with the file's name over it while its Show file name is on (off by default). Files without a thumbnail are skipped. Not on Small tiles, and none while Windows' recent items setting is off<br>- **feed face:** an RSS item, from an RSS tile's own feed, a Steam tile's news, or a feed added to any tile<br>- **calendar face:** the upcoming events of the calendars added to a tile, merged in order of start, in local time, each with its title, location and time as Windows 10 Calendar's tile showed it ("All day", "10:00–11:00", "Tomorrow, 10:00–11:00", the day's name for later days, "Until 11:00" for one running since an earlier day): on Medium and Wide the next event, on Large the 3 soonest. Only events in the next 7 days that have not ended; none leaves the tile's other faces. Not on Small tiles. Clicking it launches the tile's app<br>- **gallery face:** a gallery tile's picture, cropped to fill the tile, with the tile's name over a shade along its bottom while Show name is on<br>- **note face:** a Markdown note, its file name above as much of its text as fits, headings left out, with lists, task check glyphs, bold and italic; links and wikilinks show their text, callouts show as quotes, code as plain text, and front matter, images and embeds are left out. Not on Small tiles<br>- **Play stats face:** a Steam tile's when it was last played, its hours, and on Wide and Large its hours in the last 2 weeks, from Steam's own files, over its darkened art; not on Small tiles |
| **Live tile source** | Where a tile's live faces come from: Now playing, tile notifications, notifications (toasts), badge, recent files, RSS feeds or calendars, switched per tile under Live tile content sources in Customize tile. Faces flip in that order, with the icon face after any toast, recent file, added feed or calendar. A tile never changed there keeps the default: Now playing, tile notifications for its size, else toasts, plus the badge; an RSS tile shows its own feed. A Steam tile offers only **Steam news** and **Play stats**, both on by default. Recent files is never on by default. A gallery tile offers **Pictures**, on by default. **Notes**, a Markdown file or the 5 most recently changed notes directly in a folder, or with **Include subfolders** in its subfolders too (dot folders such as .obsidian left out), can be added to any tile like a feed, and flip after the feeds. A **gallery**, a picture or a folder of pictures with its own Include subfolders and Order, can be added to any tile too (Add a gallery), its pictures flipping after the feeds and calendars as gallery faces. |
| **Source status** | What Start holds for each source, shown under its name in Customize tile whether the source is on or not, starting with a capital and reading "Nothing detected" for "none", and kept current while the dialog is open: for Now playing, "playing:" or "paused:" and the track's title, "stopped", "no session" when no player's media session maps to the tile, or "unavailable" when Windows' media sessions cannot be read; for tile notifications, how many are queued for the tile's size, or "none" ("none for Small" when only other sizes have some); for notifications, how many recent toasts and how long ago the newest arrived; for the badge, its count or glyph name; for recent files, how many, or "off in Windows" or "not read yet"; for a feed and Steam news, after its title, its item count and how long ago it last fetched successfully, or "failed" or "not fetched yet"; for a calendar, the same with its count of upcoming events in the next 7 days, after its name or, without one, its host; for Play stats, when the game was last played, "not played yet", or "no Steam account found"; for Pictures, how many pictures ("12 of 40 pictures" past the cap), "none", "folder not found" or "not read yet"; for notes, after the file or folder name, how many notes, "no notes", "not found" or "not read yet". |
| **Custom name** | A name given to a tile, shown in place of the app's or feed's name on every face and in its tooltip. |
| **Custom icon** | An image file or http(s) URL that replaces a tile's icon, at the tile's icon size, on the static face and in every branding row. |
| **Show name** | A per-tile switch in Customize tile, on by default, except on a Steam tile showing its game logo; switching Show game logo resets it to that default. Off hides the tile's name on the static face and in the branding row of every live face, leaving any logo there. A Small tile shows no name either way. |
| **Icon size** | A per-tile choice in Customize tile (Size, under Icon) for the icon on the static face, app or custom: **Default**; **Large**, halfway between Default and Fit tile, either one lifted clear of the name if they would overlap and shrunk to fit above it on a tile too short for both; or **Fit tile**, scaled to fill the face inside a small margin and above the name while it shows. A custom icon fills that whole area, keeping its shape. |
| **Glass icons** | A look for icons, chosen by the Icon style setting or Customize Start, Color by default: each icon white, with its own brightness as its opacity, so the tile's fill shows through its darker parts and a mostly dark icon fades out. It covers the static face's icon, custom icons included, the branding icon, a notification's own logo there included, a Steam tile's game logo, the All apps list's icons, on icon plates in Metro, and the tile preview. Menus, dialogs, game art, album art, thumbnails and notification images keep their colors. Best with the Metro tile style, as a Fluent tile in the light theme is nearly white itself. |
| **Jump List** | An app's Jump List as its taskbar button shows it, in categories: **Pinned**, the app's own custom categories, **Frequent** and **Recent** (Recent alone for an app that defines none), then **Tasks**. It heads the tile menu and the app menu, each category under its name as a header that takes no clicks, then a separator; at most as many rows as Start's height holds, headers included, 10 at the default height, so the menu fits Start's frame, trimmed from Recent first, then Frequent, custom categories, Pinned and Tasks. Clicking an entry opens it in that app, as the taskbar would. While Windows' "Show recently opened items in Start, Jump Lists, and File Explorer" setting is off, only Tasks show, since every other category holds files or history. Its recent files are also a live tile source. |
| **Missing tile** | A tile whose app is no longer installed, or briefly gone while it updates. It is hidden but kept in the layout, at its cell, with the date it went missing, and shows again in place when the app returns; after 7 days missing it is removed. Uninstalling an app from a menu hides its tiles the same way. A group left with only missing tiles is hidden too. |
| **Now playing** | The track a music player is playing, as a live tile source, from Windows' media sessions (the ones its volume flyout's media controls show). A session maps to the tile with the same id, else the same package, else, for a desktop player that reports an exe such as `Spotify.exe`, the tile that starts that exe or is named for it. The face stays while the track is paused and goes when the player stops or closes. There are no play or pause controls, as on Windows 10. |
| **Branding** | The small app icon and the app name along the bottom of a live face. The icon is missing today (#23). |
| **Flip** | The move from one face to the next, every 6 to 10s, in 700ms, as the Live tile animation setting chooses for every live tile:<br>- **Slide** (the default): the old face slides up and out as the next slides up into place, as in Windows 10<br>- **3D flip:** the tile turns over around its horizontal axis, top edge away, in perspective, like a card, its fill and Fluent stroke with it and its Fluent shadow fading as it goes edge-on, as on Windows Phone: the old face turns away to edge-on, then the next turns in from edge-on, each in half the time. A turning face stays inside the tile; its near edge, wider in perspective, is cut at the tile's sides |
| **Peek** | A tile face that slides partly aside to reveal an image underneath. |
| **Badge** | The count or glyph in a tile's corner, from the app's badge notification. |
| **Hover highlight** | The change to an element under the pointer: Reveal's surface light, on tiles, rail buttons, app rows, letter headers, jump grid letters and drag handles. A tile keeps its fill under it. |
| **Reveal** | Windows 10's Fluent light that follows the pointer, within one region at a time: the tile area (tiles and drag handles), the left rail, the All apps list (app rows and letter headers) and the jump grid (letters with apps). Light never crosses from one region to another:<br>- **surface light:** a soft spot over the hovered item, everything on it included, brighter while it is pressed<br>- **border light:** along the edge of every item in the region within about 100px of the pointer (in the tile area, scaled with the Small tile size; on the rail and in the All apps list, the hovered item's edge only), 1px in Fluent style, over a tile's elevation stroke, and 2px in Metro<br>Corners follow the tile style: rounded as a Fluent tile's, square in Metro. White in the dark theme, black in the light one, except that a Metro tile is dark in both themes and so always takes white. It fades out when the pointer leaves its region, and goes dark at once when Start hides, a drag starts, or the jump grid opens over the list, staying dark until the pointer next moves. Items redrawn under a resting pointer, as tiles by a live update or app rows by a search, come back lit, and scrolling under a resting pointer carries the light along. |
| **Tilt** | The 3D lean a tile gives under the pointer when pressed. |


## Menus

All are right-click menus, also called context menus. With touch or a pen, a hold released without moving opens the tile menu or the app menu.

| Term | Opens on | Holds today |
| --- | --- | --- |
| **Tile menu** | a tile | The Jump List, then Unpin from Start, Resize, Customize... (Customize tile), More (Open in Steam for a Steam tile, then for an app tile Pin to taskbar or Unpin from taskbar, Run as administrator, Open file location; left out when empty), Uninstall |
| **App menu** | an app row | The Jump List, then Pin to Start or Unpin from Start, More (Pin to taskbar or Unpin from taskbar, Run as administrator, Open file location), Uninstall |
| **Tile area menu** | empty tile area | Customize... (Customize Start), Add RSS feed tile, Add gallery tile, and Pin a Steam game while an installed Steam game is not pinned |
| **Account menu** | Account button (left click) | Lock, Sign out |
| **Power menu** | Power button (left click) | Sleep, Shut down, Restart |

#3 extends the tile menu and the app menu to match Windows.


## Actions

| Term | Meaning |
| --- | --- |
| **Launch** | Open an app, a feed link or a gallery tile's folder. Start should close afterwards; today it stays open (#31). |
| **Pin** | Add an app to the tile area as a tile, from the app menu or by dragging an app row. A new pin goes to the end of the first group. |
| **Pin a Steam game** | Pin an installed Steam game that is not pinned yet as a Medium tile at the end of the first group, from the tile area menu, picking it in a dialog: typing filters the list, Up and Down move the selection, and a click or Enter pins it. |
| **Unpin** | Remove a tile from the tile area. The app stays installed. |
| **Pin to taskbar, Unpin from taskbar** | Add an app to the taskbar or remove it, from More in the tile menu or the app menu; Start closes after either. Each shows only where it applies: for apps, not RSS tiles, documents or web links, as the app is pinned now, including pins made on the taskbar itself. Both go through the class Windows' own Start uses (`TaskbarPinnableSurface`), and both are hidden on a Windows without it. Not to be confused with Pin and Unpin, which are about Start. |
| **Resize** | Change a tile's size from the tile menu, or with Tile size in Customize tile. |
| **Drag** | Move a tile, an app row or a drag handle:<br>- **mouse:** press and move 12px or more; a shorter move counts as a click<br>- **touch or pen:** press and hold until the item lifts, then move 12px or more. A quick swipe scrolls instead, and a hold released without moving opens the item's menu, as in Windows 10 |
| **Lift** | A touch or pen hold's feedback: the held item grows slightly until it is dragged or let go. |
| **Edge scroll** | During a touch or pen drag, holding near the tile area's top or bottom edge (within 48px) scrolls it that way, faster nearer the edge, so a group out of view can be reached without a wheel. A mouse drag does not edge scroll. |
| **Drop** | Release a drag:<br>- on a tile, to put the dragged tile there<br>- on the new group zone, to start a group<br>- on another group, or the gap above it, to move a group in front of it<br>- below a column's last group, to move a group to the end of that column |
| **Resize Start** | Drag a resize grip. The height follows the pointer freely, from 400px up to the screen's height above the taskbar. The width stops only at whole group columns, as many as fit, and sets the column count as Customize Start does. Both are saved in the layout, once for all monitors; a shorter monitor shows Start only as tall as it holds, without changing the saved height. Not to be confused with Resize, which sizes a tile. |
| **Reorder** | Change the order of tiles in a group, or of groups in a group column, by dragging. |
| **Reflow** | What changing tiles per group (6 or 8 cells) does to every group: its tiles pack into the new width in reading order, Small tiles that share a 2x2 block moving together. |
| **Rename group** | Edit a group name in place. |
| **Show or hide All apps** | Toggle the All apps list with the hamburger button, which plays the All apps slide. The choice is saved in the layout and written to Windows' own All apps option. |
| **Rename tile** | Give a tile a custom name with Name in Customize tile. Blank text or Reset goes back to the app's name. |
| **Change icon** | Give a tile a custom icon in Customize tile: Change icon... browses for an image, and Custom icon under it takes an image path or http(s) URL. Blank text or Reset goes back to the app's icon. |
| **Browse** | Pick a path with Windows' file or folder picker: a custom icon's image (Change icon...), a gallery's picture (**Browse file**) or folder (**Browse folder**), or a Markdown file or folder for notes, or the background picture, in Customize tile, Customize Start or Add gallery tile. If Start closed while the picker was open, the pick applies at once. |
| **Add feed** | Add an RSS feed to any tile with Add source... > RSS feed in Customize tile, then type its address in the new group. Each feed there can be switched on or off, edited, or removed. |
| **Add calendar** | Add an ICS calendar to any tile with Add source... > Calendar in Customize tile, then type its `https://` or `webcal://` address in the new group, webcal fetched as https. It refreshes on the RSS refresh interval and is switched, edited or removed like a feed. Its address is never logged, only its host, since a private one, such as Google's secret address, holds a token. |
| **Add gallery** | Add a picture or a folder of pictures to any tile as a gallery source with Add source... > Gallery in Customize tile, then type or Browse for it in the new group, which also has Include subfolders and Sort order. Each one there can be switched on or off, edited, or removed. |
| **Add notes** | Add a Markdown file or folder to any tile as a notes source with Add source... > Notes in Customize tile, then type or Browse for it in the new group, which also has Include subfolders. Each one there can be switched on or off, edited, or removed. |
| **Add gallery tile** | Pin a picture folder as a gallery tile at the end of the first group, from the tile area menu, typing its path or Browsing for it in a dialog. |
| **Change folder** | Point a gallery tile at another folder, with Folder in its Pictures group in Customize tile. |
| **Order** | Choose a gallery's picture order with Sort order in Customize tile: By name, By date modified, By date created or Shuffled. With Include subfolders on, By name sorts by path, so each subfolder's pictures stay together, and the date orders take the newest from all of them. |
| **Commit** | Save the layout and redraw the tile area. During a drag, the redraw waits until the drag ends. |


## Data

| Term | Meaning |
| --- | --- |
| **Layout** | The groups, their tiles with each one's customizations, missing tiles, the column count, the cells across a group, Start's height once resized, whether the All apps list shows and the value of Windows' All apps option last seen, full screen mode, and the theme, tile style, background and background picture, saved in `%LOCALAPPDATA%\MetrologyStartMenu\layout.json`. |
| **Seeding** | Building a first layout when none exists. Today from a fixed list of apps; from Windows' Pinned list *(planned, #11)*. |
| **Notification database** | Windows' `wpndatabase.db`, read for tile, badge and toast content. |
| **Mod log** | `%TEMP%\metrology-start-menu.log`. Lines starting `[media]` say which tile each media session maps to, for example `[media] session Spotify.exe -> tile <id>`, or `none`. |
| **Steam art cache** | `%LOCALAPPDATA%\MetrologyStartMenu\steam\<appid>`, the art of pinned Steam games that Steam's library cache lacked, downloaded once from Steam's CDN, and removed once the game's tile is unpinned. |
| **Album art cache** | `%LOCALAPPDATA%\MetrologyStartMenu\art`, the album art of the tracks Now playing shows, one file per image, removed a minute after its track is gone. |


## Windows 11's own Start

Windows' Start content, which the mod hides. Use these names when referring to Windows' versions, not the mod's.

| Term | Meaning |
| --- | --- |
| **Pinned section** | Windows 11's grid of pinned apps. Kept in sync with the first group *(planned, #11)*. |
| **Recommended section** | Windows 11's recent files and apps. The mod does not show it. |
| **Mobile device panel** | The Phone Link panel at Start's side, controlled by "Show mobile device in Start". The mod keeps Windows' own panel to the right of Start, as tall as Start, showing only when Windows would show it, and hides it in full screen mode; group columns fit beside it. An experiment (#8). |
| **Windows search** | The search panel Windows 11 shows when you type in Start. Sized and placed to match Start *(planned, #27)*. |
| **Start settings** | Settings > Personalization > Start, which the mod follows live, read from the registry: Folders (the folder buttons), showing the account name and picture (the account button), the All apps option (the All apps list), and Show recently added apps and Show most used apps. Start policies that would override them are ignored. |
