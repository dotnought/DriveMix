# DriveMix

A Windows x64 vehicle mixer for GTA VI 1.0.2.1 under LMB 0.6.3 with VISE 0.7.1. Experimental until tested in game.

## Install

1. Close the game. Make sure VISE 0.7.1 is running with its overlay, script tick and natives enabled.
2. Download the Windows ZIP from [Releases](https://github.com/dotnought/DriveMix/releases). Copy **DriveMix.asi** and **DriveMix.ini** from its plugins folder into the active VISE plugins directory, alongside your other ASIs. Keep an existing INI when updating.
3. Start the game, enter a car and press **F4**. The header shows the current vehicle model hash and the detected engine sound label and hash. The label names a reference car for that sound. Several models can share it.

No REDLINE, trainer, VM6, LMB update or Modmee change is required. DriveMix uses VISE tick and HUD callbacks, polls foreground keyboard state, installs no hooks and writes only its own INI. Modmee's default F5 is separate. Avoid opening two menus that use the same navigation keys. Remove the two files with the game closed to uninstall.

## Controls

| Key | Action |
| --- | --- |
| F4 or configured toggle | Show or hide the mixer |
| Up / Down | Select a row |
| Left / Right | Adjust in 0.05× steps, hold to repeat |
| R | Clear the selected override, or restore a global row to 1.00× |
| Esc | Close |

Change Toggle in the Menu section of DriveMix.ini to F1 through F24 or a Windows virtual key number such as 0x73. Restart after editing. Avoid assigning a navigation key.

## Audio scope

* **Car master** sets the overall gain on the player's current car. It follows the game's category target. There is no verified car-wide profile ID, so this row is global only.
* **Engine + exhaust** sets the default gain for recognized engine profiles. **This profile** replaces that default for a single engine object hash. Press R on this row to follow global changes again. The master and engine gains stack, so increasing both can clip. Start low.
* Values range from 0.00× to 4.00× and default to unity. Zero uses a finite -100 dB attenuation, not a guaranteed digital mute. Gain is converted with 20 log10. The master uses float dB and a temporary easing flag. Engine settings use signed hundredths of a dB measured from the original field, never the previous adjustment.
* Settings follow the occupied car. A shared engine settings object can affect other cars using it while active. DriveMix attempts to restore owned values on exit, profile change and shutdown while the object is still verifiable. It does not traverse traffic. It does not expose unverified independent exhaust, turbo, transmission, tire, suspension, brake, wind or horn gains.
* The mixer checks the current vehicle about every 150 ms while needed and rechecks immediately on input. It matches the live slot against 207 known database IDs on identity changes with bounded retries. No continuous memory scan. Unknown engines hide the engine rows. At unity with no overrides and the menu closed, no vehicle queries are needed.

## Compatibility and testing

The host must report the 1.0.2.1 build, timestamp and image size. DriveMix checks lock signatures, the LMB replacement destination where applicable, executable lookup addresses, car vtable/type, writable fields and database identity. Unknown lock implementations disable audio. Individual audio routine prologues were not independently recovered. This is version-specific native code and access guards cannot guarantee safety. Avoid simultaneous audio editors.

Automated tests cover gain arithmetic, precedence, reset, repeated changes and interrupted restoration. The Windows test loads the DLL through a mock VISE ABI 1.8 table with no game present. Real audio output, profile matching, game transitions, keyboard handling and concurrent operation with Modmee require in-game verification. To check, compare unity with a reduced master, reset it, set an engine override, switch between matching and different profile hashes, then restart and reset the override. Check that Modmee still opens independently.

## Build

Use Visual Studio 2022, x64 C++ tools, the ClangCL toolset and Windows SDK. Headers are included. From the repository root run

```powershell
cmake -S . -B build -A x64 -T ClangCL
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
cmake --install build --config Release --prefix stage
```

The packaged files are under stage. Pushing a version tag matching v* runs the Windows checks and publishes a ZIP and checksum to GitHub Releases. See NOTICE.md for provenance and licensing.
