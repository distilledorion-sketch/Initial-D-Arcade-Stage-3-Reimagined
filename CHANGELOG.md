# Changelog

## 1.00 (1.0.0) - December 27, 2026

Version 1.00 adds a 31-mission Story mode, a garage, Four Passes, arcade effects that were missing, and much faster drawing. Your saves, settings, replays, music and installed maps carry over.

The updater and the file names show this version as **1.0.0**.

### Before you update

- **Leaderboard:** only 1.00 can post new Time Attack times. Every time already posted stays, and Season 2 continues. Older versions can still view the board. Times that an older version has not sent yet are dropped when you update, so let it finish sending first.
- **Online:** both drivers need 1.00.
- **First start:** the game reads your Arcade Stage 3 disc image in the `rom` folder once more. A window shows each step and about how long is left.

### New

**Story mode**
- Play 31 missions based on Initial D Special Stage, with its scenes and Japanese voices, English subtitles and menus, and its own race display.
- Missions include the cup of water, battles in the rain, the taped-hand race and races over several runs. In the last race, the rival follows your difficulty setting.
- Story mode needs your own disc image of **Initial D Special Stage** for PlayStation 2. The game asks for it once. To add it later, put the image (.chd, .iso or .bin) in the `rom` folder and start the game. Making the files takes a few minutes and about 5 GB of free space, and about 0.6 GB stays.
- The same disc also gives you four roads: Enna, Momiji, and Special Stage's Myogi and Usui. Maps you already have are kept, and these four no longer need a separate download.
- The English text is an unofficial translation.
- Without that disc, Story mode is hidden and everything else works.

**Garage**
- Open it from Select Game Mode to change cars, add or delete a car, repaint, choose AT or MT, tune, and buy exterior parts with your points. As in the arcade, exterior parts open up after a car's first tune ups.
- Any car can wear any other car's rims. Many cars can also fit spoilers from other cars.
- Stickers can be taken off and put back for free.

**Four Passes**
- Drive four roads in a row against the clock. Choose Advanced (Myogi, Usui, Akagi, Akina) or Expert (Irohazaka, Happogahara, Shomaru, Tsuchisaka). It is in Time Attack's course row, after the arcade roads.
- Your five best totals are kept for each run. They are saved on your PC, not on the online leaderboard.

**Replays** can now be opened from Select Game Mode.

### Closer to the arcade

- Cars reflect the course, by day and at night. In the rain they do not, as in the arcade.
- Added glowing brake discs, the orange tunnel light on Tsuchisaka, and the white flash from headlights before night races.
- Rain, spray, snow, falling leaves and skid marks now follow the arcade's own rules. Car shadows have the shape of the car.
- Notes in the menu music slide as they should.
- Tyre smoke and snow no longer disappear at wide field-of-view settings.

### Speed

- The game now draws most of each race itself instead of leaving it to Unity. On our fast test PC, Akina went from about 300 to over 1,200 fps at 2560x1080 with 8x anti-aliasing. Your results will differ.
- Fixed several short stutters, including at the start of a race.
- Gunsai and Odawara are still the heaviest tracks, because of their trees.

### Fixes

- Headlights light walls, rails, signs and trees on the added tracks, and no longer cut off at guardrails or flicker close to the car.
- Fixed flickering trees on Irohazaka, square blocks in leaves and bushes, and a thin line above Irohazaka's ridge.
- Car shadows no longer sink into the road.

### Setup

- Setup has a proper window with steps, a progress bar and the time left. All questions come at the start.
- A first install is much faster, because the songs are made side by side.

### How to get it

- **Already playing .68 to .72:** choose **Update** in the game. From .72 it is a 14 MB download.
- **New players:** download `Initial-D-Setup-1.0.0.zip`, extract it and open the installer. You need your own Arcade Stage 3 disc image and its security file. No disc images are included.
- **Hakone, Sadamine, Tsubaki, Gunsai and Odawara** are still separate, optional downloads.

## 0.3.95-community-replays.72 - December 20, 2026

- Various bug fixes.

## 0.3.95-community-replays.71 - December 19, 2026

- Fixed a startup issue that could leave the game in borderless mode after selecting exclusive fullscreen. The game now waits for focus and verifies the switch.
- Improved frame pacing at 120 FPS on Windows, especially with monitors running at different refresh rates. Set **Display Mode** to **Fullscreen**, **Vertical Sync** to **On** and **Frame Limit** to **120 FPS**, then restart the game. The game leaves Windows display settings alone.
- Smoothed camera movement through turns at high frame rates, including the rearview mirror.
- Reduced repeated work when loading roadside trees and scenery, drawing headlights and weather effects, and processing online race updates.
- Existing cards, replays, controls and installed maps carry over. The optional track downloads are unchanged.

## 0.3.95-community-replays.70 - December 19, 2026

- Live Replays now brings a randomly selected queued driver's run to the attract screen after the opening, rankings and card explanation. The view switches between course cameras and returns to the title between runs. When nobody is available, the regular demo plays.
- Live Replays is on by default. When you are racing on a built-in course while waiting for an online challenger, other players can see your run, online name and battle level. To stop sharing, go to **Options → Online → Live Replays**, choose **Off** and apply.
- Restored the engine rev when pressing Start during attract mode.
- Updated custom menus with translucent black panels, background blur, red borders and white text. The update check now uses a black background.
- Fixed the tachometer disappearing after changing meter layouts or camera views.
- The first launch after updating reads the new camera and banner data from your local disc. Up-to-date installations keep their existing course, car and audio files.

## 0.3.95-community-replays.69 - December 4, 2026

- A prepared Windows installation now starts the game directly. PowerShell and Python no longer run on every launch.
- The game reads saves, settings and replays from its own UserData folder. Startup and updates no longer search for or move files from older installations. To bring back an old card, open **Recover Saves and Settings.cmd** and choose the old game folder. Recovery keeps the original files and backs up anything it replaces.
- The in-game updater verifies its installed helper before applying an update. The replay shortcut now opens recordings through the game launcher.

## 0.3.95-community-replays.68 - December 4, 2026

- Fixed headlight lenses that stayed bright in the rearview mirror after an opponent switched their lights off in Midnight Mode. Nearby streetlights can still illuminate the car.
- In Online and LAN night races, switching off your headlights hides both your minimap dot and the numerical gap from your opponent. Both return when you turn your lights back on. This also applies to online race replays.
- Removed **Lights-Off Advantage** from Online options. The night-race rule applies to existing saves, including those previously set to **Visible**.

## 0.3.95-community-replays.67 - December 3, 2026

- Added **Midnight Mode** to Online Battle. The host can switch it on for both drivers in the lobby. Unlit sections are darker, and a rival with their headlights off is harder to see. Changing the setting clears both drivers' Ready status.
- Midnight Mode starts off in a new room. Rematches keep the room setting, and daytime races use their usual lighting.
- Headlights on imported night courses now reveal pavement texture and lane markings within the beam. Attract mode keeps its arcade lighting.

## 0.3.95-community-replays.66 - November 29, 2026

- Fixed the player car disappearing when switching between bumper and chase views. The camera now moves over the outside of the car, including when you reverse the switch midway.
- Fixed road surfaces clipping at wide field-of-view settings and seeing through nearby opponents when cars overlap.

## 0.3.95-community-replays.65 - November 29, 2026

Adjusted the Mode Select music to bring the stereo backing parts down and make the bass and percussion easier to hear. Players on .58 and .64 get a smaller download through the in-game updater.

## 0.3.95-community-replays.64 - November 29, 2026

This Windows update includes the recent fixes for solo matchmaking, Japanese race and Saved Data screens, and the updater. Players on .63 can select **Update** in the game. For a fresh installation, use **Initial-D-Setup-0.3.95.64.zip**.

## 0.3.95-community-replays.63 - November 29, 2026

- Clearing the Online Battle controller binding now disables that shortcut. A failed background sign-in no longer opens the online menu during a solo race. A disconnected search stays cancelled until the driver queues again.
- Fixed imported course names overlapping Japanese direction labels in the race intro, including Enna Skyline.
- Japanese ROM installations now use their own artwork on Saved Data, Time Attack and ranking screens even when an older translation pack is present.
- Fixed the Windows updater handoff when the launcher exits before the update is ready to install.

Players on .62 can select **Update** in the game. If your installed version reports a missing process ID, close the game and run **Initial-D-Setup-0.3.95.63.zip** against your existing game folder.

## 0.3.95-community-replays.62 - November 28, 2026

- The Japanese card-selection screen now shows the original card prompt, panels and hand icons. The scrolling background fills the widescreen margins cleanly.
- Corrected the Japanese Saved Data artwork and alignment on the car, tuning, Time Attack records, Internet Ranking password and configuration pages.
- Saved Data now shows the selected car’s battle count, wins, losses, win rate, level and winning streak. Course-selection records show the car associated with each time.

Players on .61 can select **Update** in the game. For a fresh Windows installation, download **Initial-D-Setup-0.3.95.62.zip**.

## 0.3.95-community-replays.61 - November 28, 2026

