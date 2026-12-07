TODO: NEEDS REVIEW

# Port plan: the-real-one → main

This moves the refresh onto main one reviewed step at a time. The backend is mostly finished code, so it gets reviewed and copied over. The UI and hardware rendering aren't finished yet, so they get finished as they're ported, in slices small enough to finish.

A ticked box means that piece is on main. A step's own box gets ticked when everything under it is.

## Ground rules

- **One step, one branch, one PR.** Each step branches from main, and you review every file in it before it merges.
- **There are two kinds of step.**
  - A **port** step brings over code that's already finished: you review it and copy it.
  - A **finish** step brings over code that isn't finished: it gets finished in the port branch and merges when its done list is met.
- **Everything on main works.** Small is fine; half-done isn't. A library screen without filters is complete. A filter button that does nothing isn't. Anything not finished stays on the-real-one until its slice is.
- **A finish step has a done list, written before the step starts.** Once the step starts, the list doesn't grow. New ideas go to a later slice.
- **Navigation comes before any screen.** Focus, controller navigation and the building blocks every screen is made of (buttons, menus, dialogs, lists, grids, text entry) land in steps 19–22.
- **Content components come with the first slice that uses them.** A component nothing on main uses yet stays on the-real-one.
- **A step is done when** main builds, every test target passes, scripts/check-format.sh is clean, and no file in the step still starts with "TODO: NEEDS REVIEW". A finish step also needs every item on its done list checked by hand with mouse, keyboard and controller, and verify-ui passing.
- **the-real-one is frozen.** Nothing new gets written there. It's only the place you copy from. Fixes and finishing work go into the port branch.
- **main.cpp, CMakeLists.txt and resources.qrc aren't steps of their own.** Each step brings over the lines it needs from them.
- **Main's old UI doesn't have to keep working during the port.** Main has to build and pass its tests after every step. The app is usable again from step 22. A fix for the current release, if one is needed before then, branches from the v0.12.2 tag.
- **A step can leave things out.** Anything left out stays on the-real-one, so nothing is lost, and gets a line under "Not ported".

## How to do one step

Branch, copy the step's files over, and remove what they replace:

    git switch -c port/patching main
    git checkout the-real-one -- libs/firelight/patching
    git rm -r src/app/patching tests/app/patching

To find the step's lines in CMakeLists.txt, main.cpp and resources.qrc, diff each one against the-real-one, then copy those lines in by hand:

    git diff main the-real-one -- CMakeLists.txt src/main.cpp resources.qrc

Fix the files on main that still include what the step removed. Then build and test:

    cmake --preset debug-win
    cmake --build build/debug-win
    ctest --test-dir build/debug-win --output-on-failure

Before merging, check that no marker is left:

    grep -rl "TODO: NEEDS REVIEW" <the step's paths>

For a finish step, first cut whatever falls outside the done list, then finish what's left, then check each item on the list by hand.

## Sizes

Sizes are in thousands of lines, measured against main as it is today. **Code** and **Tests** are what you review in that step. Bundled libraries and image or data assets aren't counted. **Replaces** is how much of main's code the step deletes. **Callers** is how many other files on main include a header the step deletes, so it's a rough measure of the extra fixing a step pulls in. It's matched by file name, so it over-counts.

### Backend (port steps)

| # | Step | Code | Tests | Replaces | Callers |
|---|---|---|---|---|---|
| 1 | Ground floor | 0.8 | 0.4 | 0.7 | — |
| 2 | Monitoring lib (pilot) | 0.9 | 0.5 | — | 0 |
| 3 | Patching lib (pilot) | 0.7 | 0.5 | 0.7 | 3 |
| 4 | Audio DSP lib | 1.3 | 1.7 | — | 0 |
| 5 | Media lib | 2.0 | 0.5 | — | 0 |
| 6 | Metadata lib | 1.3 | 0.5 | — | 0 |
| 7 | Platforms | 1.0 | 0.3 | 1.3 | 23 |
| 8 | Saves | 1.2 | 0.6 | 0.6 | 8 |
| 9 | Settings | 4.0 | 3.2 | 0.8 | 10 |
| 10 | Input | 5.9 | 2.8 | 3.3 | 18 |
| 11 | Library | 10.8 | 8.5 | 3.7 | 38 |
| 12 | Discord and mods | 0.3 | — | 0.2 | 2 |
| 13 | Libretro layer | 3.0 | 0.2 | 1.6 | 14 |
| 14 | Achievements | 5.2 | 1.0 | 3.7 | 5 |
| 15 | Audio output | 1.9 | 0.1 | 0.4 | 6 |
| 16 | Emulation service and pacing | 5.6 | 5.9 | 0.7 | 25 |
| 17 | Video output, software path | 1.7 | — | 1.0 | 1 |
| 18 | CLI | 1.7 | 0.4 | — | 0 |

