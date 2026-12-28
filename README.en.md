# BluKernel

*[English Version](README.en.md)*

A small hobby operating system for x86 (32 and 64 bit), written from scratch in C and Assembly. A learning project. The interface is in Italian.

## Features

- GRUB menu to pick the 32-bit or 64-bit kernel
- Text shell with clock
- Boot, reboot and shutdown animations
- Retro-style blue screen for unknown commands
- PC speaker sounds
- One-line files kept in memory (lost on power off)
- Snake
- 320×200 desktop with mouse, windows and icons

## Commands

| Command | Action |
|---|---|
| `help` | list commands |
| `gui` | open the desktop (`Esc` to leave) |
| `snake` | play Snake (arrows or WASD) |
| `ls` | list files |
| `scrivi name text` | create or overwrite a file |
| `leggi name` | show a file |
| `cancella name` | delete a file |
| `beep` | play a tune |
| `ciao` | say hello |
| `ver` | show version |
| `clear` | clear the screen |
| `reboot` | restart |
| `shutdown` | power off (virtual machines) |

The keyboard uses the US layout.

## Build and run

On Ubuntu or WSL:

```bash
sudo apt install build-essential nasm qemu-system-x86 grub-pc-bin grub-common xorriso mtools
make run
```

`make run` builds `blukernel.iso` and boots it in QEMU. BIOS/Legacy boot is required: pure UEFI is not supported.

## Notes and credits

Experimental project: run it in a virtual machine.

The code was written largely with AI assistance (Claude, by Anthropic).

The ISO uses the [GNU GRUB](https://www.gnu.org/software/grub/) bootloader, licensed under GPLv3.