- Japanese rival dialogue now reads vertically beside the speaker’s portrait. Gas-station dialogue uses the arcade’s character spacing and speech-bubble placement.
- Japanese rankings show the correct course and direction. Time Attack results use the correct analysis artwork and align the advice text with the original arcade screen.
- After an online finish, press Enter or Start to advance to points. A held driving input no longer carries through as a confirmation.

In .60, select **Update** in the game. For a fresh installation, download **Initial-D-Setup-0.3.95.61.zip**.

## 0.3.95-community-replays.60 - November 27, 2026

- Fixed recurring gaps in engine and tire sound during races. The audio mixer now follows the arcade driving clock and keeps a buffer for uneven frame times.
- Fresh installations accept an English or Japanese Rev C disc and its matching security file. Under **Options → Gameplay**, Custom Menu Language changes Reimagined menus immediately. ROM Language switches the full regional game on restart. Both regions share the same saves.
- Refuse Challengers now cancels pending matchmaking. The challenger selection once again flashes and plays its confirmation sound.
- Online races now distinguish a driver choosing Leave from a connection loss. The result screen explains the interruption.
- Setup saves the underlying error and the path to its diagnostic log when installation fails.

In .59, select **Update**. For a fresh installation, download **Initial-D-Setup-0.3.95.60.zip**.

## 0.3.95-community-replays.59 - November 24, 2026

- Restored the classic Online Battle lobby. After Challenge Received, both drivers can chat, choose their car, transmission, music, course and conditions, and press Ready. The host controls boost and collisions and presses Start Battle. Each driver's complete course pick has a 50% chance.
- Choosing Continue after a race returns both drivers to the same lobby for a rematch. Fixed a connection cleanup issue that could prevent players from finding another opponent until they restarted the game.
- Restored the keyboard and gamepad steering response from .56. Wheel users retain high-resolution pedal input.
- Restored the widescreen title artwork and the challenge notification sound. The match-found notice appears over the current screen and fades into the lobby.