Steps 1–6 come to about 7k lines of code, steps 7–12 to about 23k, and steps 13–18 to about 19k.

Each step only includes or links what main already has or what an earlier step brings. That was checked against every #include and every firelight_* link on the-real-one. The few places where a copied file still reaches a later step are listed in that step, with what gets cut.

### Finish steps

| Step | Code on the-real-one | Tests |
|---|---|---|
| Hardware rendering | 1.7, plus the hardware branches inside the renderer | — |
| Navigation and shell (steps 19–22) | 8.6, plus 5.3 of building blocks | 5.9 |
| Library slices | 7.9 | 2.2 |
| Gameplay slices | 3.2 | — |
| Settings slices | 2.1 | 1.1 |
| Controllers slices | 4.3 | 1.3 |
| Achievements slices | 1.0 | — |
| Content components (the rest of qml/v3/components and qml/v3/old), spread over the slices that use them | 5.7 | 0.7 |

A finish step's size is what's on the-real-one today. Finishing changes it, and what a slice leaves out shrinks it.

## Phase A: foundations (steps 1–6)

These are mostly new code, and they barely touch main.

- [ ] **1. Ground floor.** Repo setup and the shared pieces main already has an older copy of.
  - Repo files
    - [x] .gitattributes
    - [x] .gitignore
    - [ ] .github/workflows
    - [x] scripts/hooks
    - [x] cmake/rcheevos.cmake
    - [x] The thirdparty/libchdr bump
    - [x] CLAUDE.md
    - [x] README.md
    - [x] qtquickcontrols2.conf
    - [x] app_resources.rc.in
    - [x] firelight.manifest
  - Shared code
    - [x] libs/firelight/util, including the timer
    - [x] libs/firelight/activity
    - [x] src/app/activity
    - [x] include/firelight/event_dispatcher.hpp
    - [x] include/firelight/migrations
    - [x] src/app/util
    - [x] src/app/db (the database inspector, which the activity log test uses). On main it's in libs/firelight/util.
  - Tests
    - [x] tests/app/event_dispatcher_test.cpp
    - [x] tests/app/activity. On main it's in libs/firelight/activity/tests.
    - [x] tests/app/migrations
    - [ ] tests/app/db/database_inspector_test.cpp
    - [ ] tests/app/db/daos/play_session_test.cpp
  - [x] Deletes src/later

- [x] **2. Monitoring lib.** Pilot, part 1. Covers libs/firelight/monitoring and its firelight_monitoring_test. It's new, and nothing on main calls it. This step shows what a port costs when there's no fixing to do.
  - The ported monitor gives each recording thread its own buffer behind its own lock, and collect() swaps it for an empty one. That replaces the-real-one's lock-free ring.
  - collect() takes no cursor, Snapshot has no lappedRecords, and records carry threadId instead of threadSlot. MonitorHistory (step 16) and the performance monitor proxy (optional) change to match when they come over.

- [x] **3. Patching lib.** Pilot, part 2: the first step that replaces code on main. This step shows what a replacing port costs.
  - [x] Brings libs/firelight/patching, docs/patching and firelight_patching_test
  - [x] Deletes src/app/patching and tests/app/patching
  - [x] Fixes 3 main files: two in src/app/library, plus src/app/emulator_item.cpp

- [x] **4. Audio DSP lib.** Covers libs/firelight/audio (rate control and resampler) and firelight_audio_test. It's new.

- [ ] **5. Media lib.** Covers libs/firelight/media and firelight_media_test. It's new. Step 17 calls it for screenshots.

- [ ] **6. Metadata lib.** Covers libs/firelight/metadata and firelight_metadata_test. It's new. Step 11 calls it, and brings tests/app/metadata, which tests src/app/metadata.

## Phase B: libs that replace main's code (steps 7–12)

Platforms comes first because input, library, discord, mods and achievements all use it. Input has to come before the libretro layer, which reads input frames.

- [ ] **7. Platforms.**
  - [ ] Brings libs/firelight/platforms and tests/app/platforms
  - [ ] Deletes src/app/platforms and src/app/platform_metadata.hpp
  - [ ] Fixes the 23 main files that include those, spread across library, gui models, mods, libretro, input and emulation
  - Platforms includes nothing from input:
    - ControllerType lists console-native controls instead of a GamepadInput per button, so controller_input_descriptor.hpp stays on the-real-one.
    - The platforms test includes include/firelight/input/gamepad_input.hpp. It's already on main, identical to the-real-one's.
  - The test case DiscExtensionsNameNoPlatform reads the library's disc extension list, so it comes with step 11.

