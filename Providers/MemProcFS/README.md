# MemProcFS provider

Lets UEDumper read a game through a DMA card. It runs on Windows, on the PC that has the card, and uses [MemProcFS](https://github.com/ufrisk/MemProcFS) to read the other PC.

## Setup

1. Download [MemProcFS](https://github.com/ufrisk/MemProcFS/releases) for Windows and extract it. Check that it works with your card on its own first.
2. Copy `MemProcFSProvider.exe` into that folder, next to `vmm.dll`.
3. Install the [Visual C++ Redistributable](https://aka.ms/vs/17/release/vc_redist.x64.exe) if Windows says that `MSVCP140.dll` or `VCRUNTIME140.dll` is missing.
4. Start the provider and leave it open. Starting can take a while.

```bat
MemProcFSProvider.exe
```

5. In UEDumper, open **Help > About & settings > Memory provider**, enter `127.0.0.1:7878` and press **Apply**. With `UEDumperCLI`, add `--memory-provider 127.0.0.1:7878`.

## Options

```bat
MemProcFSProvider.exe 7979
MemProcFSProvider.exe 7878 -- --allow-write
MemProcFSProvider.exe 7878 -- -device fpga -printf -v
```

- The first argument is the port, or `host:port`.
- Options for the provider and MemProcFS go after `--`. Without a MemProcFS option it uses `-device fpga`. When you add one, write `-device` yourself too.
- It only reads by default. `--allow-write` lets the live editor change values.
- `-printf -v` shows why MemProcFS can't open the card.

The provider has no password. Keep it on `127.0.0.1`, so other computers can't read memory through it.

## About this file

`MemProcFSProvider.exe` is prebuilt and isn't compiled from this repository. MemProcFS isn't included.

SHA-256: `63236e0ee43368a53d7ff8a271b9ca5c95dfc583df7c28d23c0c602168b5464e`