Both drivers need .59 to race each other. In .58, select **Update** for the smaller patch. For a fresh install, download **Initial-D-Setup-0.3.95.59.zip**. [Optional mod maps on GameBanana](https://gamebanana.com/games/26479)

## 0.3.95-community-replays.58 - November 23, 2026

- Restores all 113 alternate tachometers and 314 ornaments to the Windows build, including their textures, meshes and animations. Existing HUD choices use their original IDs.
- Keeps saves and settings during in-place updates. When another installation has missing data, setup offers to restore complete cards, per-car progress, local times, ghosts, replays, controls and HUD customizations. **Recover Saves and Settings.cmd** also accepts an earlier game folder on another drive.
- Backs up replaced data and keeps other occupied slots. If .57 reset a tachometer or ornament and an earlier settings backup still has the selection, setup can restore just those HUD choices.
- Fixes Xbox Menu opening Pause during a race. With default controls a free left-stick click handles arcade Start. Explicit controller and wheel bindings keep priority.

Use **Update** in .57 for the changed-file patch. For a fresh installation, download **Initial-D-Setup-0.3.95.58.zip**. Optional tracks are available on [GameBanana](https://gamebanana.com/games/26479).

## 0.3.95-community-replays.57 - November 23, 2026

Use **Update** in the game to upgrade an existing installation. Updating from `.56` downloads a 399 MB patch. Full Repair downloads the complete 732 MB Windows package. For a fresh installation, download **Initial-D-Setup-0.3.95.57.zip**, extract it and run **Install Initial D Arcade Stage 3 Reimagined.exe**. Setup includes the full Windows game package.

Have your original English **GDS-0033 CHD** and its matching **317-0384-COM.pic** or **initdv3e.zip** available. On the first launch, setup uses these to generate the arcade assets. Allow time and free space for extraction. After setup, launch **Initial D Arcade Stage 3 Reimagined.exe**.

- Speeds up first launch after a Windows update by reusing verified music scores from the existing game. Setup regenerates missing or edited scores from the disc and decodes course and car textures more quickly.
- Keeps saves, settings, replays and game caches in `UserData` beside the game. The first launch migrates older local player data and keeps conflicting copies for recovery.
- Makes all nine extra tracks optional. Existing installations move their installed tracks into `Mods\Maps`. For a fresh installation, extract any **Initial-D-Track** downloads you want into that folder. Select **Mods** in Time Attack to browse them. [Download mod maps on GameBanana](https://gamebanana.com/games/26479)
- Adds car skins and in-race HUD customization under `Mods`, and opens local replays in the game window.
- Adds the arcade accept/refuse challengers screen and updates online course, music and opponent selection. Players can choose their own race music.
- With **Community Times** off, the in-game leaderboard shows local results from all save slots on this installation.

The Windows x64 ZIP is the same game payload used by both Setup and the in-game updater. The SHA-256 checksums cover the installer, Windows ZIP, update patch and optional tracks.

## 0.3.95-community-replays.56 - November 13, 2026

### Changes since .55

- Fix the race view and HUD appearing upside down when a match is found. Preserve the arcade Challenge Received animation with correctly oriented captured frames.
- Remove the vertical split through the Challenge Received banner by mirroring its original background plate correctly.
- Integrate replay analysis from community PR #12: steering, pedals, RPM, gears, drift/yaw, recorded penalties and speed loss, shift/contact markers, event navigation and section comparisons. Toggle the analysis panel with T or controller D-pad Up.
- Keep online replay telemetry aligned with confirmed simulation frames and preserve current smoke and exhaust effects. Older recordings remain playable; unavailable measurements are labelled as not recorded.
- Improve replay viewer panel layout and playback-speed labels so controls remain readable at smaller resolutions.
- Integrate configurable Start from community PR #3 under Options > Controls. Bind a keyboard key or controller/wheel button; Start is unbound by default, preserving existing controls. Handle held buttons, focus changes, reconnection and rebinding through the current input router.
- Require .56 for new community Time Attack submissions while preserving all existing Season 2 times and local ghosts. Online replay uploads and downloads remain disabled; replay analysis uses personal local recordings.

### Install or update

Both online drivers must update to the same build. Existing installations can use the in-game updater; changed-file patches support public versions .20 through .53 and .55. Fresh installs: extract **Initial-D-Setup-0.3.95.56.zip** and run **Install Initial D.cmd**. Manual installation requires both the Windows-x64 and matching Additional-Courses ZIPs. Supply your own original game data.

This update preserves cars, tuning, battle/aura progress, settings, existing Season 2 records, ghosts, personal recordings, original game data and custom music. It does not start a new season.

### Verification limits

The integrated changes passed focused Start/input and replay-codec checks, confirmed-frame recording tests, local two-player match-found checks, and upright/seam-free graphics checks at three resolutions. These checks do not establish separate-network EOS reliability or physical-wheel compatibility. Replay measurements are diagnostic information, not proof of cheating.

## 0.3.95-community-replays.55 - November 13, 2026

### Changes since .53

- Start fresh Season 2 Time Attack rankings. Close previous-season submissions and preserve old online scores as an administrative archive. Only version .55 can submit new times; old queued runs cannot be relabeled into the new season.
- Reset every local Time Attack board, saved car's Time Attack records and personal-best ghost for Season 2. Preserve cars, tuning, battle/aura progress, settings, identity and ordinary replay recordings. Restoring an older save cannot restore its previous-season times.
- Correct driving's real-time cadence to the original nominal 59.7927 updates per second, removing the roughly 0.35% speed-up from rounding it to 60. Preserve the original per-frame handling, race-time units, tuning and course geometry. Display FPS remains independent.
- Make driving use the original comparison's floating-point mode consistently, including online simulation, instead of inheriting the calling thread's mode. This removes reproduced long-run numerical drift without changing grip, acceleration, tuning or steering curves. The reported large corner-speed advantage is still under investigation.
- Keep keyboard steering's return to centre consistent when an idle controller is connected. Preserve immediate analog steering takeover and centring.
- Restore the original solo oil-surface rule for cards retaining certain Legend opponents. Keep online and imported-course surface rules unchanged.
- Rebuild the eight original courses' minimap road artwork from their navigation paths, with smooth edges at high resolutions. Preserve course shape, arcade tint/transparency, zoom, rotation and responsive position tracking.
- Fix the pale smoke clouds appearing in the rear-view mirror on original tracks. Match the arcade's main-view-only smoke rendering while preserving normal tire smoke, dust and driving physics.
- Add controller vibration for supported Unity gamepads and native Xbox controllers using the original game's road, gear-change and contact calculations. Enable or disable it and adjust strength under Options > Steering & Wheel; default strength is 50%. Output follows the selected controller and stops outside driving, on pause, loss of focus, disconnect or stale simulation.
- Translate the original steering-force and damping calculations, including acceleration/deceleration, saved steering settings and road conditions. Run the feedback calculation with simulation steps, preserve brief vibration events between rendered frames, correct wheel damping parameters, and apply output strength as device gain.
- Correct card uses to count each accepted card session, rather than each race. Continued races and online rematches share that use. A card's final use remains playable through Continue; renewal appears on the next card entry.
- Restore functional card renewal: choose transmission and tuning package, then transfer the card with 50 uses remaining. Keeping the package preserves tuning; changing it follows the original reset rules while keeping engine level, points and records. Cancelling or failing to save preserves the existing card.
- Correct the default minimap scale and colouring using the arcade navigation artwork.
- Correct mirrored minimap turns and opponent positions, align the map to the displayed car position, and smooth road-based rotation without adding a following delay. Retain the arcade colours and wider view.
- Keep the Hold Y music hint available after mode selection through the race-condition selections.
- Restore rear-light trails in attract demonstrations and improve the Legend ending's camera, lighting and recorded effects, including smoke, rain, snow, exhaust flashes, tyre marks and road-contact leaves.
- Correct stationary/replayed smoke and dust behaviour, including unwanted effects in the rear-view mirror.
- Improve controller discovery and reconnection across input backends, online loading readiness and stalled-input recovery, and LAN host address selection.
- Reduce two-car rendering allocations and move leaderboard refresh, ranking processing and pending-upload work away from active racing. Handle larger course rankings and pending queues.
- Improve EOS packet-backlog handling and limit callback bursts. Add an optional local stutter trace for investigating remaining reports.
- Correct Tsubaki fork-island collision and retain the tested Linux/Wine updater fixes.
- Include leaderboard read-cost caching and online-name display corrections in the source update.

### Install or update

Both online drivers should update. Version .55 is required for new Season 2 community Time Attack submissions. Complete a new Time Attack after updating. Previous-season times are excluded from active rankings; online replay uploads/downloads remain disabled.

Existing installations: use the in-game updater. Changed-file patches support .20 through .53. Fresh installs: extract **Initial-D-Setup-0.3.95.55.zip** and run **Install Initial D.cmd**. For manual installation, extract the Windows-x64 and matching Additional-Courses ZIPs into the same folder. Supply your own original game data. Cars, tuning, battle progress, settings, ROMs, ordinary personal replays and custom music are preserved; old Time Attack records and ghosts are reset.

### Verification limits

Card renewal was checked across 1,260 car/package/transmission combinations, original-code reference tests, a natural final-use timeout and muted in-game menu/save checks. Individual fixes have focused native and managed regression evidence. Separate-network EOS races and the broader physical-hardware acceptance matrix remain unverified. This release does not claim a measured 30% FPS improvement or complete arcade parity. Previous per-race card uses are not retroactively refunded without session history.

## 0.3.95-community-replays.53 - October 26, 2026

- Online races now retry stalled input synchronization through the reliable channel. If confirmed race progress cannot recover within 15 seconds, the race ends without recording a result or awarding points, even when pings still arrive.

- Fix menu transition guards retaining ownership of driving controls after entering an online race or rematch. Saved Data mouse input, closed online chat and music controls no longer suppress race input indefinitely; open overlays and their closing frames still consume input.
- Allow focused physical release to clear a covered menu's guard, preventing chat and music transitions from blocking each other. Unfocused neutral samples still cannot rearm menu actions.

Both online drivers should update. Controlled local tests reproduce the old control lock and indefinite synchronization stall, and verify guard release, reliable recovery, neutral disconnects and rematches. The exact reported live incident has not been independently reproduced; EOS testing on two Windows PCs using separate Internet connections remains pending. This update is published at the owner's request before the complete stable acceptance matrix is finished.

Version .53 is required for new community Time Attack submissions. Existing scores are retained; leaderboard replay uploads remain disabled.

## 0.3.95-community-replays.52 - October 26, 2026

This full release combines the stabilization work and subsequent desktop fixes since .51. The owner requested publication before the complete stable acceptance matrix was finished, including real matchmaking and room-code races on two Windows PCs using different Internet connections. Performance improvements vary by track and hardware; this is not a verified universal 30% FPS increase.

- Reduce repeated mesh, HUD, material and input allocations, reuse prepared imported-course geometry, and release obsolete course resources during transitions. Preserve the current graphics and course detail.
- Reduce finish-line replay saving work by sharing serialization between the last run and personal-best ghost. Online leaderboards continue to store times without replays.
- Restore the original Saved Data pages and wire Configuration options to their gameplay settings. Correct selection boxes, widescreen background alignment, and per-car configuration/tuning behavior.
- Restore finish-line-only post-race and session-ending screens, including Internet Ranking/password artwork, effects and car-camera framing. Correct the racer-level-up placement before points and remove the temporary Time Attack finish overlay.
- Restore flashing Continue/rematch selections and allow revving, steering and headlight controls during race introductions. Correct blind-attack HUD visibility.
- Correct car lighting and the floating headlight glow, restore attract-mode lamp illumination and projected headlights, and retain the original light on/off cues. Remove the added random falling-leaf effect.
- Keep engine audio running through network stalls and refresh public rooms after online initialization and while browsing.
- Centralize pause, music and online menu input ownership; suppress held controls across focus changes and menu transitions.
- Recover interrupted online result saves without granting rewards twice. Improve updater recovery, long Windows path handling, localized errors and package verification.

- Derive setup download filenames from the pinned version, fixing a stale core filename, and include standalone recovery tools for interrupted updates.

Existing players can use the in-game updater, with changed-file patches for .20 through .51. New installations use `Initial-D-Setup-0.3.95.52.zip`. Version .52 is required for new community Time Attack submissions; existing leaderboard scores are preserved and leaderboard replay uploads remain disabled. The release notes list the completed checks and remaining verification limits.

## 0.3.95-community-replays.51 - October 18, 2026

- Verify installer downloads using .NET SHA-256 without requiring the PowerShell `Get-FileHash` module.
- Disable community leaderboard replay storage, uploads and downloads, and remove existing online recordings while preserving posted times. New clients submit results without replay files; existing clients can continue posting times. Personal replays and local ghosts are unaffected.
- Add private online-player search by current or previous username, with persistent Player IDs and last-seen history. Admins can ban or unban a registered account while it is offline; renaming preserves the ban. Players enter the directory when they next connect using this update.
- Enforce online-directory bans alongside Epic sanctions before matchmaking and during connected play. Updated clients use a separate compatible-room protocol; existing Epic sanctions continue to apply.
- Fix clipped updater errors: show a short failure summary and Windows launch error number, with scrollable full details, Copy Details, and a manual-download link.
- Add Japanese and Chinese text for the updater error screen. Keep the existing non-elevated installer launch and leave the game open when the helper cannot start.

## 0.3.95-community-replays.50 - October 11, 2026

Restore Quick Match discovery of waiting public hosts and improve EOS connection startup. Both drivers must update for online races. Version .50 is required for new community Time Attack submissions.

- Let Quick Match find waiting public hosts as well as other Quick Match players, restoring a shared matchmaking pool. Prefer public hosts and keep paired drivers in their room. Preserve private-room exclusion and build compatibility checks; filter manual browser results before the search limit.
- Keep the online connection listener ready while player access checks finish and between rooms. Only the verified room opponent can be accepted.
- Retry early EOS connection failures within the existing connection deadline instead of immediately closing the room. Established connections, access denials and cancellation retain their existing behavior.
- Recheck access when a slow connection outlasts the initial verification, withholding game messages until the checks finish instead of rejecting an otherwise valid connection solely because its cached check expired.
- Add connection-stage and routing diagnostics without recording player identities, room codes or credentials.

Existing players can use the in-game updater. Fresh installs: download Initial-D-Setup-0.3.95.50.zip, extract it, and run Install Initial D.cmd. Manual installs: extract both the Windows-x64 and matching Additional-Courses ZIPs into the same folder. Changed-file patches support .20 through .49.

Validation covers discovery, access verification and connection regressions, plus live Windows/Linux transport checks with direct and relayed connections and Quick Match joining a public host. The reported widespread timeout was not reproduced; a full online race/rematch across two PCs has not been verified. No leaderboard or ghost reset is included.

## 0.3.95-community-replays.49 - October 11, 2026

Remove Quick Match's overall three-minute search limit. Both drivers must update for online races. Version .49 is required for new community Time Attack submissions.

- Keep Quick Match searching while the service is responding, until a match is found or the player cancels.
- Preserve timeouts for stalled requests and failed connections. Give an opponent found after a long wait a fresh connection window.
- Preserve cancellation and cleanup when a delayed room response arrives after the search has ended.

Existing players can use the in-game updater. Fresh installs: download Initial-D-Setup-0.3.95.49.zip, extract it, and run Install Initial D.cmd. Manual installs: extract both the Windows-x64 and matching Additional-Courses ZIPs into the same folder. Changed-file patches support .20 through .48.

Validation covers a simulated eight-minute queue, cancellation, stalled requests, late opponent connections, and existing online access checks. No leaderboard or ghost reset is included.

## 0.3.95-community-replays.48 - October 11, 2026

Restore online player counts and add saved online usernames. Both drivers must update for online races. Version .48 is required for new community Time Attack submissions.

- Restore online, queuing and racing counts in Online Battle and on the leaderboard website using EOS activity. Counts cover players running this update, refresh periodically, expire disconnected players, and show a plus sign when the survey limit is reached.
- Require an online username the first time a player opens Online. Save it across launches and use it in rooms, chat and race introductions.
- Add **Change Username** under **Player Details**, available outside a room, queue or race. Renaming preserves the permanent Player ID used for moderation.
- Support controller name entry, keyboard typing, and Japanese/Chinese names. Translate the new screen into Japanese and Simplified Chinese.
- Keep the activity display visible while connecting, showing a dash until current counts are available. Separate EOS activity from reports sent by older Steam builds.

Fresh installs: download Initial-D-Setup-0.3.95.48.zip, extract it, and run Install Initial D.cmd. Manual installs: extract both the Windows-x64 and matching Additional-Courses ZIPs into the same folder. Existing players can use the in-game updater; changed-file patches support .20 through .47.

Validation covers username persistence and input, online sessions and chat, EOS activity lifecycle, and actual Unity menu/controller rendering in English, Japanese and Chinese. Live EOS checks cover queuing, racing, departures and cleanup. Existing leaderboard records and ghosts are retained.

## 0.3.95-community-replays.47 - October 11, 2026

Includes the completed game changes since .46. Both drivers must update for online races. Version .47 is required for new community Time Attack submissions.

- Replace Steam online services with Epic Online Services matchmaking and peer-to-peer connections, with relay fallback when a direct connection cannot be made. Public rooms, private room codes, Quick Match and LAN remain available. No Steam, Epic account sign-in or Epic Launcher is required.
- Add online Player Details with a verified Player ID and administrator online bans through EOS sanctions.
- Correct the Water Cup HUD shape, rim and water surface to match the supplied reference while retaining its motion and spill effects.
- Reset Odawara community leaderboards, individual-car records and their uploaded ghosts/replays for the updated handling. Clear old Odawara local cabinet and save-slot Time Attack records and personal-best ghosts when the updated game loads them. Other tracks and the current season are preserved; old builds and their queued runs cannot repopulate the cleared boards.
- Add administrator resets for online battle level/aura or full battle stats through EOS sanctions. Apply each reset once across all 35 car models, reapply it when older records are restored, and let players earn progress again. Preserve cars, tuning and Time Attack records. Both drivers need the updated build.
- Correct Japanese pre-race battle-record spacing so battle counts, wins and win percentages align with their original Japanese labels, including large totals. Preserve the original Japanese artwork and colors.
- Restore the Japanese type and character-name text on tuning-package cards while retaining the original portraits.
- Translate the remaining custom online loading/result/Continue messages and music-import errors into Japanese and Simplified Chinese. Keep original arcade text and custom-menu language settings independent.
- Restore the original flashing "Boost Off!" warning during online and LAN race introductions when boost is disabled. Read the confirmed match rules so the warning stays accurate after lobby changes and rematches.
- Fix a post-race crash when basic tuning completes on a saved car with advanced engine upgrades. The completion preview now uses the completed-car view instead of interpreting a performance-upgrade index as a basic part. Existing upgrades and points are retained.
- Add a saved Field of View slider under Gameplay, adjustable from 50% to 200% in 1% steps. 100% retains each camera's original view; wider settings reveal more road in races and replays. Rear-view mirrors, HUD layout and original menu/cinematic cameras retain their original framing.
- Add pre-race text chat to online and LAN lobbies, with driver names, scrollable room history and Enter-to-send. Keep chat through connected rematches; typing does not change race settings or ready a driver.
- Restore the original menu music and animated background when both drivers return to the lobby after an online race. Let the menu finish fading in while keeping its timer, car selection and profile changes frozen behind the lobby. Reduce the lobby's background dimming.
- Improve headlight visibility at night on all nine imported courses. Retain the original projected beam and add a bounded brightness lift inside it so dark imported road textures no longer make the headlights look dim. Original D3 courses and daytime lighting are unchanged.
- Restore Odawara's night streetlamp lenses and subtle glows at all 105 authored fixture positions, while retaining the light they cast onto the road, scenery and cars. Correct the local lamp update that left glowing bulbs without road illumination. Daytime appearance is unchanged.
- Fix imported night lighting cutting across uphill roads at camera height by preserving authored lighting normals. Keep Gunsai/Odawara scenery lights fixed in world space so distant lamp pools no longer switch on as they enter the camera's nearest-eight selection; use a small spatial lookup to limit rendering cost.
- Give Odawara Myogi's per-car acceleration and top-speed settings while retaining Tsuchisaka steering, drift, braking and cornering-loss settings. Replace the previous 27.05% acceleration boost. Apply the same setup to solo and online races, both directions and dry/wet conditions.

Fresh installs: download Initial-D-Setup-0.3.95.47.zip, extract it, and run Install Initial D.cmd. Manual installs: extract both the Windows-x64 and matching Additional-Courses ZIPs into the same folder. Existing players can use the in-game updater; changed-file patches support .20 through .46.

Validation covers native gameplay regressions, update/install fixtures, actual Unity builds, and online transport, record-reset and save-recovery checks. EOS service checks cover distinct Windows/Linux identities and direct/relayed connections; a full EOS race/rematch across two PCs has not been verified.

Cars, tuning, settings, other-course records, personal replay-library recordings and custom music are preserved. A verified original GDS-0033 dump is required and is not included.

## 0.3.95-community-replays.46 - October 8, 2026

Includes the completed changes since .45. Update both drivers for online races; .46 is required for new community Time Attack submissions.

- Optimize Gunsai and Odawara scenery and trees, including detail transitions and imported mesh packing. Close scenery and course visibility distances are retained. Measured full-route render time improved on the test PC; gains vary by hardware.
- Reduce installed game size with lossless native asset compression and compressed Unity resources. The same-content comparison saved approximately 1.88 GB (31%). Download size is only slightly smaller. The updater replaces obsolete loose Unity data without touching personal files.
- Add Japanese original-game text textures with English fallback. Add a separate custom-menu language setting for English, Japanese and Simplified Chinese, covering the remake's pause/settings, online, music and other custom menus. These settings are independent.
- Correct replay freecam left/right movement and horizontal mouse look.
- Add the Online setting to hide advantage distance when an opponent turns their headlights off at night (Hidden by default). The existing darker appearance of unlit opponents is retained.
- Correct Odawara clockwise/counter-clockwise labels in course selection, results, online menus and the leaderboard website, without changing route IDs or physics.
- Fix outdated local Gunsai and Odawara Time Attack records surviving the handling update. On first load, unversioned records for these two courses are reset in the shared rankings and each save's personal rankings. The original CSV is preserved beside it as .before-idzero-revision-1.bak. Other courses, tuning, points and saves are preserved; new revision-marked times remain valid. An earlier Odawara-only migration is respected.
- Give Gunsai/Odawara best-time ghosts their own revision, so old-physics ghosts are not used against the revised courses. Existing ghost files and replay archives are preserved.

The community boards are not reset again in this release. Existing published records are retained.

Fresh installs: download Initial-D-Setup-0.3.95.46.zip, extract it, and run Install Initial D.cmd. Manual installs: extract both the Windows-x64 and matching Additional-Courses ZIPs into the same folder. Existing players can use the in-game updater; patches support .20 through .45. This compression update replaces more files than a typical code-only patch.

Setup hotfix (October 8): fix the fresh-install downloader failing with an empty `Join-Path` argument in Windows PowerShell 5.1. Resolve the installation folder after script initialization and preserve failure exit codes in the launcher. If setup failed, download the corrected Setup ZIP again. The game packages and update patches are unchanged.

A verified original GDS-0033 dump is required and is not included. Personal ROMs, saves, replays and custom music are not included in release archives.

## 0.3.95-community-replays.45 - October 7, 2026

This update is required for new community Time Attack submissions. Both drivers must update for online races.

- Gunsai now uses Stage 3 Usui handling in both directions and dry/wet conditions.
- Odawara now uses Stage 3 Tsuchisaka handling, with powered acceleration increased by 27.05% over that setup. Its two-lap route and direction/weather options remain intact.
- Reset the Gunsai and Odawara community leaderboards, including individual-car records, for the new handling. Previous uploaded runs and their replay downloads for these two tracks are removed. Other tracks and the current season are preserved.
- Older builds and their queued runs cannot submit times to the refreshed boards. Personal saves, tuning, local records, local replays, custom music and original ROM files are preserved.

Verified with route/collision/checkpoint and driving tests across both directions, dry/wet and automatic/manual gears, plus online simulations with latency, jitter and packet loss. Two-account Steam play was not newly tested.

Fresh installs: download `Initial-D-Setup-0.3.95.45.zip`, extract it, and run `Install Initial D.cmd`. Manual installs: extract both the Windows-x64 and matching Additional-Courses ZIPs into the same folder. Existing players can use the in-game updater; patches support .20 through .44.

A verified original GDS-0033 dump is required and is not included.

## 0.3.95-community-replays.44 - October 7, 2026

This update is required for new community Time Attack submissions. Both drivers must update for online races.

- Added Gunsai and Odawara with course selection cards, original scenery, collision, race titles, records and replay support.
- Odawara runs two laps with separate clockwise/counterclockwise road layouts. Gunsai offers outbound/inbound routes. Both support day/night and dry/wet conditions and use Stage 3 Myogi handling.
- Added Gunsai and Odawara to the in-game and website leaderboards, including direction/weather and individual-car records. Existing records and replay downloads are preserved.
- All 93 factory paint colors are available on every car, including online opponents and replays. Existing colors and tuning parts are preserved.
- Added a Sun Glare toggle under Display & Graphics.
- Added Free Camera in Replay Viewer, plus separate switches for the game HUD and replay overlay. Use C / Y to cycle cameras, G / left-stick click for the game HUD, and H / Select for the replay overlay.

The new courses use adapted wet scenery from the supplied dry assets. Physical controller freecam and two-account Steam races have not been newly verified. R35 development remains separate.

Existing saves, tuning, records, season 2, replays, custom music and original ROM files are preserved. A verified original GDS-0033 dump is required and is not included.


Fresh installs: download `Initial-D-Setup-0.3.95.44.zip`, extract it, and run `Install Initial D.cmd`. It downloads and verifies both game packages automatically. Manual installs: extract the Windows-x64 ZIP and the matching Additional-Courses ZIP into the same folder.

Existing players: normal updates use one changed-file patch; patches support .20 through .43. Full Repair in .44 fetches both packages automatically. An older updater that falls back to its full download may need one Full Repair after restarting to finish installing the new courses.

## 0.3.95-community-replays.43 - October 7, 2026

This update is required for new community Time Attack submissions. Both drivers must update for online races.

- Added private online rooms, hidden from public listings and Quick Match, with room-code joining.
- Added individual Gear 1â€“6 bindings for manual transmission, including H-shifter inputs. Existing bindings are preserved. Neutral/clutch/reverse simulation is not added.
- Reorganized settings into clearer categories and moved HUD sizes into a dedicated submenu.
- Filled the margins around supported 4:3 menus with extended scrolling blue Initial D artwork.
- Added Original/Balanced track lighting and corrected Special Stage ambient lighting and fog handling.
- Added Map, Water Cup and Off minimap choices, including water movement and impact splashes.
- Restored opponent headlight halos, including rearview visibility, and original online battle-stat artwork.
- Corrected inverted Shomaru Time Attack section maps.
- Corrected imported-track replay bumper-camera height and slope handling.
- Restored recorded driving footage behind Legend ending credits. Some original cinematic effects remain incomplete.
- Optimized HUD/menu rendering by reusing vertex/index buffers and draw commands. HUD CPU time improved 7â€“23% in local tests; this is not an overall FPS increase claim.

Validation includes native regression tests, managed/player input checks, a full-course driving comparison and 45 pixel-identical rendered HUD/menu comparisons. Physical H-shifters and two-account Steam private rooms still need end-to-end testing. Online/later-sector FPS drops, intermittent public connection/collision reports, affected wheel hardware and Linux/Proton updater reports remain under investigation.

Changed-file patches support .20 through .42. Existing saves, tuning, records, season 2, replays, custom music and original ROM files are preserved. A verified original GDS-0033 dump is still required and is not included. R35 development remains separate.

## 0.3.95-community-replays.42 - October 5, 2026

This update is required for new community Time Attack submissions. Both drivers must update for online races.

- Fixed online rooms closing with "Saved car changed" when starting the next race after receiving points and choosing Continue.
- Kept the same save slot, car and automatic/manual choice through rematches, including cars selected from a save's garage.
- Stopped the covered Mode Select screen from counting down or changing the selection behind the online menu.
- Removed the remaining placeholder race-finished panel while the original online result is being confirmed. The arcade result, points and Continue screens remain in place.
- Includes the leaderboard service fixes for delayed submissions, replay storage and restored model records. Leaderboards retain the top 10 overall and the top 10 per car for each course/direction/surface selection.

Verified with 356 native result checks, finish-screen rendering checks, and two real Unity clients completing a connected rematch and starting a second race. Two-account Steam relay behavior was not newly tested.

Changed-file patches support .20 through .41. Existing saves, tuning, records, season 2, replays, custom music and original ROM files are preserved. A verified original GDS-0033 dump is still required and is not included.

## 0.3.95-community-replays.41 - October 4, 2026

This update is required for new community Time Attack submissions. Both drivers must update for online races.

- Replaced the online post-race placeholder panels with the original arcade result and Continue screens.
- Restored the original result artwork, rotating car, animated point counter, sounds, fades and YES/NO selection.
- Preserved tuning-point rewards and battle-level progress. Repeated result messages cannot award points twice.
- Both players choosing Yes returns to Mode Select with the online menu connected. No leaves the room; a player waiting on Yes can still leave.
- Kept settled results and earned points visible when the other driver leaves. Continue uses the original countdown and defaults to No when time expires.
- Added mouse selection on the original YES/NO labels alongside keyboard, controller and wheel navigation. Holding a button across screens does not confirm the next screen accidentally.
- Kept the original Continue screen visible through the rematch handoff, removing the brief placeholder-panel flash.

Includes the connection and Quick Match recovery fixes from .40. Verified with 227 native checks and two two-client LAN scenarios covering connected rematches, a second race, and both leaving cases. Physical controller hardware and two-account Steam relay behavior were not newly tested.

Changed-file patches support .20 through .40. Existing saves, tuning, records, season 2, replays, custom music and original ROM files are preserved. A verified original GDS-0033 dump is still required and is not included.

## 0.3.95-community-replays.40 - October 4, 2026

This update is required for new community Time Attack submissions. Both drivers must update for online races.

- Fixed a race disconnect caused by brief packet loss: input history now waits for the other driver to acknowledge it before being overwritten, allowing the same race to recover.
- Fixed old room searches failing or timing out after an opponent connects and ending the match.
- Quick Match now retries temporary search failures and keeps its waiting room open. Brief Steam service interruptions pause matchmaking and resume it when Steam reconnects.
- Temporary Steam service interruptions no longer immediately close an otherwise working peer connection.
- Added bounded, ordered retries for a full Steam send buffer. Timing messages no longer accumulate behind reliable race controls.
- Improved connection-failure logging, and retained normal handling for actual peer departures, failed connections and prolonged loss.

Verified with simulated packet loss in both directions, two native game instances during live races, and 48 Steam/queue regression checks. Real two-account Steam/relay confirmation is still needed; this release does not claim every reported disconnect is resolved.

Existing saves, tuning, records, season 2, replays, custom music and original ROM files are preserved. A verified original GDS-0033 dump is still required and is not included.

## 0.3.95-community-replays.39 - October 4, 2026

This update is required to submit new community Time Attack times. Both players need the new version for online races.

- Restored original tachometer speed colors. Double Ace uses its original white digits; other fixed-color HUDs no longer get forced red, yellow, blue or rainbow tints. Preserved authored colors and pastel designs.
- Fixed Retrowave/Vaporwave's missing neon drift outline and scrolling grid perspective. Restored missing fifth-gear digits on the 26 affected HUD styles.
- Online races now end when the first car finishes, followed by win/lose, earned points and Continue screens. Both players choosing Yes returns to mode selection with the online menu connected; No leaves the room.
- Online results also award the selected car 1,000 tuning points for participation and another 1,000 for a win. Double timeouts and unfinished disconnects award none.
- Reduced controller interruptions caused by switching between a physical controller and its Steam Input duplicate.
- Corrected the replay bumper-camera transform and restored saved HUD placement. Replay keychains now follow recorded motion, stay still while paused and appear only in bumper view.
- Restored a separate tuning-package choice for stock cars selected through an existing save, while keeping upgraded cars' current tunes. Fixed Bunta's pace resetting after completing level 15.
- Restored leaf debris and original sun-flare artwork on supported base courses, and corrected rear-view mirror height.
- Restored qualifying race-start aura sound effects and tuned Evo III exhaust flashes for the local car and online opponent, including their warm lighting pulses.
- Restored Legend ending credits, photo strips, music and final artwork. The original driving cinematic behind the credits remains unavailable.
- Corrected imported-course names in Discord presence, Tsubaki's analysis-map orientation and the leaderboard's course order.
- Added scrolling crash details, a Copy error details button and a saved error report.

Existing records, season 2, saves, settings, replays, custom music and original ROM files are preserved. A verified original GDS-0033 dump is still required and is not included.

Reports involving physical wheel binding, affected Steam/Proton updater installations, intermittent public online FPS/collisions and some replay or Sadamine camera cases still need affected-player confirmation. This release does not claim those reports are resolved.

## 0.3.95-community-replays.38 - September 27, 2026

This update is required to submit new community Time Attack times.

- Enabled the rear-view mirror in Time Attack, Legend of the Streets, Bunta Challenge and online races with bumper, chase and natural cameras. Time Attack uses the same mirror frame and HUD position/size controls.
- Aligned Tsubaki Line's lower-hairpin collision with both visible guardrails, removing an invisible wall that cut into the approach and preventing the car from passing through the opposite rail. Corrected the rail endpoints in both directions and all weather/time conditions.
- Saved wheel, pedal and shifter bindings now work together across separate devices. Keyboard-only and gamepad selection remain independent, and reconnecting held controls must be released before they activate.
- Restored red/yellow/blue/rainbow speed digits on legacy tachometer families whose imported color textures were identical. Infinity now uses its silver fifth-gear digit on six-speed cars and reserves gold for the highest gear.
- Fixed the solid white roadside strip in wet Tsubaki Line: its untextured shadow now darkens the underlying road instead of covering it with white.
- Fixed blank Sound Room text on Wine/Proton installations without the expected system fonts. The game now includes its own Japanese/Latin font for song titles, controls and search.
- Fixed automatic updates failing when the installation or system temporary folder is reached through a directory link. The updater now resolves those base folders before staging, while still rejecting links inside update contents. Update failures also include their underlying error in the player log.
- Fixed controller recovery getting stuck in online menus when the active device disconnects or changes slots. Reconnecting with a held trigger, stick or pedal now guards that control individually instead of blocking the entire controller; fresh controls and keyboard input remain available.

Fanatec binding and controller fixes have passed synthetic device checks; confirmation on affected physical hardware is still needed. Wine updater and font checks passed; affected Steam/Proton installations still need player confirmation.

Changed-file patches support `.20` through `.37`. Existing leaderboard records, season 2, saves, settings, replays, custom music and original ROM files are preserved. Both online players need this version. A verified original GDS-0033 dump is still required and is not included.

## 0.3.95-community-replays.37 - September 27, 2026

This update is required to submit new community Time Attack times.

- Added Tsubaki Line from Arcade Stage 8, with downhill/uphill, day/night and dry/wet conditions, plus leaderboard support. It uses Arcade Stage 3 Akina handling.
- Corrected Tsubaki sign lettering and texture orientation, and removed overlapping terrain, foliage and barrier faces that caused flickering.
- Added a blue personal-best Time Attack ghost, with an on/off switch in Settings > Gameplay. Your fastest recorded run is saved separately for each save, course, direction and wet/dry condition. Recording continues with the ghost hidden; complete a new run to create a ghost for an old record that has no trajectory.
- Added 26 Season 5 tachometers and 34 dangling ornaments, bringing the selection to 113 imported tachometers and 314 ornaments. Included their recovered artwork and supported animations, with updated gear and drift effects on existing meters.
- Replaced the race music picker with Sound Room: song previews, seeking, title/artist search, collections, sorting, favorites and race-song selection. Automatic music and custom-song import/deletion remain available.
- Added 74 named Season 5 race songs and restored their authored loop points for seamless race playback.
- Raised audio controls to 200%, corrected quiet race-music playback and track normalization, and increased music gain by a further 5.6 dB.

Only `.37` can submit new times. Existing leaderboard records, replay downloads and season 2 remain available. Both online players need this version. Changed-file patches support `.20` through `.36`; the full Windows ZIP supports new installations and Full Repair.

A verified original GDS-0033 dump is still required. No ROM, personal saves or custom music are included. Arcade effects are adapted to this game's telemetry; unavailable original-only indicators are not presented as working.

## 0.3.95-community-replays.36 - September 26, 2026

This update restores graded tachometer drift lights and fixes imported-course visuals.

- Restored blue, green, orange and red drift indicators across all 82 compatible tachometers, including their layered glows and animations. Deeper sustained slides raise the level; brief slip changes, impacts and airborne motion are filtered out.
- Removed repeated grounded car and camera bouncing across Sadamine by anchoring the displayed car to the road; reduced the same chatter on Hakone.
- Fixed flickering overlapping leaf faces on Sadamine trees and roadside forest/bush panels, including faces with different triangle layouts.
- Fixed the Hatsune Miku, Kagamine Rin & Len, and Megurine Luka audio waveforms being hidden inside the meter; bars now extend outward from the dial rim.
- Corrected inverted road shadows on Hakone and Sadamine, including wet-weather masks.
- Fixed overlapping uphill/downhill fences and checkpoint gates on Sadamine.

Drift levels are adapted to this gameâ€™s physics using the recovered artwork and animations; exact arcade thresholds are not claimed.

Community Time Attack submissions require exactly `.36`. Existing times, replays and season 2 are preserved. Both online players need this version. Changed-file patches support `.20` through `.35`; the full Windows ZIP supports new installations and Full Repair.

A verified original GDS-0033 dump is required. No ROM, personal saves or custom music are included.

## 0.3.95-community-replays.35 - September 26, 2026

This update restores the leaderboard after completed Time Attack runs and addresses the reproduced bugs from the Discord bugs channel.

- The post-race leaderboard now appears even when your time is outside the top ten.
- Fixed an invisible collision caused by a retained opponent at the start of a subsequent solo race.
- Fixed blocked shoulder shifting after pausing with the throttle held.
- Fixed controller binding/reconnect locks caused by held wheel selectors or pedals; keyboard input can recover independently.
- Replays now retain the recorded car tune and RPM range, and project headlights onto the road.
- Restored imported tachometer speed-color effects and corrected shift-warning timing.
- Improved default placement and size of wide meters for each camera. Existing custom layouts remain intact; Reset adopts the new placement.
- Improved HUD dragging near screen edges and removed editor outlines.
- AUTO music now selects across 12 race songs without consecutive repeats.
- Increased Evo III backfire volume without changing its trigger timing.
- Fixed the updater rejecting valid Wine C:/Z: aliases.
- Corrected duplicate/ambiguous leaderboard car labels and manufacturer grouping.

Still under investigation: China connectivity, Sadamine camera bumps, intermittent multiplayer contact loss and reported online FPS drops. Physical wheel confirmation is still needed for the controller fixes.

Community Time Attack submissions require exactly `.35`. Existing times, replays and season 2 are preserved. Both online players need this version. Changed-file patches support `.20` through `.34`; the full Windows ZIP supports new installations and Full Repair.

If an older updater fails on Wine/Proton, manually extract the full Windows ZIP over the existing game once. The corrected installer is included in this build.

A verified original GDS-0033 dump is required. No ROM, personal saves or custom music are included.

## 0.3.95-community-replays.34 - September 25, 2026

- Restored missing RPM faces, needle variants and night illumination across the affected meter styles.
- Fixed the Classic dial disappearing or retaining its warning tint.
- Corrected Phoenix gear flashes and Metallic animated gear digits.
- Restored the Steampunk rev-warning glow with its intended opacity.
- Restored Single-family lighting, Racing pedal-mask gradients and the moving Retrowave grid.
- Community Time Attack submissions require exactly `.34`; existing times, replays and the season remain available. Update patches support `.20` through `.33`.

## 0.3.95-community-replays.33 - September 24, 2026

- Corrected the frame and needle alignment of all six Miku meters, including the Silhouette styles.
- Restored missing meter effects, including gear-change flashes, rolling digits, lightning, rotating frames, glow masks and LED sequences.
- Audio-reactive meters now follow the game audio and custom music through a 32-band spectrum.
- Fixed Future-style needle trails so they follow the moving RPM and speed needles.
- Restored Halloween lantern movement when entering and leaving a drift, and corrected night artwork for meters with a single day/night RPM face set.
- Restored authored glow colors and opacity, correcting the washed-out Steampunk lighting while keeping its electrical effects visible.
- Meter effects use consistent presentation timing across frame rates and freeze while paused. Replay effects follow playback speed and reset cleanly when seeking or switching drivers.
- Community Time Attack submissions require exactly `.33`. Existing scores, replays and the current season are preserved. Both online players need this version; changed-file patches are available from `.20` through `.32`.

## 0.3.95-community-replays.32 - September 24, 2026

- HUD resizing now uses a precise percentage slider. Mouse wheel, buttons and controller adjustments change size by 1% without wrapping at the limits; existing saved sizes are preserved.
- HUD customization now opens the layout editor directly. Custom meters and keychains can be moved and resized independently; keychain placement is saved, with separate reset and cancel controls.
- Tachometer needles and hanging ornaments now interpolate between simulation ticks for smoother motion above 60 FPS. Original and imported meters share the same display timing; driving physics and race timing remain unchanged.
- Hanging ornaments now use flexible chains with the recovered joint weights: metal links stay rigid while their joints bend, cord straps flex, and the pendant sways and twists independently. Road bumps and impacts produce vertical bounce that settles naturally; pausing freezes the entire assembly.
- Added 280 recovered 3D hanging ornaments and keychains to Settings > HUD > Customize, with a scrollable picker, animated previews and an Off option. Selected accessories swing with acceleration, braking and cornering and freeze while paused; they work with both original and custom meters.
- HUD customization now includes all 87 recovered meter styles in a scrollable picker, with live previews, per-style needles and digit layouts, and matching day/night and RPM-scale artwork. Existing Original and Stuttgart selections are preserved.
- Added Settings > HUD > Customize with animated previews, shift warnings, pedal indicators and a driver-name plate. The original HUD remains the default; meter size and position still use the HUD layout editor.
- The Stuttgart meter uses live speed, RPM, gear, transmission and pedal inputs, with matching day/night artwork and a tachometer scale selected for the current car's RPM range.
- The Stuttgart DRIFT lamp now lights green during sustained sideways motion and fades as grip returns. Wall contact, airborne movement and low-speed turns do not activate it; its preview is animated in HUD customization.
- Updates now remove completed downloads, staged files and verified rollback copies, including after a restart failure. Startup cleanup also recovers space from safe leftovers from older versions while preserving active updates and unresolved recovery backups.
- Corrected the Time Attack analysis map artwork selection for Tsuchisaka and Shomaru so the full-route trace uses the overview artwork.
- Exclude geometry from cameras that cannot display it before rendering, reducing unnecessary rear-view mirror submissions while preserving the mirror and existing visuals.
- Added Natural as an optional driving camera under Settings > Gameplay > Default Camera. It smooths following and turns, keeps a steady horizon, and gently adjusts distance and field of view with speed.
- Preserved the original Bumper and Chase cameras and the existing saved default. View Change now cycles through Bumper, Chase and Natural.
- Community Time Attack submissions require exactly `.32`. Existing published times, replays and the current season are preserved. Both online players need this version; changed-file patches are available from `.20` through `.31`.

## 0.3.95-community-replays.31 - September 23, 2026

- Added a Custom Music folder beside the game for MP3, OGG and WAV tracks, with deletion available in Select BGM. Updates preserve personal tracks and release packages exclude them.
- Continue and Change Car now offer Automatic or Manual before mode selection, starting on that car's saved transmission. Confirming stores the choice for that car while preserving its name, parts, tuning and progress.
- Back cancels an unconfirmed transmission choice; new cars are saved only after confirmation. Back from mode selection lets players revisit Automatic/Manual.
- Deleting a custom song asks for confirmation with No selected by default. Original files imported from outside the Custom Music folder stay untouched.
- Community Time Attack submissions require exactly `.31`. Existing published times, replays and the current season are preserved. Both online players need this version; changed-file patches are available from `.20` through `.30`.

## 0.3.95-community-replays.30 - September 23, 2026

- Fixed Full Tune skipping the tuning-package choice for stock cars added through Change Car. Each stock car can now choose its own package before upgrades are applied.
- Existing partial and completed tunes keep their package, parts and progress. Saved names, transmission, paint and points are preserved while choosing a package.
- Back returns to car selection without applying an unconfirmed package. Restarting selection cannot skip a new driver's setup.
- Community Time Attack submissions require exactly `.30`; complete a new run after updating. Existing published times, replay downloads and the current season are preserved. Both online players need this version.

## 0.3.95-community-replays.29 - September 23, 2026

- Require the original GDS-0033 disc before starting the game, including replay viewing and the legacy host. Startup verifies the complete supported CHD or CUE/BIN contents; renamed, missing, incomplete or damaged files do not unlock the game.
- Added a `rom` folder beside the executable with setup instructions and a blocking ROM screen offering Check Again, Open ROM Folder and Quit. Updates and Full Repair preserve locally supplied ROM files, which are excluded from release payloads.
- Community Time Attack submissions now require exactly `0.3.95-community-replays.29`. Older queued runs cannot be submitted after updating; complete a new Time Attack on this build. Previously published times and replay downloads remain available.
- Both online players need this version. Changed-file patches are provided from `.20` through `.28`; saves, settings, replays, custom music and locally supplied ROMs are preserved.

## 0.3.95-community-replays.28 - September 23, 2026

- Redesigned save selection with compact pause-menu styling, a car preview, and Continue, Change Car and Delete Save actions.
- Change Car goes directly through make and car selection to mode selection, retaining the driver's name. All 35 cars are available, with each car's parts, tuning and earned tuning progress kept independently within each save. Previously unused cars begin stock; the existing Full Tune option remains available in the pause menu.
- Save slots show the last-used car. Level replaces Wins and uses that car model's existing online aura progression; unreadable history displays an unknown level rather than resetting records.
- Added an "Are you sure?" delete confirmation that starts on No. Only explicitly choosing Yes deletes the selected save.
- Corrected saved-driver name display, including numeric and Japanese glyphs.
- Fixed undescribed controls inherited by Unity's generic HID joystick layouts interfering with wheel and pedal rebinding. Escape now works before capture arms, and cancellation or timeout cannot leave the menu disabled by a held controller input. Held shortcuts do not activate another screen when capture ends.
- Rain tire trails now follow rear-tire road contacts, surface slope and travel direction, and remain fixed on the road while fading. Snow powder and tunnel rain sheltering retain their behavior.
- Both online players need this version. Changed-file patches are provided from `.20` through `.27`; existing saves, settings, replays, custom music and leaderboard times are preserved unless a save is explicitly deleted.

## 0.3.95-community-replays.27 - September 22, 2026

- Fixed online opponents' headlights staying on at night, or off during the day, regardless of the driver's toggle. Both drivers' lights and pop-up lamp animations now follow their independent selections.
- Headlight updates repeat the current state and ignore older packets, so a dropped or reordered update cannot leave the opponent displaying an old setting. Driving physics and race verification are unchanged.
- Reduced redundant integrity scans and repeated folder-resolution work when applying updates. Final file verification, link checks, rollback and damaged-file detection remain in place.
- Update preparation now shows a checked-file count so verification progress remains visible.
- Both online players need this version. Changed-file patches are provided from `.20` through `.26`; personal saves, settings, replays and custom music are preserved.
- Installer improvements apply after `.27` is installed. Installing this update still uses the updater bundled with the previous build.

## 0.3.95-community-replays.26 - September 22, 2026

- Fixed Steam hosting, room searches, joining and Quick Match rejecting builds with the new Special Stage maps because their combined build identifier exceeded the lobby key limit. Lobby keys now hash the complete identity; peer handshakes still verify code, physics and every course fingerprint. Incomplete identities are not cached, and test lobbies remain isolated.
- Fixed the Windows updater incorrectly rejecting ordinary short folder names (such as `NAME~1`) as links. Installation and temporary folders are checked using their expanded names, while actual junctions and symbolic links remain blocked.
- Both online players need this version. Smaller changed-file updates are available from versions `.20` through `.25`; existing saves, settings, replays and custom music are preserved.
- If an older updater still reports "An update path resolves through a link", close the game and extract the full Windows ZIP over the existing installation, replacing game files once to receive the fix.

## 0.3.95-community-replays.25 - September 22, 2026

- Added Momiji Line and the longer Myogi and Usui layouts from Special Stage, using their extracted roads, collision, scenery, trees, spectators and checkpoints.
- Matched their handling to similar Arcade Stage 3 courses: Momiji Line uses Akagi, Myogi (Special Stage) uses Shomaru, and Usui (Special Stage) uses Happogahara. Direction and dry/wet handling variants are preserved.
- Added downhill/uphill and dry/wet Time Attack and online races. These Special Stage packs use their available night scenery.
- Added separate personal records, community leaderboard boards, replay recordings and playback for all three layouts. Existing records and replay downloads are retained.
- Added course-selection artwork and race titles. Section timers scale up for longer sections relative to the handling donor.
- Fixed a forest backdrop appearing across the road on Usui (Special Stage) by restoring the course's original scenery visibility ranges in both directions.
- Corrected the course-selection orientation of Enna Skyline, Myogi (Special Stage), Usui (Special Stage) and Momiji Line to match the original Special Stage maps, with direction labels at the correct endpoints.
- Fixed the pause and race-options headers calling Enna Skyline and the new Special Stage maps Hakone.
- Fixed Discord activity and replay descriptions for the new Special Stage courses.
- Preserved the existing Myogi, Usui, Enna Skyline, Legend and Bunta course selections and behavior.

## 0.3.95-community-replays.24 - September 22, 2026

- New Time Attack course setups default to the left route, Dry and Day where available, instead of inheriting previous race conditions.
- Browsing Akina Snow no longer makes a subsequently selected course default to Wet/Night.
- Manual choices remain selected when moving between condition screens. Happogahara and Enna remain night-only; Akina Snow keeps its required snow/night conditions.

## 0.3.95-community-replays.23 - September 22, 2026

- Fixed flickering Enna Skyline start/finish banner poles by drawing only the facing side of overlapping support surfaces.
- Covers downhill and uphill in dry and wet conditions, including views from behind the banners.

## 0.3.95-community-replays.22 - September 22, 2026

- Fixed mirrored sponsor logos on Hakone in both directions and day/night, dry/wet conditions.
- Fixed Hakone flickering start-banner poles and overlapping START/FINISH graphics by selecting the correct downhill or uphill scenery.
- Preserved the existing Sadamine sign correction and the surrounding scenery, road markings, lighting and geometry.


## 0.3.95-community-replays.21 - September 22, 2026

- Added Online, Queuing and Racing counts to the community leaderboard website.
- Shares fresh game-scoped Steam activity surveys while Community Times is enabled. Counts include older builds using the same activity protocol; expired or unavailable surveys display a dash. Steam search limits display a plus sign.
- Retains the smaller updates, Full Repair and Linux/Wine installer fixes from .20.


## 0.3.95-community-replays.20 - September 22, 2026

- Replaced the PowerShell update installer with a bundled native executable. Update archive validation and staging use the game's existing runtime; applying patches/full repairs, rollback and restart no longer require PowerShell or a separately installed .NET runtime under Wine/Proton.
- Preserved small-patch selection, full repair, checksums, private-file protections and process-exit handoff.

- Added version-specific changed-file updates. Healthy installations download the matching small patch; unchanged files are verified locally. Missing or damaged required files trigger the full package fallback. Interrupted downloads do not silently switch to a large download.
- Added Full Repair under Settings > Gameplay > Updates / Repair, including when already up to date. Saves, settings, replays and custom music remain untouched. The update prompt shows download sizes.
- Releases retain the complete Windows ZIP for new installations, older clients and unsupported patch bases. Builds older than .19 need one full update before they can use patches.

## 0.3.95-community-replays.18 - September 22, 2026

- Redesigned the online browser, room/code entry, lobby, course draw, results and connection-loss UI with compact pause-menu styling. Existing Steam/LAN, controller/wheel navigation, saved cars, transmission, course/rule choices, music, readiness, race and rematch behavior remain available.
- Open rooms use the host's name (for example, Chris Lobby), with three visible rows and an always-visible proportional scrollbar.
- Added namespace-isolated Steam presence for online, queuing and racing counts. It also covers connected users outside race rooms. Counts refresh while the online menu is open; unavailable/stale data shows a dash and capped discovery shows a lower bound with +. Older clients without presence are not included. LAN has no global census.

- Added dry tire smoke using recovered arcade smoke art and bounded road-contact skid ribbons. Effects pause, expire and break across lost contact/teleports; wet races keep their separate spray.
- Enabled authored car reflection geometry with a recovered highlight texture for player and rival cars, with race-only additive highlights.
- Projected car shadows onto the road in online races and replays as well as solo play.
- Separated Engine and Tire Squeal volume under Settings > Audio. Tire PCM now remains separate through the queued mixer, allowing either channel to be muted without muting the other. Existing combined-volume settings migrate to both sliders without changing the player's current balance. Master, music and effects controls retain their behavior.

## 0.3.95-community-replays.15 - September 22, 2026

- Fixed numeric driver-name glyphs on the community website and in replay filename generation. The original digit order is 1â€“9, then 0.
- Corrected the leaderboard car labels for the Sileighty, Lancer Evo V and Evo VI TME while retaining their existing car IDs and records.

- Added a rebindable Toggle headlights action in Settings > Controls: H on keyboard and right-stick click on standard controllers. Existing bindings migrate without replacing assigned controls; wheels can bind their own button. Verified projected lights and popup headlights off/on on original and imported courses.

- Corrected Enna Skyline's mirrored course-selection route, keeping direction labels readable and attached to their endpoints.
- Fixed mirrored Sadamine sponsor banners from either viewing side across day/night and dry/wet conditions. The correction is limited to sponsor logos and preserves the surrounding scenery.

- Corrected the horizontally mirrored Sadamine route outline on the course-selection screen while keeping the direction labels readable.
- Rain now respects the Tsuchisaka tunnel roof. Exterior rain and wet-road tire spray remain visible; verified day/night, both directions and both rain-detail settings.

- Corrected AE86 Levin Tune A turbo audio to start with the Step 3 installation, instead of Step 2. Shared by race, online and replay audio. Step 5 retains its continuous boost loop without turbo release cues; sustained rendered audio passed silence and clipping checks.

- Fixed missing road and incorrect scenery during Akagi uphill race intros by initializing scenery from the actual starting grid before the first driving tick. Camera movement is unchanged. Verified Time Attack, both online grid slots and initial scenery cells for all 18 original course/direction combinations.

- Moved wheel feedback driver calls off the game thread and stopped repeated device discovery during healthy race output. Only the latest fresh force request is sent; pause/focus loss/disconnect cancels queued output. The original force model and finite native effects are unchanged. Verified with simulated slow drivers; physical-wheel FPS verification remains pending.

## 0.3.95-community-replays.14 - September 21, 2026

- Fixed post-race "Original material paint outside palette" crashes by validating saved and packed car colors before rendering. Verified Enna finish/results/Continue with invalid paint data and all 35 cars; saved profiles and upgrades are preserved.
- Added Gameplay > AI Driver Difficulty: Normal, Hard (+5% target pace) and Expert (+10%). Saved per installation and applied at the next Legend of the Streets battle; Bunta Challenge, Time Attack and human opponents are unaffected.
- Added a HUD category in Settings with independent minimap size (100%, 125%, 150%) and zoom-out (Original, Wider/75%, Widest/50%) controls.
- Larger maps scale their road lines and markers while retaining the bottom-left anchor. Zoom-out reveals more road ahead without changing marker size; the original view is the maximum zoom.
- Added independent HUD size controls (50%, 75%, 100%, 125%, 150%) for the timer/section times, complete speedometer/gear display, Time Attack records, Legend opponent portrait panel, online opponent/driver panel, rear-view mirror, Time Extended and accepting-challengers indicator. Each group retains its anchor and scales its labels, numbers and artwork together. Replaces the whole-HUD-only control.
- Time Attack records and Legend/Online battle panels now share one saved position, including portraits, advantage and driver details.
- Added a live HUD editor with a void background, bumper/third-person preview, mouse dragging, independent resizing, mode previews, reset, save and cancel. Countdown and finish/pass/fail/new-record announcements remain fixed.
- Save HUD settings for racing and replay playback. Existing settings retain the original size and zoom until changed.

## 0.3.95-community-replays.13 - September 21, 2026

- Added Enna Skyline to the main game, including scenery, collision data, start title and replay support. Supports downhill/uphill and dry/wet at night, using Akina handling.
- Added Enna to online course selection and community Time Attack rankings, with replay-backed submissions and public replay downloads.
- Restored online car collisions and boost through the shared two-car simulation with prediction and rollback. Both default on; the host can change either before the race, with synchronized rules and readiness resets.
- Smoothed opponent visual corrections and sent fresh online input on simulation ticks. Reduced repeated Steam lobby membership queries during races.
- Fixed mouse selection being overridden by connected controllers in settings, online menus and the replay library.
- Reduced scenery copying and repeated transformed-mesh work during course-sector changes. Buffered replay CSV writing reduces finish-time save overhead while preserving recorded samples.
- Retained mirrors, weather, scenery detail and gameplay features. Performance gains vary by machine; occasional frame-time spikes remain under investigation.

Verification covered all twelve tracks in night/wet conditions (snow on Akina Snow), replay sample and rendered-scene comparisons, menu input checks, and two-player Enna races in all four direction/weather combinations with injected latency, jitter and loss. Online tests ran on one PC; they are not two-account Steam Internet tests.

Both online players must install this update. The updater preserves personal saves, settings, custom music and replays.

## 0.3.95-community-replays.11 - September 20, 2026

- Added a Special Stage tab immediately after Stage 2 with 15 additional PS2 race songs; excluded the 16 songs already represented in the catalog.
- Preserved existing song selections, original song files, and PS2 loop points.
- Added ADX v3 playback; all new songs and repeated loops matched an independent decoder. Controller navigation, selection, and countdown playback passed in Unity.



## 0.3.95-community-replays.10 â€” September 20, 2026

- Restored the arcade race-intro HUD entrance: TIME slides from the left and RECORD / DIFFERENCE / DRIVER slide from the right, with backing strips entering before their labels.
- Restored the Legend of the Streets rival portrait entrance and the delayed player names. Online battle panels use the same entrance timing.
- Uses the original game's slide filters on the race's 60 Hz clock, preserving numeric clocks and stable animation during pause or repeated renders.
- Verified filter output against original instructions, rendered all three HUD modes at three aspect ratios, and checked the Unity pre-race sequence.

## 0.3.95-community-replays.9 â€” September 20, 2026

- Improve Windows frame-cap pacing by waiting immediately before presentation with a high-resolution timer.
- Keep existing FPS choices, VSync behavior, and uncapped rendering.
- Reset pacing after focus changes and long stalls; avoid catch-up bursts and duplicate software limiters.

## 0.3.95-community-replays.8 â€” September 20, 2026

- Restore snowfall and tire snow powder on Akina Snow using original effect textures.
- Keep rain streaks and water trails separate from snow effects.
- Apply Full/Reduced weather detail to snow as well as rain; rename the Graphics setting to Weather & Spray.

## 0.3.95-community-replays.7 â€” September 20, 2026

- Add Discord Rich Presence with the Initial D Arcade Stage 3 title and supplied logo.
- Show menus, race mode, track direction, conditions, opponents, results, and replay activity.
- Add a View Leaderboard button and an on/off setting under Gameplay.
- Keep Discord communication off the race frame loop; no account linking required.

## 0.3.95-community-replays.6 â€” September 20, 2026

- Check GitHub before entering the game; show a Yes/No prompt for newer Windows releases.
- Download and verify accepted updates, install after the game closes, then restart automatically.
- Keep saves, settings, custom music and replays; restore replaced files if installation fails.
- Continue into the game when up to date, declined, or offline.
- Add a manual update check under Gameplay on the title screen.

## 0.3.95-community-replays.5 â€” September 20, 2026

- Combine personal Time Attack bests with current online leaderboard times while connected.
- Keep personal times visible when the online leaderboard is empty.
- Avoid duplicate rows when a personal best is already published.
- Retain personal-only records offline and continue excluding obsolete shared records.

## September 19â€“20, 2026 updates

- Added the replay library to Options, optional Online/Legend recording and required recording for shared Time Attacks.
- Added camera controls, online opponent POV, recorded speed/RPM/movement and reconstructed engine audio.
- Fixed missing replay scenery, including Usui, and Full Tune availability after closing replays.
- Added descriptive replay filenames and public leaderboard replay downloads.
- Reset the community board; require new replay-backed runs from supported builds. Historical uploads are disabled.
- Added MP3, OGG and WAV race music imports.
- Consolidated performance controls into Graphics, retaining mirrors and gameplay features.
- Reduced original-course scenery CPU work and Akagi scenery-update stalls.
- Removed the Time Attack progress percentage and placeholder BEST label.
- Preallocated recording buffers and moved replay compression/save processing off the game thread.

The reported larger sustained FPS drop during recording remains under investigation. Performance improvements vary by machine and track.
