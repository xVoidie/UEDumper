# Example memory providers

Two working memory providers that serve UEDumper's [memory provider protocol](../../Docs/MemoryProvider.md) using the operating system's own calls (Toolhelp32 / `ReadProcessMemory` / `WriteProcessMemory` / `VirtualQueryEx` on Windows, `/proc` and `process_vm_readv` / `process_vm_writev` on Linux). Use them to see the protocol end to end, then replace the backend with your own driver, DMA card or hypervisor.

Both listen on `127.0.0.1:7878` by default, advertise the Modules, Regions and Write capabilities, and serve one client at a time.

## C++

Standalone CMake project, C++20, Windows and Linux. The OS-specific code lives in `BackendWindows.cpp` / `BackendLinux.cpp`. On Windows it also builds `MemhvProvider`, which shares everything but the backend (`BackendMemhv.cpp`) and shows what swapping one looks like.

```sh
cmake -S Cpp -B build
cmake --build build --config Release
./build/MemoryProvider                # 127.0.0.1:7878
./build/MemoryProvider 7979           # 127.0.0.1:7979
./build/MemoryProvider 0.0.0.0:7979   # or: MemoryProvider 0.0.0.0 7979
```

## Python

Single file, Python 3.10+, standard library only.

```sh
python3 Python/provider.py            # same arguments as the C++ provider
```

## Connecting UEDumper

```sh
UEDumper --memory-provider 127.0.0.1:7878 ...
```

In the desktop app, set it under Help → About & settings → Memory provider. On Linux, reading another process needs the same user and a permissive `ptrace_scope`, or root.