- [ ] **8. Saves.**
  - [ ] Brings libs/firelight/saves, include/firelight/image.hpp (suspend points use it) and firelight_saves_test
  - [ ] Deletes the non-gui half of src/app/saves and tests/app/saves
  - The gui models in src/app/saves/gui come with the gameplay slices.

- [ ] **9. Settings.**
  - [ ] Brings libs/firelight/settings, data/settings (1.9k of the 4.0k lines are the settings catalog JSON), tests/app/settings and firelight_settings_test
  - [ ] Brings src/app/audio/audio_settings.hpp, the audio setting keys that the shipped catalog test checks for. It's only constants.
  - [ ] Deletes src/app/settings

- [ ] **10. Input.**
  - [ ] Brings libs/firelight/input, include/firelight/input, data/shortcuts.json, gamecontrollerdb.txt and firelight_input_test
  - [ ] Brings the three libretro input headers: include/firelight/libretro/retropad.hpp, retropad_provider.hpp and pointer_input_provider.hpp. Main has older copies.
  - [ ] Brings src/app/input/input_settings_applier and its test
  - [ ] Brings tests/app/emulation/fake_input_service.hpp, which that test uses
  - [ ] Deletes src/app/input2 and the non-gui half of src/app/input
  - [ ] Fixes main's old libretro core for the new input headers until step 13 replaces it:
    - getRetropadForPlayerIndex now returns a shared_ptr instead of an optional pointer.
    - The pointer provider changed too.
    - The other main files that include these headers are src/app/input/gui/input_mappings_model.hpp and src/gui/platform_list_model.cpp.
  - [ ] Moves input onto step 7's ControllerTypeId. Input reads each platform's controller types and keys mappings by controller type id (sqlite_controller_repository.cpp, input_mapping.hpp).
  - What stays for later:
    - controller_settings_applier comes with step 16: it listens for emulation starting and stopping.
    - controller_icons.hpp and profile_events.hpp come with the controllers slices. Only the gui models use them.
    - The other tests in tests/app/input test gui models, so they come with the controllers slices too.

- [ ] **11. Library.** The biggest single step: 9.5k of its 10.8k lines are libs/firelight/library.
  - [ ] Brings libs/firelight/library, the non-gui half of src/app/library (variant groups, entry merging), src/app/metadata, tests/app/library, tests/app/metadata, tests/mocks, test_resources and firelight_library_test
  - [ ] Brings the platforms test case DiscExtensionsNameNoPlatform
  - [ ] Deletes main's old library code, its content and userdata database classes, and include/firelight/db
  - [ ] Fixes the 38 main files that include what it replaces. Step 3 already removed some of them.
  - disc_set_list_model_test, entry_list_model_test and folder_list_model_test test the gui models in src/app/library/gui, so they come with the library slices.

- [ ] **12. Discord and mods.** Only src/main.cpp and src/app/manager_accessor.hpp call them.
  - [ ] Brings libs/firelight/discord, libs/firelight/mods and libs/discord
  - [ ] Deletes src/app/discord and the non-gui half of src/app/mods

## Phase C: emulation (steps 13–18)

- [ ] **13. Libretro layer.** Without a presenter, the Vulkan negotiation in core_environment never runs.
  - [ ] src/app/libretro (core registry, environment, input router, the DLL loader)
  - [ ] The rest of include/firelight/libretro, include/libretro and include/firelight/video_frame.hpp
  - [ ] tests/app/libretro
  - [ ] Three core DLLs that main doesn't have: the PS1 core (mednafen_psx_hw), Dolphin and Virtual Boy

- [ ] **14. Achievements.**
  - [ ] Brings libs/firelight/achievements, include/firelight/achievements, tests/app/achievements and tests/app/rcheevos
  - [ ] Deletes src/app/rcheevos and the non-gui half of src/app/achievements
  - [ ] Drops the include of src/app/achievements/gui/achievement_list_sort_filter_model.hpp from ra_client.hpp. Nothing in RAClient uses it.
  - It comes after the libretro layer because RAClient::doFrame takes the core interface, include/firelight/libretro/icore.hpp, and main's old core doesn't implement it.
  - Until this step, main's old achievements code builds against step 13's core: the three calls it makes, getMemoryMap, getMemoryData and getMemorySize, are still there under the same names.

- [ ] **15. Audio output.**
  - [ ] src/app/audio (audio manager, output stream, UI sound player, microphone)
  - [ ] src/app/diagnostics/performance_stats, which the audio manager and output stream report to
  - [ ] tests/app/audio

