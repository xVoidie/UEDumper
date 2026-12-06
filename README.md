# UEDumper Remake

The new UEDumper interface, built with [RmlUi](https://github.com/mikke89/RmlUi) instead of ImGui. The look follows the HTML design in `Dumpspace-Designs/uedumper-tool`: the same colours, Inter and JetBrains Mono, and a dark and a light theme.

The app runs the same flow as the final program. It attaches to a real process, but the dump, the editor and the live editor still use sample data. The rest of the dumper (engine, SDK generation) still lives in the CMake remake and gets ported over step by step.

## Testing
1. **Project name:** any name with at least 5 characters creates the project.
2. **Running game:** *Find* attaches to a running process by executable name, or by PID in hex or decimal. The list button next to it shows the running processes (name, PID, threads and, on Linux, the main thread name); it can be filtered and sorted, and picking one attaches to it. The step then shows the process and the base address of its main module. On Linux, attaching to another user's process needs root or `CAP_SYS_PTRACE`, and with `kernel.yama.ptrace_scope` above 0 also to processes UEDumper didn't start; on Windows, protected processes need administrator rights.
3. **Dump game:** runs through the four dump stages with sample log lines, then opens the SDK editor.
4. **Live editor:** starts from the title bar. Add an inspector for `OFFSET_GWORLD` or for any address.

*Load project…* loads the sample project in offline mode, without the live editor.

In the editor, packages and type names open objects, *Define* and *Name* edit unknown bytes, **Ctrl K** searches every object, right-clicking a package opens its menu, **Alt ←/→** moves through a tab's history, and the *Project* menu runs the generators. Escape or a click outside closes menus and dialogs.

The "isn't set up for this game yet" card and the *Dump failed* screen are there for the real dumper; the sample dump never triggers them.

The sample data is `Resources/UI/SampleData.json`, exported from the design's `data.js`, and is read by `Source/Apps/Desktop/SampleData`.

**F8** toggles the RmlUi debugger, which shows the element tree and the computed styles.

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
| `Process.ReadU8/U16/U32/U64/I8/I16/I32/I64/Float/Double/Pointer(address)` | Read a value; unreadable memory reads as 0 |
| `Process.WriteU8/.../Double(address, value)` | Write a value, returns whether it was written |
| `Process.ReadBytes(address, count)`, `Process.WriteBytes(address, bytes)` | Raw bytes as a Lua string |
| `Process.ReadString(address, maxLength)`, `Process.ReadWideString(address, maxLength)` | Null-terminated text, UTF-16 converted to UTF-8 |
| `Hex(value, width)` | Formats a number as `0x…` |
| `print(...)`, `Log(...)` | Output returned to the caller; `Log` also writes to UEDumper's log |

## MCP server
*About & settings → MCP server* starts a [Model Context Protocol](https://modelcontextprotocol.io) server on `http://127.0.0.1:<port>/mcp` (Streamable HTTP, JSON responses). It only listens on localhost and refuses requests whose `Origin` isn't localhost. Tool calls run on the UI thread between frames, so they see the same state as the interface.

| Tool | Does |
|---|---|
| `get_process` | Name, PID and main module of the attached process |
| `list_modules` | Loaded modules, optionally filtered by name |
| `read_memory` | Hex dump of up to 4096 bytes |
| `run_lua` | Runs Lua with the API above and returns its output |
| `get_log` | The newest log entries |

To connect a client, add the address as an HTTP MCP server, for example `claude mcp add --transport http uedumper http://127.0.0.1:8765/mcp`.

## Building
Requirements and commands are the same as the remake: CMake 3.28+, Ninja and a C++23 compiler.

```sh
./build.sh debug                # Linux
./build.sh debug --windows      # Windows, cross-compiled with MinGW-w64
build.bat debug                 # Windows with MSVC
```

`build.sh --fetch-deps` builds the pinned SDL3 and FreeType instead of the installed ones.

The output goes to `Output/<Platform>/<Configuration>/`, with the interface files copied to `UI/` next to the executable on every build.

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
| `Source/Core/Engine` | `EngineVersion`, `EngineConfig` (the per-game `.toml` file) and `Engine`, which resolves GNames and GObjects, runs detection, computes the member offsets and owns the name pool and object array |
| `Source/Core/Layout` | Member offsets per engine type, one file each (`ObjectOffsets`, `StructOffsets`, `FieldOffsets`, `PropertyOffsets`, ...), computed by `MemberOffsets::Compute` with `RecordBuilder` for MSVC or Itanium padding |
| `Source/Core/NamePool` | `FName`, `NamePoolLayout` and `NamePool`: resolves names from FNamePool (4.23 and later) or the older chunked name array, with a cache and an optional decryptor |
| `Source/Core/ObjectArray` | `ObjectArrayLayout` and `ObjectArray`: reads GObjects, chunked or flat, packed items, chunk padding and an XOR key on the objects pointer |
| `Source/Core/Objects` | Views over remote objects: `UObject`, `UField`, `UStruct`, `UClass`, `UScriptStruct`, `UFunction`, `UEnum` |
| `Source/Core/Properties` | `FField`, `FFieldClass`, `Property` (UObject-based before 4.25, FField-based after) and one view per property type, such as `ArrayProperty` and `StructProperty` |
| `Source/Core/Detection` | Auto-detection of the object array, name pool and FName flags |
| `Source/Core/Reflection` | The dumped model: `Package`, `Struct`, `Member`, `Enum`, `Function`, `FieldType`, and `Database`, which links types across packages, fills gaps with padding members and tracks user overrides |
| `Source/Core/Dump` | `PackageGenerator` (walks GObjects into the database), `TypeResolver` (property to C++ type), predefined structs, the FName and struct definition dumps, and `DumpProgress` for progress and cancelling |
| `Source/Core/Export` | SDK, MDK and Dumpspace generators with the package sorter and the shared `BasicType` definitions |
| `Source/Core/Live` | Live editor backend: `LiveMemory` (refreshed memory blocks), `ValueReader` and value views, container readers, layouts and the `StructGraph` path finder |
| `Source/Core/Project` | `ProjectFile`: saves and loads `.uedproj` projects with the engine config, names and packages |
| `Source/Script` | `ScriptEngine`: Lua state, the `Process` bindings and the time limit |
| `Source/Mcp` | `McpServer` (JSON-RPC over HTTP, tool registry, main-thread queue) and `McpTools` (the tools above) |
| `Source/Apps/Desktop` | The RmlUi app, built as `UEDumper`: `Main.cpp`, `Interface.*`, `State.*`, `Settings.*`, `Automation.*` (script engine and MCP server), `SampleData.*` |
| `Source/Apps/Desktop/Platform` | SDL3 window, OpenGL 3 context and the RmlUi system and render interfaces |
| `Source/Apps/Desktop/Windows` | One file per part of the screen: `MenuBar`, `HelloWindow`, `DumpWindow`, `EditorWindow`, `LiveWindow`, `Palette`, `ProcessPicker`, `LogWindow` |

In the desktop app, `Interface.*` holds the RmlUi context, fonts, the `app` data model, the main document and global keys and clicks. `State.*` is shared by the screens: current screen, open dialog, project, the attached process, toast and the progress dialog. `SampleData.*` holds the packages, offsets and log lines that stand in for a dumped game.

## Engine config
Each game gets one `.toml` file describing its engine. Everything except `Offsets` is optional and falls back to the defaults for the version; `EngineConfig::Save` writes all values out.

```toml
[Engine]
Version = "5.3"
Abi = "msvc"              # or "itanium"
CasePreservingName = false
OutlineNumber = false

[Offsets.GNames]
Rva = 0x8A0B840

[Offsets.GObjects]
Signature = "48 8B 05 ? ? ? ? 48 8B 0C C8"
Resolve = "relative"      # rip-relative: match + DisplacementOffset, then + InstructionSize
DisplacementOffset = 3
InstructionSize = 7

[NamePool]
AutoDetect = true

[ObjectArray]
AutoDetect = true
PointerXorKey = 0x0

[MemberOffsets]
"UObject.ClassPrivate" = 0x10
"FProperty.Offset_Internal" = 0x4C
```

Planned folders, each created when its first code lands:

| Folder | Contents |
|---|---|
| `Source/Apps/Cli` | Command-line front end |
| `Data/Layouts` | Shipped layout `.toml` files per engine version |
| `Data/Scripts` | Example Lua scripts, such as decryption callbacks |

Desktop-only assets stay in `Resources`:

| Folder | Contents |
|---|---|
| `Resources/UI/Documents` | RML markup: `Main.rml` with `Parts`, `Screens` and `Dialogs` |
| `Resources/UI/Styles` | RCSS: `Theme` (colour variables per theme), `Base`, `Controls`, `Shell`, `Screens`, `Editor`, `Live`, `Dialogs` |
| `Resources/UI/Fonts` | Inter and JetBrains Mono for text, Font Awesome Solid for icons |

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
