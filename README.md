<h1 align="left">UEDumper - Unreal Engine Dumper<br /><img src="Resources/UEDumper.png?raw=true" alt="Logo" height="250px" align="right" /></h1>

<p align="left">
  <img src="https://img.shields.io/github/license/xVoidie/UEDumper" alt="License">
  <img src="https://img.shields.io/github/stars/xVoidie/UEDumper" alt="Stars">
  <img src="https://img.shields.io/github/forks/xVoidie/UEDumper" alt="Forks">
  <img src="https://komarev.com/ghpvc/?username=UEDumper&label=Views" alt="Views">
</p>

UEDumper is an all-in-one Unreal Engine dumper for Unreal Engine 4.19 – 5.7. It has a live editor where you can view the generated SDK at runtime and modify the game's memory. It runs on Windows and Linux, and on Linux it dumps both native games and Windows games running under Wine or Proton.

[Features](#features) • [Building](#building) • [Getting Started](#getting-started) • [Your Game](#support-for-your-game) • [Usage](#usage) • [Linux](#linux) • [Contributing](#contributing) • [License](#license) • [Showcase](#showcase) • [Discord](https://discord.gg/KQrEsbJ7cH)

## Features
- Rich GUI built with ImGui.
- Unreal Engine 4.19 – 5.7 support without having to modify any internal structures of the code.
- SDK generator and editor.
- MDK generator, an SDK type that resolves all dependency errors and missing structs.
- Live editor to read and write the game's memory.
- Saving the SDK and MDK to use them in your C++ project.
- Simple definitions that change the engine's behaviour.
- Support for [Dumpspace](https://dumpspace.spuckwaffel.com).
- Windows (Win32 + DirectX 11) and Linux (SDL3 + OpenGL, Wayland or X11).
- CMake build that Visual Studio, VS Code and CLion open directly.

## Building
### Requirements
- CMake 3.28+ and Ninja
- A C++23 compiler: MSVC 2022 (17.10+), GCC 14+ or Clang 18+
- Linux:
  - OpenGL.
  - SDL3 is optional. Without an installed SDL3, CMake downloads and builds it, which needs the X11 and Wayland development headers.

ImGui, nlohmann/json, stb_image and AES are vendored in `ThirdParty/`. vcpkg is not needed.

### Build scripts
The scripts wrap the CMake presets and default to a release build using 80% of your CPU cores.

| Script | Host | Options |
|---|---|---|
| `./build.sh [debug\|release]` | Linux | `--windows` (cross-compile with MinGW-w64), `--clean`, `--fetch-sdl3`, `--jobs N` |
| `build.bat [debug\|release]` | Windows | `--clean`, `--jobs N` |

`build.bat` finds Visual Studio 2022 itself, so it works from any terminal or a double-click.

### Presets
| Preset | Host | Output |
|---|---|---|
| `linux-debug`, `linux-release` | Linux | `Output/Linux/<Config>/UEDumper` |
| `windows-msvc-debug`, `windows-msvc-release` | Windows (Developer prompt or Visual Studio) | `Output/Windows/<Config>/UEDumper.exe` |
| `windows-mingw-debug`, `windows-mingw-release` | Linux, cross-compiled with MinGW-w64 | `Output/Windows/<Config>/UEDumper.exe` |

```sh
cmake --preset linux-release
cmake --build --preset linux-release
```

Pass `-DUEDUMPER_FETCH_SDL3=ON` to always build the pinned SDL3 instead of using an installed one.

### IDEs
- **Visual Studio:** File → Open → Folder, then pick a `windows-msvc-*` preset.
- **VS Code:** install CMake Tools. It reads `CMakePresets.json`.
- **CLion:** the presets show up as CMake profiles.

## Getting Started
This project DOES NOT work out of the box! To support your game, you still have to reverse it yourself to find the information below.

**Please download the latest release and not the master branch, as master might contain unstable code!**

1. **UE version**
   - On Windows, right-click the shipping executable and open Properties → Details.
2. **Offsets or signatures**
   - GObjects
   - GNames
   - GWorld and other offsets for the live editor. Here is a [video](https://www.youtube.com/watch?v=Iyie3LD9W8Y) on finding this offset.
3. **FName decryption**
   - Some games encrypt FNames. You then have to find the decryption function and add its code.
   - If there is no encryption, you can ignore this.
4. **Game settings**
   - Each UE version has a few options that change the engine's internal structs (`WITH_CASE_PRESERVING_NAME`, `UE_BLUEPRINT_EVENTGRAPH_FASTCALLS`, …). You set them in the Engine Settings at runtime. Make sure you know them!
   - Some games (e.g. Fortnite or PUBG) modify Unreal Engine's internal structs. UEDumper can't dump them correctly unless you fix those structs yourself.

## Support for your game
Once you have all the information, open the **Engine Settings** (the gear button on the start screen, or *Help*) and set the engine version, the game settings and the offsets there. No rebuild is needed: changes are saved to `UEDumperSettings.json` next to the executable and override the defaults compiled from `Source/Config/UEDefinitions.hpp` and `Source/Config/Offsets.hpp`. The engine settings and the dump offsets are locked while a project is open; live editor offsets such as GWorld stay editable.

### UE version and game settings
Pick your game's version (4.19 … 5.7) in the Engine Settings, then the settings that match your game. Only the settings that apply to the selected version are shown. The defaults come from `UE_VERSION` and the macros in `Source/Config/UEDefinitions.hpp`:

| Setting | Default | What it does |
|---|---|---|
| `WRITE_STATIC_ASSERT_TESTS` | `1` | The generated SDK contains static asserts that check struct sizes and member offsets. |
| `USE_FNAME_ENCRYPTION` | `0` | Calls your decryption function in `Source/Config/FNameDecryption.hpp`. |
| `WITH_CASE_PRESERVING_NAME` | `0` | Set to `1` if the game uses `WITH_CASE_PRESERVING_NAME` (`WITH_EDITORONLY_DATA`). Detected automatically when the game loads (see *Memory layout*). |
| `BREAK_IF_INVALID_NAME` | `1` | Stops when the first name isn't `/Script/CoreUObject.Object`. Set to `0` if the dump always stops with an invalid FName offset. |
| `GNAMES_POOL_OFFSET` | `0` | UE < 4.23: extra offset in the FNameEntry calculation used by some games (e.g. Fortnite 3.5). |
| `UE_FNAME_OUTLINE_NUMBER` | `0` | UE 5.1+: FName numbers are stored in the name table. Detected automatically when the game loads. |
| `USE_LOWERCASE_STRUCT` | `0` | UE 4.25 only. |
| `STATS` | `0` | UE 4.25+: some server builds enable STATS, which grows `FUObjectItem` to 32 bytes. |
| `UE_BLUEPRINT_EVENTGRAPH_FASTCALLS` | `1` | Set to `0` if all function offsets are 0 or nonsense. |
| `WITH_LIVE_CODING` | `0` | UE 5.0+: set to `1` if function offsets are 0. |
| `USTRUCT_FAST_ISCHILDOF_IMPL` | `1` | UE 4.22+: UStruct stores a parent array for fast `IsChildOf`. |
| `WITH_EDITORONLY_DATA` | `0` | UE 4.25+: set to `1` if all function types show `None`. |
| `GOBJECTS_XOR_ECRYPTION_KEY` | `0x0` | XOR key for encrypted GObjects (e.g. `0x8375` for Back 4 Blood). |
| `CHUNK_PADDING` | `0x0` | Padding when an XOR-encrypted chunk starts with a null pointer (e.g. `0x8` for Back 4 Blood). |

`WRITE_STATIC_ASSERT_TESTS`, `GOBJECTS_XOR_ECRYPTION_KEY` and `CHUNK_PADDING` are compile-time only; change them in `UEDefinitions.hpp` and rebuild. You can also add your own macros for game-specific struct changes.

UEDumper computes the engine's class layouts from these settings at runtime. Windows games (also under Wine or Proton) use the MSVC layout rules, native Linux games (ELF) the Itanium rules. The Engine Settings show the resulting `FName`, `UObject`, `UStruct` and `FProperty` sizes, so you can compare them with the game.

### Memory layout
When you load the game on the start screen, UEDumper detects how the game stores names and objects and shows the result under *Memory layout* in the Engine Settings:
- **Name pool:** where `FNamePool::Blocks` sits (`+0x10` on most builds, `+0x40` on some Linux builds), the entry header offset, the length shift, the entry stride and the block bits. Before UE 4.23 it finds where the name starts inside a legacy `FNameEntry`.
- **Object array:** where `NumElements`, `MaxElements`, `NumChunks` and `MaxChunks` sit (UE 5.5+ swapped them), the elements per chunk, `sizeof(FUObjectItem)`, the offset of `UObject*` inside it, and packed `FUObjectItem`s (`UE_PACK_FUOBJECT_ITEM`, 32 bytes with a split pointer).
- **FName flags:** `WITH_CASE_PRESERVING_NAME` and `UE_FNAME_OUTLINE_NUMBER`.

Every value can be edited. Editing a value turns off auto-detection for that group, so your value survives the next load; *Detect now* re-runs detection for the groups that still auto-detect. The values are saved in `UEDumperSettings.json` and in the project file.

### Offsets or signatures
Set `OFFSET_GNAMES`, `OFFSET_GOBJECTS` and `OFFSET_GWORLD` in the Engine Settings. Each one is either an address relative to the module base or a signature written as hex bytes with `?` wildcards (`48 8B 05 ? ? ? ?`). *Signature (RIP-relative)* follows the 7-byte `mov reg, [rip+X]` at the match. The defaults, and any extra offsets, come from `setOffsets()` in `Source/Config/Offsets.hpp`.
- `OFFSET_GNAMES` and `OFFSET_GOBJECTS` are required and must have exactly these names. Every offset name must be unique.
- Offsets are relative to the module base (`base + offset`). Most of them lead to a pointer to the data, not to the data itself. GNames, for example, is a pointer or the start of a struct of pointers.
- Offsets for the live editor must lead to a valid UObject and need the `OFFSET_LIVE_EDITOR` flag. For UWorld, `base + offset` of the pointer is enough.
- When you use signatures, the first match is used.

| Flag | Meaning |
|---|---|
| `OFFSET_ADDRESS` | The offset is at `base + offset`. |
| `OFFSET_SIGNATURE_FOLLOW` | Signature whose match is a 7-byte `mov rax, cs:dword` instruction. The RIP-relative target is used. |
| `OFFSET_SINGNATURE_DIRECT` | Signature whose match itself is the address. |
| `OFFSET_DS` | Include the offset in the Dumpspace files. |
| `OFFSET_LIVE_EDITOR` | Show the offset in the live editor. |

```cpp
offsets.push_back({ OFFSET_SIGNATURE_FOLLOW | OFFSET_DS, "OFFSET_GNAMES", 0, "\x4C\x8B\x0D\x73\x3C\x94\x03", "xxxxxxx" });
offsets.push_back({ OFFSET_ADDRESS | OFFSET_DS, "OFFSET_GOBJECTS", 0x4D01930 });
offsets.push_back({ OFFSET_ADDRESS | OFFSET_DS | OFFSET_LIVE_EDITOR, "OFFSET_GWORLD", 0x4E0EFF0 });
```

In a mask, `x` compares the byte and `?` is a wildcard. Useful starting points:
- **UWorld:** look for `STAT_UGameEngine_Tick_TickWorldTravel` or seamless travel references.
- **GObjects:** `48 8B 05 ? ? ? ? 48 8B 0C C8 48 8D 04 D1 48 85 C0`
- **FName::ToString:** `E8 ? ? ? ? 83 7D E8 00 4C 8D 05 ? ? ? ? 48 8D 15 ? ? ? ?` (follow the call), or `48 8D 0D ? ? ? ? E8 ? ? ? ? 4C 8B C0 C6 05`

The placeholder value `0xDEADBEEF` makes UEDumper refuse to dump, so replace all of them, either in the Engine Settings or in `Offsets.hpp`.

### FName decryption
Add your decryption routine to `fname_decrypt(char* inputBuf, int namelength)` in `Source/Config/FNameDecryption.hpp` and set `USE_FNAME_ENCRYPTION` to `1`.
- The caller (`EngineCore::FNameToString` in `Source/Engine/Core/EngineCore.cpp`) expects the decrypted name written back into `inputBuf`. If the game's routine writes to a second buffer, `memcpy` the result into `inputBuf`.
- Read any game memory the routine needs with `Memory::read`. Keep the game's global values in `static` variables in that file.
- The name pool layout that `EngineCore::FNameToString` uses is detected when the game loads and can be changed in the Engine Settings under *Memory layout*.

### Reading and writing memory
Almost every popular game uses an anticheat, so you might need your own read/write routines. Each platform has one driver file implementing the interface in `Source/Memory/Driver/Driver.hpp`:

| File | Default implementation |
|---|---|
| `Source/Memory/Driver/DriverWindows.cpp` | `ReadProcessMemory` / `WriteProcessMemory`, process lookup with Toolhelp |
| `Source/Memory/Driver/DriverLinux.cpp` | `process_vm_readv` / `process_vm_writev`, process and module lookup through `/proc` |

Keep the function signatures. `attach` must return the process ID and the base address of the game's main module; `Memory` (in `Source/Memory/Memory.cpp`) calls everything else.

### Modifying the engine
Some games such as Fortnite or PUBG change the engine in ways a macro can't cover, and you have to find out which structs they changed yourself. All manually defined Unreal Engine classes are in `Source/Engine/Unreal/UnrealClasses.hpp` and `UnrealClasses.cpp`, and changes should only go there.

## Usage
Once everything is set, you are ready to dump. Here is a basic explanation of the tool.

1. **Hello window**
   - Enter a project name. Files go to *application directory → project name*, which becomes your working directory, so pick a new or empty folder.
   - Enter the game's process name (or PID). On Windows the name is the executable name. On Linux see [Linux](#linux).
   - The settings button shows your current macro settings and the log level. There are two levels: *Everything*, which can log thousands of messages during a dump because every abnormality is logged (most of them can be ignored), and *Infos, warnings and errors* (default).
   - You can also load an existing project (`.uedproj`) to skip dumping. The live editor isn't available then (OFFLINE MODE), but you can still make changes and browse every package. Only the UE version has to match; macro mismatches don't matter.
2. **Package windows**
   - When the dump finishes, you get a list of all packages ordered by name. Clicking a package opens the package viewer, which shows the struct, class, enum or function you select. You can also show a package's entire contents, but that can be slow in large packages.
   - Every member type and every parent class is clickable and jumps straight to its definition. The navigation buttons take you back; every open package has its own history.
   - The search bar at the top left jumps to a struct, class or enum by its (case-sensitive) name.
   - An edit button next to a member means it was either defined manually or is an unknown byte block. You can define it yourself; read [StructDefinitions rules](#structdefinitions-rules) first.
   - You can save the project, save changes or generate an SDK, MDK, Dumpspace files or an FName dump at any time. Files go to your working directory. *Save project* writes a `.uedproj` you can load next time. *Save changes* only writes the changes you made to structs and classes, as a `StructDefinitions` file you can use to replace `Source/Config/StructDefinitions.hpp`.
   - `ULevel::Actors` isn't a reflected property, so the dump finds it in a live `ULevel` (the first `TArray` after `UObject` + `FURL` whose first element is an `AActor`, before `OwningWorld`) and adds it to `ULevel` as `TArray<AActor*> Actors`. It shows up in the package viewer, the SDK, the MDK, the Dumpspace files and the live editor.
3. **Live editor**
   - Reads the game's memory while it runs, using the dumped structs. For example, you can browse all of UWorld's members and write values. Open structs are refreshed every 500 ms by default.
   - You can inspect an address (which must point directly to the UObject) or use an offset with the `OFFSET_LIVE_EDITOR` flag, such as GWorld. An offset must point to a pointer to the UObject, like the common UWorld signature. That way the live editor follows automatically when the world changes.
   - The live editor can crash at any time, so save your changes first.
   - Supported types: numbers, bools and bitfields, enums (`TEnumAsByte` and `enum class` of any width, picked from a list), `FName`, `FString`, `FText`, structs (including inherited ones), object pointers, `TScriptInterface`, fixed-size C arrays, and `TArray`, `TMap` and `TSet` of any of these. Containers show 100 elements per page. Object pointers, also inside containers, show the object's name (e.g. `SkyLight_1`). Weak, soft and lazy object pointers show their object index and serial number.
   - Numbers, bools and enums can be written. Pointers, strings and containers are read-only, because writing them could crash the game.
   - The value decoding lives in `Source/Engine/Reflection/` (`Reflection`, `Containers`, `Values`) and can be used outside the live editor, e.g. `Reflection::readStructProperty(component, "USceneComponent", "RelativeLocation")` or `Reflection::readEnumProperty(...)`.
4. **Custom structs, members and data types**
   - The type names used in the editor and dumps (e.g. `uint8_t`, `int64_t`) are set in `Source/Config/Datatypes.hpp`.
   - To override a class completely or partly, or to add a new one that shows in the editor and the live editor, use `Source/Config/StructDefinitions.hpp`. See [StructDefinitions rules](#structdefinitions-rules).
   - Changes made at runtime need the case-sensitive `PropertyType`. Only overwrite the unknown member; don't add members at a different offset or with a wrong size, or SDK generation breaks and the live editor may crash.
   - Overriding or adding members in `StructDefinitions.hpp` is safer than in the editor, because the editor skips some checks. Member sizes are never checked, though: a wrong size gives you a wrong SDK and live editor.
5. **Adding custom support in the live editor**
   - To show a struct in a single line (like `FVector`) or with a colour picker, edit `LiveEditor::drawStructProperty` in `Source/UI/Windows/LiveEditor.cpp`.
   - For a completely new type, call your function from `LiveEditor::drawMembers` for that `PropertyType`, using the existing functions as reference. Avoid writing every frame and calling heavy functions that don't use unordered maps.

### StructDefinitions rules
`Source/Config/StructDefinitions.hpp` has four entry points:

| Function | Use it to |
|---|---|
| `overrideStructs()` | Replace an existing struct or class completely (`EngineCore::overrideStruct`). |
| `addStructs()` | Add structs that only exist for the editor and live editor (`EngineCore::createStruct`). They don't appear in the SDK; SDK-only definitions go in `basicDefinitions()` in `Source/Engine/Generation/BasicType.hpp`. |
| `addEnums()` | Add enums the same way (`EngineCore::createEnum`). |
| `overrideUnknownMembers()` | Fill unknown byte blocks of existing structs with known members and bits (`EngineCore::overrideStructMembers`). |

- Type layout: `{ bool clickable, PropertyType propertyType, std::string name, std::vector<type> subTypes = {} }`.
- Member layout: `{ type, std::string name, int offset, int size, bool missed = false, bool isBit = false, int bitOffset = 0 }`.
- The full name and cpp name must match when overriding, e.g. `UObject` and `/Script/CoreUObject.Object` (0x28 bytes). Member sizes must add up to the struct size, or the live editor crashes.
- Offsets are real offsets, so include the size of inherited classes.
- Mark unknown members with `missed = true`. Member names must be unique.
- Only mark types clickable if they really are: classes, structs and enums are, but `bool` or `int` aren't. A clickable type that doesn't exist in the engine is fine (e.g. `EObjectFlags`).
- Pointers to objects are `ObjectProperty`; embedded structs are `StructProperty`; `FName` is a clickable `NameProperty`; `void**` isn't clickable.
- The inheritance list lists every parent, ending with the base class, e.g. `{ "UStruct", "UField", "UObject" }` for `UClass`.
- In `overrideUnknownMembers()`, only override whole unknown blocks (not single unknown bits), add members in order with correct sizes, and don't add unknown members yourself: gaps between your members are filled automatically. Bitfields use the type `{ false, PropertyType::BoolProperty, "" }`.

## Linux
- **Targets:** UEDumper dumps both native Linux Unreal Engine games (ELF) and Windows games running under Wine or Proton (PE). Enter the executable name as the game shows it, for example `ShooterGame-Win64-Shipping.exe` for a Proton game, or the game's PID.
- **Window system:** UEDumper prefers native Wayland and falls back to X11. Under XWayland, wlroots-based compositors refuse clipboard reads while another app has focus, which breaks pasting text copied elsewhere; native Wayland avoids that. Set `SDL_VIDEO_DRIVER=x11` to force X11 anyway.
- **Paste:** text fields accept Ctrl+V, Shift+Insert, Ctrl+Shift+V and a middle-click, which pastes the primary selection.
- **Permissions:** reading another process's memory needs ptrace permission. Run UEDumper as root, give it `CAP_SYS_PTRACE` (`sudo setcap cap_sys_ptrace=eip UEDumper`), or set `kernel.yama.ptrace_scope` to `0`.

## Project layout
| Folder | Contents |
|---|---|
| `Source/Common` | Shared includes, platform helpers, logger |
| `Source/Config` | Per-game settings |
| `Source/Engine` | Core, Unreal classes, SDK/MDK/Dumpspace generation, reflection (struct/enum lookups, container and value decoding), live memory |
| `Source/Memory` | Memory access; `Driver/` holds the Windows and Linux backends |
| `Source/Settings` | Engine and project settings |
| `Source/UI` | Theme, widgets, textures, windows; `Platform/` holds the Win32+DX11 and SDL3+OpenGL backends |
| `ThirdParty` | Vendored libraries |
| `Resources` | Logo, Windows icon and version resource |

## Contributing
Contributions are always appreciated! Support for Unreal Engine 3 or earlier will most likely not be added, but you are welcome to add it.

Pull requests that rewrite the entire code base, don't use caching, or are messy won't be accepted. The project is large but stable, and caches almost everything to stay fast. If you find a better solution, feel free to open a pull request.

## Thank you
UEDumper was created by Spuckwaffel, who spent a lot of free time on it and released it to the public entirely for free.

Special thanks to Blue Fire for the idea, help and suggestions.

Also special thanks to guttir14 (and all contributors to UnrealDumper-4.25) and CorrM (and all contributors to Unreal-Finder-Tool); their projects were used as a reference while making this tool.

Only use this for personal use. It was made entirely for research purposes and should not be used in any bad way.

## License
This project is licensed under the terms of the MIT license.

## Showcase
[Here is a video on YouTube showcasing the game Only Up](https://www.youtube.com/watch?v=DUGL_fD71Fg).

Join the [Discord](https://discord.gg/KQrEsbJ7cH) for questions and help.