- [ ] **16. Emulation service and pacing.**
  - [ ] Brings src/app/emulation (service, instance, loop, frame pacer, rate controller, phase estimator, shortcut actions) and the rest of src/app/diagnostics
  - [ ] Brings src/app/service_accessor, src/app/firelight_application.hpp, src/app/qml_message_log, tests/app/emulation and tests/e2e
  - [ ] Brings src/app/input/controller_settings_applier and its test
  - [ ] Moves MonitorHistory to step 2's collect(): no cursor and no lapped count
  - [ ] Deletes src/app/manager_accessor and src/app/emulator_config_manager

- [ ] **17. Video output, software path.**
  - [ ] Brings src/app/emulator_item and src/app/emulator_item_renderer, with the software path only: cores that hand over a frame in memory, which get uploaded as a texture
  - [ ] Brings src/gui/image_qt.hpp and src/gui/game_image_provider, which the renderer uses
  - [ ] Cuts the presenter and the Vulkan context out of the renderer. vulkan_core_context, frame_presenter and the D3D and Vulkan presenters stay on the-real-one.
    - emulator_item_renderer.hpp includes frame_presenter.hpp and vulkan_core_context.hpp, so this step cuts those includes and the hardware branches that use them.
    - 33 lines in the renderer mention the presenter or the Vulkan context.
  - Without a presenter, getPreferredHwRender answers RETRO_HW_CONTEXT_NONE, so hardware cores aren't offered a context.
  - The software path runs on every system, since the upload goes through the RHI whatever backend the window uses.

- [ ] **18. CLI.** Covers src/cli and tests/app/cli. The verify-ui command arrives here, and it starts checking routes in step 22.

## Hardware rendering (finish step)

- [ ] **Hardware rendering.** This is its own finish step, and nothing else depends on it.
  - [ ] Write its done list. It starts with the design question: which display backends (D3D11, Vulkan, Metal, OpenGL) and which core APIs (Vulkan, OpenGL) the first version supports.
  - On the-real-one it covers:
    - [ ] vulkan_core_context: the core renders on Firelight's own Vulkan device, and each finished frame is copied into a shared texture.
    - [ ] IFramePresenter, with a presenter per display backend: D3D11 and Vulkan
    - [ ] The hardware branches inside emulator_item_renderer
  - Today the shared texture is a Windows NT handle and a DXGI format, and makeFramePresenter returns null outside Windows.
  - It goes into the release only if the systems whose cores normally render on the GPU (N64, PSP, GameCube) are in it.

## Phase D: the new UI (finish steps)

Every UI step is a finish step. The order gets the whole loop working on main early, at small size, and then widens it one slice at a time.

The done lists below are drafts, written from reading the code on the-real-one, not from running it. Edit them before a step starts. Once it starts, its list is fixed. Each list has up to four parts:
- **Works:** what has to work, checked by hand. Ticked as each one is checked.
- **Left out:** what's on the-real-one today that waits for a later slice. These have no boxes.
- **Fix:** bugs found while reading. Ticked when fixed.
- **Decide:** open questions to settle before the step starts. Ticked when settled.

### Milestone 1: navigation first (steps 19–22)

Focus, navigation and the building blocks every screen is made of all land, and get checked by hand, before the first screen. After that, each screen only adds what's on it.

- [ ] **19. Tokens.**
  - [ ] Brings qml/v3/singletons, qml/shaders, assets/sfx, assets/fonts (one font added, 23 old ones removed), and the new icons and logo in assets/img
  - [ ] Brings the small shared GUI C++: EventEmitter.h, filesystem_utils, selection_group, image_utils, and src/image_cache, src/network_cache and src/http2config

- [ ] **20. Focus and controller navigation.**
  - [ ] Brings src/gui/focus, focus_info.hpp, focus_action.hpp, qml/v3/focus_nav.js, focus_bump.js, FocusCursor, FLFocusHighlight, FLFocusRing, and src/gui/eventhandlers, which tracks mouse, keyboard or controller mode
  - [ ] Brings the part of QtInputServiceProxy that turns controller presses into navigation keys and supplies the guide bar's button pictures (the two maps at qt_input_service_proxy.cpp:60–178, and the press-to-key code at 195–228). Without it, a controller can't move focus.
  - [ ] Brings the focus tests in tests/app/gui and the qml_tests that cover focus and keys
  - On the-real-one today, all 233 focus-related C++ tests pass. The QML tests are 225 of 228, with every focus test passing; the 3 failures are routing tests, handled in step 22.

