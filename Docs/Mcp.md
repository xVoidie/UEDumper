# MCP server
*Help → About & settings → MCP server* starts a [Model Context Protocol](https://modelcontextprotocol.io) server on `http://127.0.0.1:<port>/mcp` (Streamable HTTP, JSON responses). It only listens on localhost and refuses requests whose `Origin` isn't localhost. Tool calls run on the UI thread between frames, so they see the same state as the interface.

| Tool | Does |
|---|---|
| `get_process` | Name, PID and main module of the attached process |
| `list_modules` | Loaded modules, optionally filtered by name |
| `read_memory` | Hex dump of up to 4096 bytes |
| `run_lua` | Runs Lua with the [Lua API](Lua.md) and returns its output |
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
| `find_offsets` | Searches the attached game for GNames, GObjects, GWorld, WorldSignificanceManagers, ProcessEvent and DrawTransition and compares them with the config; `save` writes them into it and reloads it |
| `check_decryption` | Translates the decryption script to C++ like the exports do and reports its hooks or the failing line |

To connect a client, add the address as an HTTP MCP server, for example `claude mcp add --transport http uedumper http://127.0.0.1:8765/mcp`.
