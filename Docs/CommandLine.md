# Command line
`UEDumperCLI` sits next to `UEDumper` and shares its `Configs` and `Projects` folders. It runs the same dump and generators without the interface:

```sh
UEDumperCLI processes --filter shipping
UEDumperCLI dump --process OAR-Win64-Shipping.exe --all
UEDumperCLI dump --process 0x730F6 --engine-version 4.27 --gobjects 0x4B08490 --gnames 0x4ACC140 --save-config --sdk
UEDumperCLI generate --project Projects/OAR-Win64-Shipping/OAR-Win64-Shipping.uedproj --mdk --internal-sdk
UEDumperCLI run-lua --process OAR-Win64-Shipping.exe --project Projects/OAR-Win64-Shipping/OAR-Win64-Shipping.uedproj --script Players.lua
UEDumperCLI export-lua --project Projects/OAR-Win64-Shipping/OAR-Win64-Shipping.uedproj --script Players.lua
UEDumperCLI download-config --game "The Finals" --platform Steam --executable Discovery-d.exe
UEDumperCLI find-offsets --process OAR-Win64-Shipping.exe --save-config
```

- `dump` attaches to the process (name, or PID in decimal or `0x` hex), loads `Configs/<executable>.toml` or `--config`, applies `--engine-version` (`auto`, or a version whose layout is used as is), `--gobjects`, `--gnames` and `--gworld` on top (`--save-config` writes them back), dumps, saves `Projects/<name>/<name>.uedproj` (`--project` sets the name, `--no-save` skips it) and writes the requested files.
- `generate` writes files from a saved project without the game. The project keeps the ProcessEvent index found while dumping, so the internal SDK works offline too.
- `run-lua` runs a Lua script against the game with the [game object API](Lua.md). With `--project` it uses the saved types instead of dumping first. There is no time limit.
- `export-lua` translates a script into C++ (see [Exporting Lua to C++](Lua.md#exporting-lua-to-c)); `--mdk` and `--internal-sdk` pick the targets, both by default.
- `find-offsets` searches the game for GNames, GObjects, GWorld, WorldSignificanceManagers, ProcessEvent and DrawTransition, prints each with how it was found and whether it matches the config, and with `--save-config` writes them into it. `dump` and `run-lua` search for the ones the config and the options leave unset, print what they found, and keep it with `--save-config`.
- `download-config` without `--game` lists the engine configs on Dumpspace (`--filter` narrows it). With `--game` it saves that game's config as `Configs/<executable>.toml`, named after `--process` or `--executable`, with its decryption script where the config points. `--platform` picks one when the game has configs for several.
- Outputs: `--sdk` (`SDK`), `--internal-sdk` (`InternalSDK`), `--mdk` (`MDK`), `--dumpspace`, `--names`, `--objects` (`GObjects.txt`), `--vtables` (`VTables.txt`; both `dump` only, since they read the running game), `--idmap` (`IDAMappings/mappings.idmap`), or `--all`. `--output` changes the folder.
- `--memory-provider HOST:PORT` reads and writes the game's memory through your own provider server instead of the operating system, for `processes`, `dump`, `run-lua` and `find-offsets`. See [Memory providers](MemoryProvider.md).
- `--memory-provider HOST:PORT` reads and writes the game's memory through your own provider server instead of the operating system, for `processes`, `dump`, `run-lua` and `find-offsets`. See [Memory providers](MemoryProvider.md).
- Only errors are printed besides the progress lines; `--verbose` prints the full log. The exit code is 0 on success, 1 for usage errors and 2 when attaching, dumping or writing fails.
