# UEDumper

Unreal Engine dumper with live editor, built with CMake and C++23 for Windows and Linux.

## Requirements
- CMake 3.28+ and Ninja
- A C++23 compiler: MSVC 2022 (17.10+), GCC 14+ or Clang 18+
- Linux:
  - OpenGL.
  - SDL3 is optional. Without an installed SDL3, CMake downloads and builds it, which needs the X11 and Wayland development headers.

ImGui, nlohmann/json, stb_image and AES are vendored in `ThirdParty/`. vcpkg is not needed.

## Building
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

## Configuring for a game
Edit the files in `Source/Config/` and rebuild:

| File | Contents |
|---|---|
| `UEDefinitions.hpp` | Unreal Engine version and FName/FUObjectItem settings |
| `Offsets.hpp` | GNames, GObjects and live-editor offsets or signatures |
| `StructDefinitions.hpp` | Struct overrides and extra structs |
| `FNameDecryption.hpp` | FName decryption, if the game encrypts names |
| `Datatypes.hpp` | Type names used in the generated SDK |

## Linux
- **Targets:** UEDumper dumps both native Linux Unreal Engine games (ELF) and Windows games running under Wine or Proton (PE). Enter the executable name as the game shows it, for example `ShooterGame-Win64-Shipping.exe` for a Proton game.
- **Window system:** SDL3 picks Wayland or X11 automatically. Set `SDL_VIDEODRIVER=x11` or `SDL_VIDEODRIVER=wayland` to force one.
- **Permissions:** reading another process's memory needs ptrace permission. Run UEDumper as root, give it `CAP_SYS_PTRACE` (`sudo setcap cap_sys_ptrace=eip UEDumper`), or set `kernel.yama.ptrace_scope` to `0`.

## Layout
| Folder | Contents |
|---|---|
| `Source/Common` | Shared includes, platform helpers, logger |
| `Source/Config` | Per-game settings |
| `Source/Engine` | Core, Unreal classes, SDK/MDK/Dumpspace generation, live memory |
| `Source/Memory` | Memory access; `Driver/` holds the Windows and Linux backends |
| `Source/Settings` | Engine and project settings |
| `Source/UI` | Theme, widgets, textures, windows; `Platform/` holds the Win32+DX11 and SDL3+OpenGL backends |
| `ThirdParty` | Vendored libraries |
| `Resources/Windows` | Icon and version resource |
