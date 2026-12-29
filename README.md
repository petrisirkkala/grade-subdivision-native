# Grade Subdivision for Dirt Town

**Status: early development.** The currently implemented native plugin is a read-only SDK probe. It does not read or insert native grade sticks yet. The midpoint calculation is isolated from game internals and has unit tests.

The goal is to select two neighbouring grading sticks in the same grading area and insert an intermediate stick whose position and grade mark are linearly interpolated. Existing sticks and intended grade should be preserved. Initial support is single-player.

## Prerequisites

- Windows x64, C++20 compiler and Windows SDK (Visual Studio 2022 or newer with Desktop development with C++).
- Dirt Town 0.2.0, game build 8bc760ee0dcf.
- [Dirt Town Community Loader 4.0.12](https://github.com/Fabinext/DirtTownCommunityLoader/releases/tag/v4.0.12).
- The bundled SDK header is from Community Loader v4.0.12, licensed under MIT; see sdk/LICENSE.

## Build and test

Run **setup.cmd** from a regular Windows command prompt to detect an existing MSVC installation or install Visual Studio 2022 Build Tools with the recommended C++ components via WinGet. Installation may prompt for administrator approval. The script runs the tests and builds the plugin after setup. If a restart is requested, restart Windows and run setup.cmd again.

To build manually, open an **x64 Native Tools Command Prompt for VS** and run the following command.

```bat
build.cmd
```

The build first runs the independent midpoint unit tests, then builds an x64 DLL and stages the plugin manifest and binary in build/grade_subdivision. The first local build and unit test run succeeded with Visual Studio Build Tools 2022 version 17.14.47 (x64) on December 27, 2026. Runtime loading and the read-only probe were verified in the game on the same day.

## Install the development probe

1. Close the game.
2. Copy the build/grade_subdivision directory into the game's mods directory (next to dirttown.exe).
3. In mod_configs/mod_loader.ini, enable `modder mode = true`. For this first investigation, set `hot reload = false`. Save a backup first.
4. Start the game, load a disposable site, press Ctrl+Alt+G. A toast should show the player position; the loader log should contain a matching probe line. Press Ctrl+F6 for the inspector.

No executable or game asset needs to be changed on disk. To remove the probe, close the game and disable its own directory by prefixing the name with an underscore. Restore your previous loader configuration.

## Development roadmap

- [x] Isolate midpoint geometry and validation.
- [x] Prepare minimal native SDK probe and pinned build manifest.
- [x] Compile and run tests with MSVC.
- [x] Verify tick event and read-only probe in a single-player site.
- [ ] Discover actual grade-stick storage and confirm IDs, area membership and correct mark height.
- [ ] Implement a read-only list of grade sticks and preview candidate.
- [ ] Identify the game's native insertion operation and validate topology, grade hold, save/load and rollback.
- [ ] Add a UI and release-ready packaging.

For native function investigation, see RESEARCH.md. Do not copy offsets or code from unrelated proprietary mods.

## License

This project is distributed under the [MIT License](LICENSE). The bundled SDK retains its [upstream MIT license](sdk/LICENSE). No third-party game assets are shipped.