- [ ] **21. Interaction building blocks.**
  - [ ] Brings the components every screen's navigation rests on, about 5.3k lines:
    - [ ] Buttons and controls: qml/v3/components/buttons and controls (button, icon button, radio group, segmented control, checkbox, toggle, slider)
    - [ ] Popups, dialogs and menus: FLPopup, FLPopupBehavior, FLPopupSurface, FLDialog, FLPanel, FLToolTip and qml/v3/components/menus
    - [ ] Lists, grids and pages: qml/v3/components/layouts (grid, list, reorder grid, two-column page, scroll bar), FLBrowseView and FLListRow, plus FLPage, FLScrollView and FLDivider from qml/v3/old
    - [ ] Text entry: FLTextField, FLSearchField and the on-screen keyboard (qml/v3/components/keyboard)
    - [ ] Navigation pieces: the guide bar, NavigationTabBar, MenuNavigationItem, NavDrawerButton, Icon, FLInputGlyph and FLSoundEffect
  - [ ] Brings a component bench: a dev route with one of each building block, so focus can be checked by hand before any screen exists. F11 opens it.
    - It starts from qml/components/v2/dev/ComponentGallery.qml (305 lines, not in the branch's build), moved onto these components.
  - [ ] Brings making-a-screen.md
  - Content components still come with the slice that uses them: tiles, setting rows, star rating, color picker, platform icon, suspend point card, core selector.
    - The platform icon brings src/gui/qt_platform_service_proxy, and the core selector brings src/gui/qt_core_registry_proxy.

- [ ] **22. Window shell and routing.**
  - [ ] Brings qml/v3/Main4.qml, MainWindow.qml, titlebar, routing, tests/qml_main.cpp and tests/main.cpp
  - [ ] Deletes the old UI: every QML file on main outside qml/v3, plus src/gui/router
  - [ ] Switches main.cpp from Main3 to Main4. The route table only lists routes that have a finished screen, plus the component bench.
  - [ ] Rewrites the three failing tests in tst_routing.qml against the real route table. They test routes that are gone: /settings as an overlay, /controllers/profiles, /controllers/manage and /shop.

Done list for milestone 1:

Works
- [ ] The app opens on the library, at the window size and position it had last time.
- Moving and resizing the window:
  - [ ] Drag the title bar to move it.
  - [ ] Resize from the left, right and bottom edges and the bottom corners.
  - [ ] Double-click the title bar to maximize, and again to restore the previous size and position.
  - [ ] The minimize, maximize and close buttons work. They only show while you're using the mouse.
- [ ] Fullscreen follows the fullscreen setting.
- The navigation drawer:
  - [ ] It opens with Home or F9 on the keyboard, and with Guide or Select on a controller.
  - [ ] It lists Now Playing, Library and Settings. Picking one goes there and closes the drawer.
- [ ] Now Playing shows "You're not currently playing anything" when no game is running.
- Back:
  - [ ] It works from Escape, a controller's B button, and the title bar's back arrow, which shows only when there's somewhere to go back to.
  - [ ] It walks back through history.
- Focus:
  - [ ] Arrow keys and the d-pad move focus to everything on screen that can take it.
  - [ ] The focus highlight is always on the focused item.
  - [ ] Pressing against an edge bumps instead of losing focus.
- [ ] The guide bar lists the focused item's actions, with button pictures for the keyboard or for the type of controller in use.
- [ ] Moving the mouse switches to mouse mode, and a key or button press switches back.
- [ ] Every controller drives the menus, unless "only player one can navigate menus" is on.
- Checked on the component bench with mouse, keyboard and controller:
  - [ ] Grids and lists: focus moves by row and column, the view scrolls to keep the focused item in sight, and Page Up and Page Down jump.
  - [ ] Menus, dialogs and popups: opening one moves focus into it, and focus can't leave it while it's open. Back closes it, and focus returns to whatever opened it.
  - [ ] Tab bars: "-" and "=" on the keyboard, or the shoulder buttons on a controller, switch tabs.
  - [ ] Sliders change with left and right. Toggles and checkboxes change with Enter or A.
  - [ ] Text fields: with a controller, the on-screen keyboard opens, types, and accepts or cancels.
  - [ ] Sounds play on focus moves and actions.
- [ ] A page that's slow to build shows a spinner.
- [ ] The focus tests and the QML tests pass.
- [ ] verify-ui passes for every route in the table.

Left out
- The "Power" item in the drawer. It has no click handler.
- The dev shortcuts:
  - F10 (disc set window)
  - F8 (on-screen keyboard test, placeholder text "Enter whatever man I don't care")
  - F3, Shift+F3 and Ctrl+F3 (the optional performance monitor)
- Ctrl+F search: it goes with the library search slice. Today it calls activateSearch, which focuses a "searchBar" that TitleBar.qml doesn't have, and the action's label reads "&Copy".
- The user background: the appearance bindings are commented out, so the background is a fixed color. It goes with the appearance slice.
- The commented-out nav rail, toast, route overlay and netplay chips in Main4.qml.

Fix
- [ ] A failed RetroAchievements login from the command line calls "shortcutToast.show", but that Toast is commented out, so the call throws instead of carrying on with the launch (Main4.qml:719).
- [ ] --fullscreen does nothing. MainWindow.qml works out "startFullscreen" from StartupOptions.fullscreenOverride, but the line that applies it is commented out (MainWindow.qml:30–31).
- [ ] FocusCursor.bump reports a bump that didn't happen.
  - It returns true whenever a highlight is registered (FocusCursor.qml:36–53), but FLFocusHighlight._bump returns early when no item has the cursor (FLFocusHighlight.qml:87–90).
  - The bug is hidden today because key release and cursor changes reset Main4's "deadHeld".

Decide
- [ ] There's no way to open the drawer with the mouse. qml/v3/components/navdrawer/NavDrawerButton.qml exists, but nothing uses it.
- [ ] The top edge of the window can't be used to resize it.

### Milestone 2: the loop (steps 23–25)

After this milestone you can scan a folder, see your games, play one, and get back out. That's a releasable app.

- [ ] **23. Library: all games and launch.**
  - [ ] Brings the all-games grid: GameView, GameGridView, GameGridViewItem and GameTile, plus the parts of LibraryPageV2, the library models and their tests that the grid needs

Works
- [ ] Every game in the library shows as a tile with its art, or a placeholder while the art loads or when there's none, and its title.
- [ ] "Showing N games" and the current sort order show above the grid.
- To play:
  - [ ] Double-click a tile, or press Enter or Space, or A on a controller.
  - [ ] The tile does its press animation, and the launch cinematic starts from it.
- [ ] A single click selects a tile without launching it.
- [ ] A game that can't run shows the "cancel" badge on its tile. Trying to play it opens a dialog that says why, from the entry's status text.
- [ ] Page Up and Page Down jump a page. The grid scrolls with the mouse wheel and follows focus.
- [ ] An empty library says there are no games yet and offers a way to the games folder setting from step 25.

Left out
- The Games/Collections tab bar in the title bar, and the "-" and "=" tab-switch keys. They come with the collections slice.
- The filter, sort and view-as buttons. Each one has its own slice.
- The "Edit collection" button. Its click handler does nothing today.
- List view.
- The right-click menu, including the Menu key and Ctrl+Enter. Your uncommitted trim of GameContextMenu, which matches todo.txt's right-click list, goes with that slice.
- The favorite icon on tiles. It comes with the right-click slice, since that's the only place a game gets favorited.
- Multi-select with Ctrl-click and Shift-click, and GridItemSelectionOverlay.
- The F10 disc set window.

Fix
- [ ] The empty-library screen picks at random between "Here's where your games would go IF YOU HAD ANY" and an image loaded from file:///Users/alexcharles/Documents/this-is-where.webp. That file only exists on your Mac, so on any other machine half of all empty libraries show nothing (GameView.qml:399–427).

Decide
- [ ] Whether the achievement count on tiles (the earned/total pill) ships now or with the achievements slices.

- [ ] **24. Gameplay: play and quick menu.**
  - [ ] Brings GameplayPage, EmulatorLoader, NewEmulatorPage, the parts of QuickMenu2 that resume, reset and close, LaunchCinematic, the emulation service proxy, and NowPlayingButton (time played)
  - LaunchCinematic has to come in this step: GameplayPage waits for its "black full" signal before it shows the game.

Works
- Playing from the library:
  - [ ] The launch cinematic zooms from the tile and the game appears.
  - [ ] The library and title bar fade out, and the guide bar hides.
- [ ] Keyboard and controller input reach the game.
- Opening the quick menu:
  - [ ] Home or Escape on the keyboard, or Guide on a controller, pauses the game and opens the quick menu over the blurred game.
  - [ ] The game's audio stops while the quick menu is open.
- [ ] The quick menu shows the game's name and three items:
  - [ ] Resume game.
  - [ ] Reset game, which asks first.
  - [ ] Close game, which asks first.
- [ ] Back, Escape or B resumes the game.
- [ ] Closing the game returns to the library.
- [ ] A game that fails to load returns to the library and says why.
- [ ] While a game runs, Now Playing in the drawer shows its icon, name and time played, and opens the quick menu.
- Only software-rendered systems are covered. Hardware rendering is its own step.

Left out
- The Suspend points and Rewind rows in the quick menu. They're later slices.
  - Rewind doesn't work today: NewEmulatorPage's "onOpenRewindMenuRequested" has "createRewindPoints" commented out (NewEmulatorPage.qml:16–17).
- The achievement unlock popups in NewEmulatorPage. They come with the achievements slices.
- The F3 performance overlay.
- QuickMenu.qml, the 875-line older quick menu. RouteView uses QuickMenu2.

Fix
- [ ] A failed load says nothing. Main4.qml's "onGameLoadFailed" only reveals the cinematic, and GameplayPage's handler only resets its state, so the reason is dropped (Main4.qml:661, GameplayPage.qml:135).
- [ ] Select may open the quick menu in the middle of a game. Not run, only read: qt_input_service_proxy.cpp:66 maps Select to Home, the same key as Guide. Controller presses become key events even while a game is running (qt_input_service_proxy.cpp:210–228). EmulatorLoader opens the quick menu on Home (EmulatorLoader.qml:46).
- [ ] The "open quick menu" shortcut does nothing, because its handler is commented out (GameplayPage.qml:106–108).

Decide
- [ ] Which controller button opens the quick menu during a game.

- [ ] **25. Settings: the frame and the folder setting.**
  - [ ] Brings SettingsScreen, the settings model, setting_binding, the catalog proxy, src/gui/settings_level_shim.hpp, and a games folders section
  - Nothing in the new settings menu lets you add a games folder today. qml/v3/old/settings/DirectorySettings.qml can add, edit and delete folders through ContentDirectoryModel and a FolderDialog, but nothing outside qml/v3/old uses it. It's the starting point for this section.

Works
- [ ] Settings opens from the drawer, with the section list on the left and the open section on the right. Back leaves settings.
- The games folders section:
  - [ ] It lists your folders.
  - [ ] Add one with a folder picker, or remove one.
- [ ] After adding a folder, its games show up in the library without a restart.
- [ ] A game file dropped into a watched folder shows up in the library on its own.
- [ ] With no folders, the section explains what a games folder is. The library's empty-state link lands here.

Left out
- Every other section, until its own slice: Controllers, Video, Audio, General, Picture, Sound, Input, Achievements and About.
  - General shows "Coming soon" today.
  - Appearance and Notifications have pages but aren't in the menu.
- The "Main stuff" header.
- Settings search.

Decide
- [ ] Whether the saves folder from DirectorySettings comes with this section or later.

### Milestone 3: widening slices (step 26 on)

Each slice is its own finish step. They can go in any order once milestone 2 is done, before or after the release. The library slices' done lists come from todo.txt.

**Library**
- [ ] Search (todo.txt I.A-1 and A.1)
- [ ] Sort: ascending/descending toggle, title, last played, date added, most played
- [ ] Filters: clear button, favorites, title, platforms, time played, has achievements, hide unplayable
- [ ] Right-click menu: play, add to favorites, add to collection (no clear button)
- [ ] Grid view options: tile size, tile spacing, show title box, show favorite icon
- [ ] List view (todo.txt says "idk yet", so this starts with a design)
- [ ] Collections: the collections view, the collection grid, create (manual and smart), and reorder
- [ ] Collection filters and sort, with "default/custom" added to sort
- [ ] Collection list view
- [ ] Disc sets and variant groups (DiscSetManager)
- [ ] Game details page (/library/entries/:entryId, which fails verify-ui today)
- [ ] Multi-select (GridItemSelectionOverlay)

These bring the tests for the library gui models (disc_set_list_model_test, entry_list_model_test, folder_list_model_test) and src/gui/platform_list_model as each slice needs them. The platform filter, list view and collection dialog use platform_list_model.

**Gameplay**
- [ ] Save states and suspend points (SuspendPointsPage, src/app/saves/gui, the save manager proxy)
- [ ] Rewind (RewindMenu, RewindList)

**Settings.** One slice per section. Each one brings the setting rows and core options model it needs.
- [ ] Appearance
- [ ] Video
- [ ] Audio
- [ ] Notifications
- [ ] Captures
- [ ] Picture
- [ ] Sound
- [ ] Input
- [ ] Achievements
- [ ] About

**Controllers**
- [ ] The controller list (ControllersSettingsPage, ControllerGridItem)
- [ ] Button mappings, built on the console-native controls from step 7. On the-real-one, input_mappings_model.cpp reads ControllerType's old input list.
- [ ] Analog sensors and tuning
- [ ] Profiles
- [ ] Shortcuts
- [ ] Test controller

These bring the following as each slice needs them:
- src/app/input/gui, src/app/input/controller_icons.hpp and src/app/input/profile_events.hpp
- gamepad_profile_item, the rest of the input service proxy and shortcuts_model
- their tests, including the gui model tests in tests/app/input and fake_controller_repository.hpp
- the button images in assets/img/gamepad-buttons

**Achievements**
- [ ] Sign-in and unlock popups
- [ ] The achievements screen (qml/v3/achievements, src/app/achievements/gui, the achievement service proxy)

## Release

In order:
- [ ] Milestone 2 is done, plus whichever slices you pick. Hardware rendering is included if the GPU-rendered systems are.
- [ ] verify-ui passes.
- [ ] One hand-test pass with a controller and SNES and PS1 games, plus N64 if hardware rendering is in: launch, play, quick menu, save, resume, change a setting.
- [ ] Look for the heap-corruption crash (c0000374) on the render thread with software cores. An older branch had it, and I haven't checked whether it's still there.
- [ ] Tag the release.

## Optional

These can be ported any time after step 22, or left out:
- [ ] **PSP support:** _system/PPSSPP. It's 181 files of PPSSPP's own assets, so there's nothing to review line by line. It needs hardware rendering.
- [ ] **Performance monitor:** qml/v3/monitoring, the performance proxies, and the chart items in src/gui. It's 2.7k lines and a developer tool. Its lappedRecords property goes, since step 2's monitor doesn't lap.

## Not ported

These stay on the-real-one:

- **qml/components/v2.** 26 files, 4.7k lines. The branch's build doesn't include them. They hold the F11 component gallery, the gallery and activity pages, and the library dialogs (art picker, edit dialog, add to folder).
- **The help screen:** assets/help, qml/components/HelpArticle.qml, qml/screens/HelpScreen.qml.
- **The activity, gallery, shop and mods models:** src/app/activity/gui, src/app/media/gui, src/app/mods/gui, the activity buckets and game activity list models, and src/gui/models/shop. main.cpp on the branch registers them, but no new-UI screen uses them. tests/app/media stays with them: its one test covers the gallery's capture list model.
- **The old per-button input descriptors:** libs/firelight/platforms/include/firelight/platforms/controller_input_descriptor.hpp and src/app/input/platform_input_descriptor.hpp. Nothing includes them once ControllerType lists controls.
- **Old UI QML the branch edited but no longer builds:** qml/pages, qml/platforms, qml/achievements, qml/common, FLGameDetailsPanel and its neighbors in qml/components. Main's copies go away in step 22.
- **Docs.** The 24 docs and research files stay behind. A doc comes along only when its step needs it, like making-a-screen.md with step 21.
- **Stray files:** CMakeLists.txt.user, run.log, test.json, TODO.md.
  - [ ] notes.txt and gambatte_options.txt can be deleted from main at any time.

## Changelog

- Nothing merges unless you've reviewed it, so the refresh moves to main piece by piece instead of merging the branch. Every step is its own reviewed PR.
- Steps are ordered by dependency, two small pilot steps come first, and each step has its size and the files it touches on main.
- Graphics is still in flux and has to work across many systems. Step 17 now brings only the software path, which runs everywhere, and hardware rendering became its own finish step that starts with the design question and blocks nothing else.
- The GUI isn't finished, and nothing incomplete should land. UI steps became finish steps with a done list fixed before they start. The UI is split into slices, the loop lands first at small size, and components come with the first slice that uses them.
- Done lists drafted for the shell and the first three slices (library grid, gameplay, settings), from reading the current screens. The launch cinematic moved into the gameplay slice because the launch flow waits on it. The settings slice now builds a games folders section, since the new settings menu has none.
- The order was missing platforms' use of input, so it was checked against every #include and firelight_* link on the-real-one:
  - Achievements moved after the libretro layer, since it needs the core interface. Input is now step 10, library 11, discord and mods 12, libretro 13 and achievements 14.
  - Input brings the three libretro input headers it implements, and fixes main's old core for them.
  - Headers that earlier steps include moved into those steps: the database inspector (ground floor), image.hpp (saves), audio_settings.hpp (settings), performance_stats (audio output), and image_qt and game_image_provider (video output).
  - Tests that test something from a later step moved with it:
    - the metadata service test to library
    - the platform disc extension case to library
    - the gallery capture test to not ported
    - the controller settings applier to emulation
    - the gui model tests to their slices
  - Platforms takes ControllerType's console-native controls, so it doesn't include input.
  - Step 17 says it cuts the presenter and Vulkan context includes out of the renderer.
  - Achievements drops an unused include of a gui header.
  - Files with no step got one.
- Focus and navigation have to work before any screen, so screens can be done one at a time. Milestone 1 now has four steps: tokens, then focus with controller navigation, then the interaction building blocks with a component bench to check them by hand, then the shell. The controller-to-key mapping moved out of the controllers slice, because without it a controller can't navigate at all.
- The monitor's threading had to be worth its complexity. It has one reader polling ten times a second, so step 2 ports a simpler monitor: each thread's buffer sits behind its own lock and gets swapped out on collect. MonitorHistory and the performance monitor proxy adapt to the new collect() when they come over.
- The plan became a checklist so progress can be ticked off. What's already on main is ticked: steps 2, 3 and 4, and the parts of step 1 that landed with them. Step 1's tests/app/db line split into its two files, since neither is on main yet.
