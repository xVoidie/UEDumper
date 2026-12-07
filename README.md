# UEDumper Remake

The new UEDumper interface, built with [RmlUi](https://github.com/mikke89/RmlUi) instead of ImGui. The look follows the HTML design in `Dumpspace-Designs/uedumper-tool`: the same colours, Inter and JetBrains Mono, and a dark and a light theme.

The app attaches to a running Unreal Engine game, dumps its packages, and writes the SDK, MDK and Dumpspace files from them. Everything it needs about a game lives in one engine config file per game.

## Using it
1. **Project name:** any name with at least 5 characters creates `Projects/<name>` next to the executable. Generated files and the saved project go there.
2. **Running game:** *Find* attaches to a running process by executable name, or by PID in hex or decimal. The list button next to it shows the running processes (name, PID, threads and, on Linux, the main thread name); it can be filtered and sorted, and picking one attaches to it. The step then shows the process and the base address of its main module. On Linux, attaching to another user's process needs root or `CAP_SYS_PTRACE`, and with `kernel.yama.ptrace_scope` above 0 also to processes UEDumper didn't start; on Windows, protected processes need administrator rights. Games running under Wine or Proton work; the main module is the game's `.exe`.
3. **Engine config:** after attaching, UEDumper loads `Configs/<executable>.toml`. Without one, *Set up* opens the engine config dialog: keep the engine version on *Auto* (detected in the game, with the member offsets measured) or pick one to use its layout as is, and enter GObjects, GNames, GWorld, ProcessEvent and DrawTransition as RVAs (`0x4B08490`) or byte signatures (`48 8B 05 ? ? ? ?`), or leave them empty; ProcessEvent and DrawTransition also take their vtable index. Empty ones are searched for in the game when dumping (see [Finding GNames, GObjects, GWorld, ProcessEvent and DrawTransition](#finding-gnames-gobjects-gworld-processevent-and-drawtransition)), and what was found is saved into the config; *Find offsets* searches for all of them right away (GNames first, since GObjects is checked against the name pool), fills the fields, and logs each one it found. Saving writes the file, so the next run of the same game starts ready. See [Engine config](#engine-config) for everything the file can hold. *Dumpspace* lists the configs other users uploaded to [Dumpspace](https://dumpspace.spuckwaffel.com) with their dumps, shows their files, and *Use config* saves the chosen one as `Configs/<executable>.toml` with its decryption script where the config points, then loads it. A downloaded script path has to stay inside `Configs`.
4. **Dump game:** sets up the engine (resolves the offsets and auto-detects the object array, name pool and FName layout), checks the names, groups the objects into packages and generates them, then opens the editor. If a step fails, the error is shown and *Back* returns to the start screen.
5. **Project menu:** *Save project* writes `<name>.uedproj`; *Generate SDK*, *Generate internal SDK*, *Generate MDK*, *Generate Dumpspace files*, *Generate IDA mappings* and *Generate FName dump* write into the project folder, and so do *Generate GObjects dump* and *Generate vtable dump* while the game is attached (`GObjects.txt`: index, address, class and path of every object; `VTables.txt`: the vtable RVA of every class as `<Class>_VFT`, read from its default object). *Generate IDA mappings* writes `IDAMappings/mappings.idmap` in the binary mapping format the IDA exec-functions importer plugin reads: every enum, struct and class with its members, GObjects, GNames, GWorld and ProcessEvent, each class's vtable (`<Class>_VFT`, read from its default object, so only while the game is attached) and the native exec function of every UFunction (`<Class>::<Function>` with its signature). *Generate Dumpspace files* also writes the engine config as `UEDumper.toml` and its decryption script as `UEDumper.lua` next to the JSON files, the names Dumpspace expects for an optional config upload. Right-clicking a package saves just that package as a header.
   The MDK folder is a complete CMake project: the MDK library (`Library`, from [MDK-Lib](https://github.com/xVoidie/MDK-Lib)), the generated `Packages` and `MDKImports.h`, and an `MDKTest` command-line program in `Test`. `Test/GameInfo.hpp` holds the process name and the GWorld offset from the engine config, so `./build.sh` (or `build.bat`) followed by `Output/<platform>/Release/MDKTest` attaches to the game and prints the world, level actors, player controller, pawn and its location. `--help` lists the options.
   *Generate SDK* writes headers with the functions as commented signatures. *Generate internal SDK* writes `InternalSDK`, a CMake project for a DLL that runs inside the game (Windows only; `build.sh` cross-compiles with MinGW-w64, `build.bat` uses MSVC). Every package gets `<Package>.h` with the function declarations and `StaticClass()`, `<Package>_parameters.h` with one `Params::<Class>_<Function>` struct per function (offsets and size checked with `static_assert`), and `<Package>.cpp` with the bodies, which look up the UFunction once and call `ProcessEvent` (static functions on the class default object). `SDK/Offsets.h` holds the GObjects, GNames, GWorld, ProcessEvent and DrawTransition RVAs, the ProcessEvent and DrawTransition vtable indexes and the detected object array, name pool and member layouts; `SDK/Basic.cpp` uses them for `UObject::ObjectCount`, `ObjectAt`, `FindObject<T>`, `GetName`, `GetPathName`, `IsA`, `ProcessEvent` and `FName::ToString`. `Example/Main.cpp` builds `SDKExample.dll`, which logs a few objects and the engine version. The ProcessEvent index is found in the attached game by scanning the UObject vtable; `Engine.ProcessEventIndex` in the engine config overrides it.

6. **Live editor:** starts from the title bar while the game is attached. Add an inspector for a UObject address or for an engine config offset that points to a UObject (such as `GWorld`). Values refresh every 0.5 s; numbers, bools, bitfields and enums can be edited (numbers on Enter) and are written to the game right away. *Find path* searches the dumped structs for member chains from the inspected class to a member name.

*Load project…* lists the saved projects under `Projects/` (or takes a path) and opens one in offline mode, without the live editor.

In the editor, packages and type names open objects, *Define* and *Name* edit unknown bytes, **Ctrl K** searches every object, right-clicking a package opens its menu, **Alt ←/→** moves through a tab's history. Escape or a click outside closes menus and dialogs.

**F8** toggles the RmlUi debugger, which shows the element tree and the computed styles.

## Command line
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
- `run-lua` runs a Lua script against the game with the game object API below. With `--project` it uses the saved types instead of dumping first. There is no time limit.
- `export-lua` translates a script into C++ (see [Exporting Lua to C++](#exporting-lua-to-c)); `--mdk` and `--internal-sdk` pick the targets, both by default.
- `find-offsets` searches the game for GNames, GObjects, GWorld, ProcessEvent and DrawTransition, prints each with how it was found and whether it matches the config, and with `--save-config` writes them into it. `dump` and `run-lua` search for the ones the config and the options leave unset, print what they found, and keep it with `--save-config`.
- `download-config` without `--game` lists the engine configs on Dumpspace (`--filter` narrows it). With `--game` it saves that game's config as `Configs/<executable>.toml`, named after `--process` or `--executable`, with its decryption script where the config points. `--platform` picks one when the game has configs for several.
- Outputs: `--sdk` (`SDK`), `--internal-sdk` (`InternalSDK`), `--mdk` (`MDK`), `--dumpspace`, `--names`, `--objects` (`GObjects.txt`), `--vtables` (`VTables.txt`; both `dump` only, since they read the running game), `--idmap` (`IDAMappings/mappings.idmap`), or `--all`. `--output` changes the folder.
- Only errors are printed besides the progress lines; `--verbose` prints the full log. The exit code is 0 on success, 1 for usage errors and 2 when attaching, dumping or writing fails.

## Settings
The theme, the log level and the MCP server settings are saved to `UEDumper.toml` next to the executable whenever they change:

```toml
[Interface]
LogLevel = 'normal' # or 'all'
Theme = 'dark'      # or 'light'

[Mcp]
Enabled = false
Port = 8765
```

A file that doesn't parse is reported in the log with its line and column, and the defaults are used.

## Lua
`ScriptEngine` (`Source/Script`) runs Lua 5.4 against the attached process. Globals persist between runs, and a run is stopped after 5 seconds. The base, coroutine, string, table, math and utf8 libraries are available; `io`, `os` and `debug` are not.

| Function | Does |
|---|---|
| `Process.IsAttached()`, `Process.Id()`, `Process.Name()` | The attached process |
| `Process.Base()`, `Process.MainModule()` | Main module base address, or a table with `Name`, `Path`, `Base` and `Size` |
| `Process.Modules()`, `Process.FindModule(name)` | All loaded modules, or one by file name |
| `Process.Regions()` | Every mapped memory region as a table with `Base`, `Size`, `Protection` (`rwx` style) and `Path` (empty for anonymous memory) |
| `Process.ReadU8/U16/U32/U64/I8/I16/I32/I64/Float/Double/Pointer(address)` | Read a value; unreadable memory reads as 0. `U64` and `Pointer` values with the top bit set come back as negative Lua integers with the same bits |
| `Process.WriteU8/.../Double(address, value)` | Write a value, returns whether it was written |
| `Process.ReadBytes(address, count)`, `Process.WriteBytes(address, bytes)` | Raw bytes as a Lua string |
| `Process.ReadString(address, maxLength)`, `Process.ReadWideString(address, maxLength)` | Null-terminated text, UTF-16 converted to UTF-8 |
| `Hex(value, width)` | Formats a number as `0x…` |
| `Bits.Rol8/16/32/64(value, count)`, `Bits.Ror8/16/32/64(value, count)` | Rotate within the width; the result is zero-extended |
| `Bits.Bswap16/32/64(value)` | Byte swap |
| `Bits.Clmul(a, b)`, `Bits.ClmulHigh(a, b)` | Low and high 64 bits of the carry-less product (`pclmulqdq`) |
| `Bits.Pshufb(bytes, control)` | `pshufb` on byte strings: each control byte picks `bytes[control & 0xF]`, or zero when its high bit is set |
| `print(...)`, `Log(...)` | Output returned to the caller; `Log` also writes to UEDumper's log |

After a dump, game objects are typed by the dump. Members are read and written by their C++ name; values follow the member's type:

| Function | Does |
|---|---|
| `GetWorld()` | The `UWorld` behind GWorld, or nil |
| `FindObject(path, className)` | The object with that path name if it is a `className` (default `UObject`), or nil |
| `object.Member`, `object.Member = value` | Reads or writes a reflected member. Numbers, enums and booleans become Lua values, object pointers become objects or nil, `FString` and `FName` become strings, structs and `TArray` read through to game memory |
| `object:GetName()`, `object:GetPathName()` | The object's name and path |
| `object:IsA(className)`, `object:Cast(className)`, `object:As(className)` | Class check, checked cast (nil if it isn't one) and unchecked cast |
| `object:Address()`, `struct:Address()` | The address in game memory |
| `#array`, `array[i]`, `ipairs(array)` | Length and 1-based elements of a `TArray` |
| `EnumName.Value` | An enum value, by its C++ name with or without the `EnumName__` prefix |

### Exporting Lua to C++
A script that sticks to the game object API can be translated into C++ for the MDK (external, reads memory) and the internal SDK (a DLL inside the game), so a feature can be written and tried live in Lua and then compiled. `UEDumperCLI export-lua` and the `export_lua` MCP tool write `Scripts/<Name>.hpp` and `Scripts/ScriptRuntime.hpp` into the project's `MDK` and `InternalSDK` folders. The entry point is `Scripts::<Name>::Run(std::ostream& output)`; `print` writes to `output`. Include the header after `MDKImports.h` (after `Memory::Attach`) or `SDK.h`.

```lua
---@param component USceneComponent
---@return string
local function Describe(component)
	local location = component.RelativeLocation
	return "(" .. location.X .. ", " .. location.Y .. ", " .. location.Z .. ")"
end

local world = GetWorld()
if not world then
	return
end

for index, player in ipairs(world.GameState.PlayerArray) do
	local pawn = player.PawnPrivate

	if pawn then
		print(index, player.PlayerNamePrivate, Describe(pawn.RootComponent))
	end
end
```

The exporter checks the script against the dump and reports every problem with its line instead of writing code that wouldn't compile. What it accepts:

- `local` variables only. A variable keeps the type of its first value; one that starts as nil needs `---@type <type>` above it. Types are `integer`, `number`, `boolean`, `string` and class or struct names from the dump.
- Functions at the top level of the script, with `---@param name <type>` for every parameter. The return type comes from the first `return` or `---@return <type>`; functions can't return structs.
- `if`/`elseif`/`else`, `while`, numeric `for` with a literal step, `for index, element in ipairs(array)`, `break`, `return`, `do ... end`.
- Arithmetic with Lua's integer and float rules (`//` and `%` round toward negative infinity, `/` and `^` give floats), comparisons, `and`/`or`/`not` on booleans and objects, `..` on strings and numbers, `#` on arrays and strings, `tostring`, `Hex`, `print`/`Log`, and `math.floor`, `ceil`, `abs`, `sqrt`, `sin`, `cos`, `tan`, `exp`, `atan`, `min`, `max`, `pi`, `huge`.
- Not supported: tables, closures, globals, `pairs`, string library calls, multiple assignment, `Process.*`, array element writes and game functions (UFunctions).
- `FName` members, `GetName`, `GetPathName`, `IsA`, `Cast`, `FindObject` and `As` work for both targets. The MDK versions go through `MDKRuntime`; `IsA`, `Cast` and `FindObject` compare engine class names there (`Actor` for `AActor`).
- `GetWorld()` reads GWorld from the engine config through the `GWorld` decryption hook. Without a GWorld RVA, the MDK version searches GObjects with `MDKRuntime::FindWorld`. The MDK version starts each `Run` with `MDKHandler::NewFrame()`.

## MCP server
*About & settings → MCP server* starts a [Model Context Protocol](https://modelcontextprotocol.io) server on `http://127.0.0.1:<port>/mcp` (Streamable HTTP, JSON responses). It only listens on localhost and refuses requests whose `Origin` isn't localhost. Tool calls run on the UI thread between frames, so they see the same state as the interface.

| Tool | Does |
|---|---|
| `get_process` | Name, PID and main module of the attached process |
| `list_modules` | Loaded modules, optionally filtered by name |
| `read_memory` | Hex dump of up to 4096 bytes |
| `run_lua` | Runs Lua with the API above and returns its output |
| `export_lua` | Exports a Lua script to C++ for the MDK and the internal SDK, or returns the C++ with `write` false |
| `get_log` | The newest log entries |
| `find_types` | Searches dumped classes, structs, enums and functions by name or path |
| `get_type` | One class or struct (supers, size, members with offsets, functions) or enum (values) |
| `find_objects` | Searches the game's live objects by name, class (optionally with subclasses) or exact path |
| `inspect_object` | Current values of an object's or struct's reflected members, nested structs expanded to a depth |
| `get_config` | The engine config as TOML, the resolved offsets, every member offset in effect and the loaded decryption hooks |
| `scan_pattern` | Finds a byte pattern in the main module's code, optionally following the RIP-relative operand |
| `generate` | Writes the SDK, internal SDK, MDK, Dumpspace files, IDA mappings, FName dump, or the GObjects and vtable dumps (with the game attached), into the project folder |
| `list_dumpspace_configs` | The engine configs on Dumpspace, optionally filtered by game name |
| `download_dumpspace_config` | Saves a game's Dumpspace config into `Configs` (named after the attached game or `executable`) and loads it for the attached game, or returns the files with `preview` |
| `find_offsets` | Searches the attached game for GNames, GObjects, GWorld, ProcessEvent and DrawTransition and compares them with the config; `save` writes them into it and reloads it |
| `check_decryption` | Translates the decryption script to C++ like the exports do and reports its hooks or the failing line |

To connect a client, add the address as an HTTP MCP server, for example `claude mcp add --transport http uedumper http://127.0.0.1:8765/mcp`.

## Building
Requirements and commands are the same as the remake: CMake 3.28+, Ninja and a C++23 compiler.

```sh
./build.sh debug                # Linux
./build.sh debug --windows      # Windows, cross-compiled with MinGW-w64
build.bat debug                 # Windows with MSVC
```

`build.sh --fetch-deps` builds the pinned SDL3 and FreeType instead of the installed ones.

The output goes to `Output/<Platform>/<Configuration>/`. The interface files in `Resources/UI` are embedded into `UEDumper`, so the executable runs on its own.

## Dependencies
| Package | Where | Used for |
|---|---|---|
| RmlUi 6.3 | `ThirdParty/RmlUi` (core, debugger, SDL platform and OpenGL 3 renderer) | Interface |
| SDL3 | System on Linux, downloaded on Windows | Window, input, clipboard |
| FreeType | System on Linux, downloaded on Windows | Font rendering for RmlUi |
| stb_image | `ThirdParty/stb` | Loading PNG images |
| nlohmann/json | `ThirdParty/nlohmann` | Sample data and MCP messages |
| toml++ 3.5.1 | `ThirdParty/toml++` | Settings and, later, engine layouts |
| Lua 5.4.9 | `ThirdParty/Lua` | Scripting |
| sol2 3.5.0 | `ThirdParty/sol` | C++ bindings for Lua |
| cpp-httplib 0.70.0 | `ThirdParty/httplib` | HTTP for the MCP server |
| AES | `ThirdParty/AES` | Carried over for the dumper port |
| Inter 4.1, JetBrains Mono 2.304 | `Resources/UI/Fonts` (SIL OFL) | Text and code |
| Font Awesome Free 6.7.2 (Solid) | `Resources/UI/Fonts/FontAwesome-Solid.ttf` (SIL OFL) | Icons |

On Linux the window opens on native Wayland when available and falls back to X11.

The vendored RmlUi has one change: `DataViewFor` sorts before the other views on the same element depth (`ThirdParty/RmlUi/Source/Core/DataViewDefault.cpp`). Without it, shrinking a nested list updates bindings of rows that are about to be removed and logs "Data array index out of bounds".

## Layout
The dumper itself lives in `Source/Core`, built as the static library `uedumper_core` with no UI code. `Source/Script` (`uedumper_script`) and `Source/Mcp` (`uedumper_mcp`) build on it, and front ends under `Source/Apps` link against all three.

| Folder | Contents |
|---|---|
| `Source/Core/Base` | Logger and platform helpers |
| `Source/Core/System` | `Process`: lists and finds running processes, attaches to one, lists its modules and reads and writes its memory. `ProcessLinux.cpp` uses `/proc` and `process_vm_readv`/`writev`, `ProcessWindows.cpp` uses Toolhelp and `Read`/`WriteProcessMemory`. `BytePattern` and `PatternScanner` find signatures in the main module's code (PE `.text` or executable ELF segments) |
| `Source/Core/Engine` | `EngineVersion`, `EngineConfig` (the per-game `.toml` file), `Decryption` (the override layer every read goes through) and `Engine`, which resolves GNames and GObjects, runs detection, computes the member offsets and owns the name pool and object array |
| `Source/Core/Layout` | Member offsets per engine type, one file each (`ObjectOffsets`, `StructOffsets`, `FieldOffsets`, `PropertyOffsets`, ...), computed by `MemberOffsets::Compute` with `RecordBuilder` for MSVC or Itanium padding |
| `Source/Core/NamePool` | `FName`, `NamePoolLayout` and `NamePool`: resolves names from FNamePool (4.23 and later) or the older chunked name array, with a cache and an optional decryptor |
| `Source/Core/ObjectArray` | `ObjectArrayLayout` and `ObjectArray`: reads GObjects, chunked or flat, packed items, chunk padding and an XOR key on the objects pointer |
| `Source/Core/Objects` | Views over remote objects: `UObject`, `UField`, `UStruct`, `UClass`, `UScriptStruct`, `UFunction`, `UEnum` |
| `Source/Core/Properties` | `FField`, `FFieldClass`, `Property` (UObject-based before 4.25, FField-based after) and one view per property type, such as `ArrayProperty` and `StructProperty` |
| `Source/Core/Detection` | Auto-detection of the object array, name pool and FName flags, `MemberDetection`, which measures the member offsets on the live objects, and `OffsetFinder`, which searches the game for GNames, GObjects, GWorld, ProcessEvent and DrawTransition |
| `Source/Core/Reflection` | The dumped model: `Package`, `Struct`, `Member`, `Enum`, `Function`, `FieldType`, and `Database`, which links types across packages, fills gaps with padding members and tracks user overrides |
| `Source/Core/Dump` | `PackageGenerator` (walks GObjects into the database), `TypeResolver` (property to C++ type), predefined structs, the FName and struct definition dumps, and `DumpProgress` for progress and cancelling |
| `Source/Core/Export` | SDK, MDK and Dumpspace generators with the package sorter and the shared `BasicType` definitions |
| `Source/Core/Live` | Live editor backend: `LiveMemory` (refreshed memory blocks), `ValueReader` and value views, container readers, layouts and the `StructGraph` path finder |
| `Source/Core/Project` | `ProjectFile`: saves and loads `.uedproj` projects with the engine config, names and packages |
| `Source/Script` | `ScriptEngine`: Lua state and the time limit. `ProcessBindings` (the `Process` table), `DecryptionScript` (loads the `[Decryption]` hooks), `GameBindings` (game objects typed by the dump) and `GameTypes` (member lookup shared with the exporter) |
| `Source/Script/Export` | `LuaSyntax` (parser for the exportable subset) and `CppExporter` (type checks a script against the dump and writes MDK or internal SDK C++) |
| `Source/Mcp` | `McpServer` (JSON-RPC over HTTP, tool registry, main-thread queue) and `McpTools` (the tools above) |
| `Source/Apps/Desktop` | The RmlUi app, built as `UEDumper`: `Main.cpp`, `Interface.*`, `State.*`, `Session.*` (engine config, engine, database and background jobs), `Workspace.*` (the view of the dumped packages), `Settings.*`, `Automation.*` (script engine and MCP server) |
| `Source/Apps/Cli` | The command line tool, built as `UEDumperCLI` |
| `Source/Apps/Desktop/Platform` | SDL3 window, OpenGL 3 context and the RmlUi system and render interfaces |
| `Source/Apps/Desktop/Windows` | One file per part of the screen: `MenuBar`, `HelloWindow`, `DumpWindow`, `EditorWindow`, `LiveWindow`, `Palette`, `ProcessPicker`, `ProjectPicker`, `EngineConfigDialog`, `LogWindow` |

In the desktop app, `Interface.*` holds the RmlUi context, fonts, the `app` data model, the main document and global keys and clicks. `State.*` is shared by the screens: current screen, open dialog, project, the attached process, toast and the progress dialog. `Session.*` runs dumps, exports and project loads on a worker thread and hands the result back on the UI thread; `Workspace.*` turns the dumped database into the rows the editor shows.

## Engine config
Each game gets one `.toml` file describing its engine. Everything except `Offsets` is optional and falls back to the defaults for the version; `EngineConfig::Save` writes all values out.

```toml
[Engine]
Version = "Auto"          # "Auto" detects it in the game and measures the member offsets; "4.0" to "5.9" uses that version's layout as is
DetectedVersion = "5.3"   # written with Auto: the version found last, used when generating from a saved project
Abi = "msvc"              # or "itanium"
CasePreservingName = false
OutlineNumber = false
ShortPropertySizes = false  # 16-bit ArrayDim and ElementSize (Sea of Thieves)
ProcessEventIndex = -1    # UObject vtable index of ProcessEvent for the internal SDK; -1 finds it in the game
DrawTransitionIndex = -1  # UGameViewportClient vtable index of DrawTransition; -1 finds it in the game

[Offsets.GNames]
Rva = 0x8A0B840

[Offsets.GObjects]
Signature = "48 8B 05 ? ? ? ? 48 8B 0C C8"
Resolve = "relative"      # rip-relative: match + DisplacementOffset, then + InstructionSize
DisplacementOffset = 3
InstructionSize = 7

[NamePool]
AutoDetect = true
Kind = "pool"             # FNamePool (4.23+), or "legacy-flat", "legacy-chunked", "legacy-chunk-table" for older name arrays

[ObjectArray]
AutoDetect = true
InlineChunks = false      # chunk pointers stored in GObjects itself, with the count at +0x1000 (4.8 to 4.10)
PointerXorKey = 0x0

[MemberOffsets]
"UObject.ClassPrivate" = 0x10
"FProperty.Offset_Internal" = 0x4C

[Decryption]
Script = "Decryption/Game.lua"  # relative to the Configs folder
```

Member offsets (`UObject`, `UStruct`, `UFunction`, `UEnum`, `FField`, the property classes and so on) are computed for the version and match the Win64 shipping layouts of the engine sources from 4.0 to 5.9. With `Version = "Auto"`, the version is read from the engine's branch string in the game (`++UE4+Release-4.27`), and the member offsets are then measured on the live objects, so games that changed the engine's layout dump without hand-written offsets. `[MemberOffsets]` overrides single members and always wins; overridden members, and members the decryption script hooks, aren't measured.

The measurement follows known objects and their relations:

| Members | Measured from |
|---|---|
| `UObject.ClassPrivate`, `InternalIndex`, `NamePrivate`, `OuterPrivate`, `ObjectFlags` | The class pointer chain ending in the `Class` class, the object's own array index, names that resolve to identifiers, pointers to other objects, and a small bit mask most objects share |
| `UStruct.SuperStruct`, `Children`, `ChildProperties`, `PropertiesSize`, `MinAlignment`, `UField.Next` | `Class` → `Struct` → `Field` (or `Character` → `Pawn` → `Actor`), the first field a class owns, sibling functions linking to each other, `FColor`/`FGuid` sizes 4 and 0x10, `FTransform` and `APlayerController` alignment |
| `FField.ClassPrivate`, `NamePrivate`, `Next`, `FFieldClass.Name` | The first fields of `FGuid` and `FVector` (`A` → `B`, `X` → `Y`) and their `*Property` field classes |
| `UEnum.Names` | Enums whose name arrays start with a readable name |
| `UClass.ClassCastFlags`, `ClassDefaultObject` | `AActor`'s `CASTCLASS_AActor` next to `UClass`'s own cast flags (`UScriptStruct` and `UEnum` before 4.12), and `AActor`/`UObject` pointing to `Default__Actor`/`Default__Object`; `ClassFlags` and `ClassWithin` move with the cast flags |
| `UFunction.FunctionFlags`, `Func` | `WasInputKeyJustReleased`'s flags and an exec function's, and the code pointer every function carries |
| `Property.ElementSize`, `ArrayDim`, `Offset_Internal`, `PropertyFlags` | The `FGuid` and `FColor` members (size 4, one element, offsets 0, 1 and 8, their flags) |
| `ObjectPropertyBase.PropertyClass`, `StructProperty.Struct`, `ByteProperty.Enum`, `EnumProperty`, `BoolProperty`, `ArrayProperty.Inner` | `AController::PlayerState`/`Pawn`, `FTwoVectors`, `FCollisionResponseContainer`, `CreationMethod`/`AutoPossessAI`, a native bool of `UEngine`, `UGameViewportClient::DebugProperties` |

Members that aren't measured themselves move with their neighbours: the other property classes with `PropertyClass`, the other `UFunction` members with `FunctionFlags`, `UEnum.CppForm` with `Names`. The values that differ from the version's layout go to `[MeasuredMemberOffsets]` in the saved project, so generating from it later uses them, and the detection summary lists them. In the engine config dialog, *Find offsets* measures them too and lists each one, highlighting the ones that differ from the layout along with the layout's value; *Save* stores those. Detection is skipped when the decryption script decrypts `UObject.ClassPrivate`, `NamePrivate` or `OuterPrivate`, since every measurement reads those.

### Finding GNames, GObjects, GWorld, ProcessEvent and DrawTransition
GNames and GObjects that the config leaves empty are searched for before the engine is set up, and GWorld once the objects can be read. The search reads the main module's code and data once and validates every candidate with the same detection that reads the layouts:

- **GNames**: every global the code references through a RIP-relative `lea`, `mov`, `cmp` and similar is tried as an `FNamePool`, as an older name array, and as a pointer to either. Candidates are ranked by how many pool blocks start with a valid entry, then by how often they're referenced, and when GObjects is known, the pool that names its first object `CoreUObject` wins. When nothing is referenced directly, the globals used in the functions that reference strings like `ERROR_NAME_SIZE_EXCEEDED` or `FName::AppendString` are tried (functions come from `.pdata`, or a window around the reference on ELF), and last every pointer in writable data that leads to a `None` entry.
- **GObjects**: every slot in writable data, and every referenced global, that holds an array pointer and a sane count header is read as an object array. It needs a recognized item layout and either 16 of its first 32 objects with a vtable in the module, or a first object that is the `CoreUObject` package; the most convincing array wins.
- **GWorld**: the one global in writable data that holds a loaded `World` (not its default object). When several do, the one used next to the `UEngine::GetWorldFromContextObject` message or `r.OneFrameThreadLag` is taken.
- **ProcessEvent**: the function at the ProcessEvent vtable index of the first object, jump thunks followed.
- **DrawTransition**: `UGameViewportClient::DrawTransition` and its vtable index. The function that references the loading screen strings (`LoadingMessage`, `SavingMessage`, `ConnectingMessage` and so on; split-off `.pdata` fragments count toward their parent function) is looked for among `Default__GameViewportClient`'s vtable entries 0x40 to 0xBF, directly or through up to four calls or jumps, entries that reach it in fewer steps first. Known DrawTransition prologues are the fallback. The index goes to `[Engine] DrawTransitionIndex`.

These run with every engine setup that lacks them, and what's found is kept like GNames and GObjects. `SDK/Offsets.h` gets `ProcessEvent`, `DrawTransition` and `DrawTransitionIndex`, and the Dumpspace offsets `OFFSET_PROCESSEVENT`, `OFFSET_DRAWTRANSITION` and `INDEX_DRAWTRANSITION`.

Two members the engine doesn't reflect are measured on the live objects and added to the dumped classes, so the SDK, the MDK and Dumpspace have them: `ULevel::Actors` (the first array between the `FURL` and `OwningWorld` that starts with an actor) and `AActor::OwnedComponents`. For that one, every candidate container between `RootComponent` and the component arrays has to hold the actor's root component and only components whose outer is the actor; up to 400 actors (or actor default objects in a menu) vote, and the element stride tells a `TArray` (8 bytes) from a `TSet` (16).

Encrypted globals aren't found this way; set them in the config or find them with `Find` hooks in the decryption script. A GWorld that the script decrypts is never searched for generically.

### Decryption
Games that encrypt pointers, indexes or names get a Lua script under `[Decryption] Script`. Every read the dumper makes goes through one override layer, so the script can replace any value before it is used. It fills the `Decrypt` table; each hook gets the value as read and the address it was read from, and returns the decrypted value. A hook may ignore the value and compute the result itself, for example from wider encrypted data it reads through `Process`:

```lua
Decrypt["GObjects.Objects"] = function(value, address)
	return value ~ 0x8375
end

Decrypt["UObject.ClassPrivate"] = function(value, address)
	return (value ~ Process.ReadU64(Process.Base() + 0x5A1B2C0)) & 0x0000FFFFFFFFFFFF
end

Decrypt["FName.Entry"] = function(bytes, index)
	local decrypted = {}

	for position = 1, #bytes do
		decrypted[position] = string.char(bytes:byte(position) ~ 0x2A)
	end

	return table.concat(decrypted)
end
```

| Hook | Value |
|---|---|
| Any `[MemberOffsets]` name (`UObject.ClassPrivate`, `UObject.OuterPrivate`, `UStruct.SuperStruct`, `FField.Next`, `FProperty.Offset_Internal`, `FName.ComparisonIndex`, `FName.Number` and the rest) | The member as read, zero-extended to 64 bits; the result is cut back to the member's size. The address is the object plus the member offset |
| `UObject.NamePrivate`, `FField.NamePrivate`, `FFieldClass.Name` | The first 8 bytes of that object's FName as one value (`ComparisonIndex` in the low half, `Number` in the high half); returns them decrypted. Each owner can use its own scheme. The `FName.*` member hooks apply to every FName afterwards |
| `GObjects.Address`, `GNames.Address` | The resolved GObjects and GNames address, for globals that only hold an encrypted pointer to the real array or pool. Applied before layout detection |
| `GObjects.Objects` | The object list pointer (after `PointerXorKey`) |
| `GObjects.Chunk` | Each chunk pointer of a chunked object array |
| `GObjects.Item` | The `UObject*` taken from an `FUObjectItem` |
| `GObjects.ItemAddress` | `function(itemAddress, index)`: where the `FUObjectItem` of that index is (0 when no chunk was found), for arrays with scrambled index math. When set, objects are read one by one instead of in bulk |
| `GObjects.NumElements`, `GObjects.MaxElements`, `GObjects.NumChunks` | The object array counts |
| `GNames.Block` | Name pool block pointers, and the chunk table and chunk pointers of the older name arrays |
| `GNames.Entry` | `FNameEntry*` pointers of the older name arrays |
| `GNames.EntryAddress` | `function(entryAddress, index)`: where the entry of that name index is (0 when no block was found), for pools that compute entry pointers differently. The header and name hooks still run on that entry |
| `GNames.Resolve` | `function(index)`: the whole name as a string, or nil to read it from the pool as usual |
| `FName.Header` | The 16-bit name pool entry header (wide flag and length) |
| `FName.Character` | `function(character, position, length, wide)`: one name character before UTF-16 decoding (a byte, or a 16-bit unit when `wide` is true), its position and the name's length in characters; returns the decrypted character. Runs before `FName.Entry`. Older name arrays pass the whole 1024-byte buffer |
| `FName.Entry` | `function(bytes, index)`: the raw name bytes before UTF-16 decoding (the whole 1024-byte buffer for the older name arrays, cut at the first zero afterwards) |
| `GWorld` | The world pointer read from GWorld |

Games whose globals the generic search can't find (see [Finding GNames, GObjects, GWorld, ProcessEvent and DrawTransition](#finding-gnames-gobjects-gworld-processevent-and-drawtransition)) can find them in the script. `Find["GNames"]`, `Find["GObjects"]` and `Find["GWorld"]` take no arguments and return the address to store as that offset (before the `.Address` hooks), or nil when nothing was found; when one is set, the generic search for that global is skipped. `Process.FindPattern(signature)` returns every match of an IDA-style signature in the main module's code, so a hook can check each match itself:

```lua
Find["GNames"] = function()
	for _, match in ipairs(Process.FindPattern("48 8D 0D ? ? ? ? E8 ? ? ? ? C6 05 ? ? ? ? 01")) do
		local pool = match + 7 + Process.ReadI32(match + 3)

		if Process.ReadU64(pool + 0x10) ~= 0 then
			return pool
		end
	end
end
```

Hooks run in their own Lua state with the `Process` functions, `Bits`, `Hex` and `Log`, and are called one at a time; Lua tables keep state between calls, such as per-object caches of decrypted headers. An unknown hook name stops the engine setup; a hook that fails or returns the wrong type is logged once and the raw value is used. Apart from the two address hooks, layout auto-detection reads raw values, so for games with encrypted names or objects turn `AutoDetect` off and set the layouts in the config. The plain SDK headers only describe the layout and don't decrypt.

#### Decryption in the MDK and the internal SDK
When the config has a decryption script, generating the MDK or the internal SDK translates it to C++, into `Runtime/Decryption.hpp` (MDK) or `SDK/Decryption.h` (internal SDK, which reads memory directly). The translation fails the MDK with the line and the reason when the script uses something outside this subset:

- Integers are 64-bit with Lua's wrap-around, shift, comparison, `//` and `%` rules; booleans; tables of integers indexed by integers (`{}`, `{1, 2}`, `t[k]`, `t[k] = v`, `t[k] = nil`, `t[k] == nil`). No floats, strings, `/`, `^`, `..` or `#`.
- `if`, `while`, numeric `for` with a constant step, `do`, `break`, `return` with several values, and `a and b or c` as a conditional value. Conditions have to be booleans.
- Functions are defined at the top of the script, take integers, and can't call themselves. Hooks are assigned at the top as `Decrypt["Name"] = function(...)`. `Find` hooks are left out; only the dumper runs them.
- `Process.Base`, `Process.Read*` (integer reads), the `Bits` functions except `Pshufb`, `math.min` and `math.max`. `Log` and `print` calls are dropped.
- Top-level constants become `constexpr`; other top-level code runs once in `MDKDecryption::Initialize()`.

`GNames.Resolve` and `FName.Entry` work on strings and can't be translated; decrypt names with `FName.Character` instead. The members the MDK reads (`UObject.ClassPrivate`, FName members and any other hooked member) carry their decrypt function, so `Get` returns decrypted values.

The MDK also gets `Runtime/Runtime.hpp` (`MDKRuntime`), which reads GObjects and GNames through the same hooks: `Initialize`, `ObjectCount`, `ObjectAt`, `Objects`, `ResolveName`, `NameOf`, `PathName`, `FullName`, `ClassOf`, `OuterOf`, `IsA`, `FindObject(path)`, `FindObject<T>(path)`, `FindObjectsOfClass` and `FindWorld`. `FindWorld` uses GWorld when it is set, and otherwise searches GObjects for a `World` whose `LevelCollections` holds levels, for games that encrypt GWorld. The MDK test program uses it when neither `--gworld` nor `--world` is given.

In the internal SDK, `UObject::ObjectCount`, `ObjectAt`, `FindObject`, `GetName`, `GetPathName`, `GetClass`, `GetOuter`, `IsA` and `FName::ToString` go through the hooks. The `UObject` fields themselves are the raw memory, so read the class, outer and name through those functions. Members whose configured offset lies outside the game's `UObject`, `UField` or `UStruct` size (offsets that only key a hook) are left out of the struct layouts.

With `AutoDetect` on, the name and object array layouts are read from the game itself instead of being picked by engine version. The detection covers the layouts used from UE 4.0 to 5.9:

- **Name pool:** the FNamePool (blocks offset, entry header, length shift, stride, block bits). Without one, it falls back to the older name arrays: chunks stored inline (stock 4.0 to 4.22), a pointer to a chunk table or a flat array, with the name at any offset from +0x0C.
- **Object array:** a `TArray<UObject*>` (4.0 to 4.7), chunks stored inline (4.8 to 4.10), a flat array with the counts after the array pointer (4.11 to 4.19) or in front of it, and chunked arrays (4.20 and later, with the counts reordered in 5.8). Also detected: the `FUObjectItem` stride (8 for bare `UObject*` arrays, 16 in 4.11 and 4.12), where the `UObject*` sits, and packed items.

Planned folders, each created when its first code lands:

| Folder | Contents |
|---|---|
| `Source/Apps/Cli` | Command-line front end |
| `Data/Configs` | Example engine configs |
| `Data/Scripts` | Example Lua scripts, such as decryption callbacks |

Desktop-only assets stay in `Resources`:

| Folder | Contents |
|---|---|
| `Resources/UI/Documents` | RML markup: `Main.rml` with `Parts`, `Screens` and `Dialogs` |
| `Resources/UI/Styles` | RCSS: `Theme` (colour variables per theme), `Base`, `Controls`, `Shell`, `Screens`, `Editor`, `Live`, `Dialogs` |
| `Resources/UI/Fonts` | Inter and JetBrains Mono for text, Font Awesome Solid for icons |
| `Resources/MDK` | The MDK project template (library, test program, CMake files and build scripts), copied from MDK-Lib and built into the executable |

Icons are Font Awesome glyphs written as character references, for example `<span class="icon icon-13">&#xf002;</span>` for the magnifying glass. `.icon` sets the font and the box size, and the glyph takes the element's `color`. Elements that draw a glyph with `decorator: text(…)`, such as checked checkboxes and the select arrow, set the Font Awesome font themselves.

Each window binds its own data model variables and event callbacks in `Bind()`. The markup refers to them with `{{variable}}`, `data-if`, `data-for`, `data-class-*` and `data-event-*`.

`Main.rml` pulls in the other markup files with `<include src="…"/>`, which `Interface` replaces with the file's contents before loading the document. Relative paths inside the included files are resolved from `Main.rml`.

## Notes on RmlUi
- Sizes use `dp`, which scales with the display scale.
- Text directly inside a `display: flex` element isn't laid out; wrap it in a `<span>`, or keep text-only cells `display: block`.
- A `flex: 1` input inside a column flex box collapses to zero height; fields set `flex: none` on their inputs.
- `<button>` is a plain element. Disabled buttons use the `disabled` attribute, which the styles match with `[disabled]` and which turns off pointer events.
- Colours with alpha are written as 8-digit hex, because `rgba()` in RCSS takes its alpha as 0–255.
- Rows inside `data-for` are reused when the list changes, and their hidden controls can send `change` events for the new row. `LiveWindow` only accepts a value change when the row currently shows that kind of control.
