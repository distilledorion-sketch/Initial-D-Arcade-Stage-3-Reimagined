# Building the game

## Toolchain

- Windows x64.
- Unity **6000.6.0f1**, with Windows Mono build support.
- Visual Studio C++ build tools, including the Windows SDK.
- CMake **3.24 or newer**, available on PATH.
- Git, if cloning rather than downloading the source archive.

```powershell
git clone https://github.com/distilledorion-sketch/Initial-D-Arcade-Stage-3-Reimagined.git
cd Initial-D-Arcade-Stage-3-Reimagined
```

The full runtime data is included. An original Initial D Arcade Stage 3 **GDS-0033** dump is required to play and is not included or copied by the build. Allow disk space for the checkout, Git objects, Unity's Library cache and the built player. The minimal EOS SDK is included as a local Unity package with its original notices. Internet-enabled builds also require the locally ignored game-client configuration described in [Tools/EOS/setup.txt](Tools/EOS/setup.txt); never use an administrator credential.

## Native plugin

Run `Build Native.cmd`. It locates the installed MSVC tools through `vswhere`, configures a Release build and writes `Idas3Unity.dll` into `Assets/Plugins/x86_64`.

The force-feedback plugin is also supplied. To rebuild it after configuring the native project, run the following from an x64 Visual Studio developer shell:

```powershell
cmake --build Native/build-unity-d --target Idas3WheelFeedback
```

For a distributable Windows build, compile the Japanese `Idas3Unity` target in a separate CMake build directory. Set `IDAS3_JAPANESE_PROGRAM` to the extracted Rev C `idas3_main_0C020000.bin` and `IDAS3_PLUGIN_OUTPUT_DIRECTORY` to a separate output folder. Pass that DLL and program to the Windows packager as `--japanese-plugin` and `--japanese-program`, alongside the English `--program`. Setup uses the player's selected disc to restore the matching native library.

## Drawing plugin

`Idas3Draw.dll` draws the original scene, the added tracks and the menus. A built copy is supplied in `Assets/Plugins/x86_64`. To rebuild it, run `Native\fastdraw\build.cmd` (Python 3 and the Visual C++ tools are required), then copy `Native/fastdraw/build/Idas3Draw.dll` over the supplied one. Without the plugin the game falls back to Unity's drawing; `-idas3-classic-draw` forces that.

## Story mode and Special Stage roads

`Tools/GameSetup/disc_added.py` and `Tools/GameSetup/special_stage` make the story, four roads, course reflections and car shadows on the player's PC. They read the player's own discs and need Pillow. Their output is game data: never add it to the repository or a release. The garage and Four Passes pictures are in `Assets/StreamingAssets/ArcadeAccuracy`.

The files say **1.0.0** because the updater in earlier versions only understands three-part numbers; the game shows **1.00**. The build number sent with a Time Attack is `Idas3CommunityTimes.RequiredSubmissionBuild`, which must match the leaderboard service. The 1.00 Windows package was made by adding the changed files to the .72 package, not with a fresh Unity build.

## Unity player

Run `Build Unity.cmd` to build the native plugin and Windows player. The output is `Builds/Current/InitialDUnity.exe`. The script stages all native runtime data and all nine imported courses beside the player.

The Windows package accepts either the English GDS-0033 CHD with its matching security file or the Japanese Rev C GDS-0032C CHD with its matching security file. First launch creates `rom/README.txt` with the accepted filenames. The English player also recognizes the original CUE and three BIN tracks when its assets are already installed. To exercise a new card from the title screen into a race, run `python Tools/check_disc_first_race.py <installed-game> <new-test-folder>` against each regional installation. Test saves go into the new test folder.

Release ZIPs must exclude every `rom/` entry, including the instructions and empty directory entries. First launch creates the folder and instructions locally. This keeps updates compatible with previous installers, whose archive allowlists reject the `rom` directory. Never include or hash players' dumps when packaging a release. See [release patch packaging](Tools/Update-Patches.md).

`Open in Unity.cmd` opens the project for editing. The main scene is `Assets/Scenes/InitialDUnityScene.unity`.

If Unity is installed outside the usual Hub location, set `IDAS3_UNITY_EDITOR` to the full path of `Editor/Unity.exe` before running the build.

The public checkout uses the nine packs in `RuntimeAssets`: `HAKONE`, `SADAMINE`, `ENNA`, `MYOGI_SPECIAL`, `USUI_SPECIAL`, `MOMIJI`, `TSUBAKI`, `GUNSAI` and `ODAWARA`. Private development/staging folders from the maintainer's computer are not required for the normal player build. Some historical diagnostic and asset-extraction tools still require their own input files; they are not part of the normal player build. See [Special Stage imports](docs/special-stage-courses.md) for their provenance and handling choices.

## Tests

For a new Windows release candidate with build provenance, use `python -X utf8 Tools/build_release_candidate.py --original-image D:/reference/idas3_main_0C020000.bin --output Verification/fresh-candidate`. It builds into a new folder, compiles and checks the native plugins, and records source, content, toolchain and player hashes. The reference image is required for the selected native parity tests and is never packaged. Unity needs an active Editor license. See [release verification](docs/release-verification.md) for the evidence scope and subsequent acceptance checks.

Run `python -X utf8 Tools/verify_release.py --suite source` for the maintained source regression suite. It requires Python 3.11+, Visual Studio Roslyn/.NET Framework and the patched Node 24 version specified in `Leaderboard/package.json`. Use `--node` for a Node installation outside PATH. Each run writes a fresh evidence directory and a JSON summary, including failures. See [release verification](docs/release-verification.md) for candidate verification and the remaining release gates.

Native CMake registers tests through CTest. Many asset tests expect this repository's runtime data; independent reference tests also require explicitly configured reference inputs. Build a test target before selecting it with CTest.

The leaderboard tests use Node.js with `node:sqlite` support:

```powershell
cd Leaderboard
node --test test/*.test.mjs
```

These use an in-memory database and do not submit scores or change the live service.

## Leaderboard hosting

The distributed game points at the community service. Building the game does not require deploying a backend.

For a separate service, see `Leaderboard/README.md`. The checked-in Wrangler configuration uses a placeholder database ID. No production database credential, admin key, installation identity or private deployment settings are included.
