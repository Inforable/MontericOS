[![Review Assignment Due Date](https://classroom.github.com/assets/deadline-readme-button-22041afd0340ce965d47ae6ef1cefeee28c7c493a6346c4f15d667ab976d596c.svg)](https://classroom.github.com/a/RYoGTaJ4)

# montericOS 💀

yo what's good fam, this is our attempt at making an OS for IF2130 (pls don't fail us pak dosen 🙏)

## About (kinda sus ngl)

montericOS is basically us trying not to fail Operating Systems class at ITB. We're out here pretending we know what we're doing with kernels and stuff. Spoiler alert: we don't 💀

Features we ~~copied from StackOverflow~~ implemented ourselves:

- Kernel that somehow works (don't ask how)
- Process management (processes go brrr)
- Memory management (malloc? never heard of her)
- File system (files do be existing)
- Shell that's more broken than our sleep schedule
- Device drivers (they drive... somewhere)

## Prerequisites (good luck bestie)

You're gonna need these bad boys:

- GCC Cross-Compiler (cross your fingers it works)
- NASM (not NSFW, unfortunately)
- QEMU (cute emulator uwu)
- Make (make it make sense)
- Git (git gud scrub)

## Installation & Setup (pain incoming)

1. Clone this disaster:

   ```bash
   git clone <repository-url>
   cd os-2025-montericos
   # prepare for suffering
   ```

2. Install dependencies (RIP your disk space):

   ```bash
   # Ubuntu/Debian users (based)
   sudo apt update
   sudo apt install build-essential nasm qemu-system-x86 qemu-utils

   # macOS users (kinda cringe but ok)
   brew install nasm qemu
   ```

3. Clean up your mess first (optional but recommended):

   ```bash
   make clean  # clean your room too while you're at it
   ```

4. Build this monstrosity:
   ```bash
   make build && make disk && make insert-shell && make insert-clock
   # if this fails, cry and try again
   ```
5. Badapple IYKWIM:
   ```bash
   make insert-badapple
   # beeg ass badapple 13MB is2g
   ```

## Running montericOS (moment of truth)

Cross your fingers and run:

```bash
make run
# if you see a kernel panic, that's feature not a bug 😎
```

## Project Structure (organized chaos)

```
os-2025-montericos/
├── README.md
├── bin/
├── kit/
├── makefile
├── other
│   └── grub1
└── src
    ├── context-switch.s
    ├── crt0.s
    ├── driver
    │   ├── cmos.c
    │   ├── disk.c
    │   └── keyboard.c
    ├── external
    │   └── external-inserter.c
    ├── filesystem
    │   └── ext2.c
    ├── framebuffer
    │   ├── console.c
    │   ├── framebuffer.c
    │   └── portio.c
    ├── gdt.c
    ├── header
    │   ├── cpu
    │   │   ├── gdt.h
    │   │   ├── idt.h
    │   │   ├── interrupt.h
    │   │   └── portio.h
    │   ├── driver
    │   │   ├── cmos.h
    │   │   ├── disk.h
    │   │   └── keyboard.h
    │   ├── filesystem
    │   │   └── ext2.h
    │   ├── kernel-entrypoint.h
    │   ├── memory
    │   │   └── paging.h
    │   ├── process
    │   │   ├── process.h
    │   │   └── scheduler.h
    │   ├── stdlib
    │   │   ├── stdio.h
    │   │   └── string.h
    │   ├── text
    │   │   ├── console.h
    │   │   └── framebuffer.h
    │   └── user
    │       ├── colors.h
    │       ├── command.h
    │       └── syscall.h
    ├── interrupt
    │   ├── idt.c
    │   └── interrupt.c
    ├── intsetup.s
    ├── kernel-entrypoint.s
    ├── kernel.c
    ├── linker.ld
    ├── memory
    │   └── paging.c
    ├── menu.lst
    ├── process
    │   ├── process.c
    │   └── scheduler.c
    ├── stdlib
    │   ├── stdio.c
    │   └── string.c
    └── user
        ├── clock.c
        ├── commands
        │   ├── cat.c
        │   ├── cd.c
        │   ├── clear.c
        │   ├── command.c
        │   ├── cp.c
        │   ├── exec.c
        │   ├── find.c
        │   ├── help.c
        │   ├── kill.c
        │   ├── ls.c
        │   ├── mkdir.c
        │   ├── mv.c
        │   ├── ps.c
        │   └── rm.c
        ├── user-linker.ld
        └── user-shell.c
```

## Usage (if it even works lol)

Commands that might work (no guarantees):

- `ls` - shows your files (if you have any)
- `cat <filename>` - cat goes meow 🐱
- `mkdir <dirname>` - make directory go brrr
- `rm <filename>` - delete your problems away
- `ps` - PlayStation? nah, processes
- `help` - helps you cope with life
- `clear` - clears screen but not your depression
- `exec` - execute order 66

## Team - montericOS (the usual suspects)

The absolute legends behind this masterpiece:

- Frederiko Eldad Mugiyono - 13523147 - MVP COOOO (Ohio final boss 💀) [definitely didn't procrastinate]
- Naufarrel Zhafif Abhista - 13523149 - Izin ngeco-ck (sigma grindset fr fr 🗿) [caffeine addiction intensifies]
- Hasri Fayadh Muqaffa - 13523156 - bang mv gmn bang (L + ratio) [still figuring out mv command]
- I Made Wiweka Putera - 13523160 - info ngetik kibrot (skibidi toilet enjoyer 🚽) [brain.exe has stopped working]

## License (legally required text)

This project is for educational purposes as part of IF2130 at ITB. Please don't sue us, we're broke college students 😭

## Acknowledgments (shoutout section)

- IF2130 Assistants (Ril thanks!!! y'all are real ones 💯)
- Institut Teknologi Bandung (home sweet home)
- StackOverflow (our lord and savior)
- ChatGPT + Claude + Gemini (when StackOverflow wasn't enough)
- Coffee (the real MVP)
- Energy drinks (RIP our livers)
- Our parents (sorry for disappointing you)
- That one YouTube tutorial that saved our lives

---

**Course**: IF2130 - Sistem Operasi  
**Institution**: Institut Teknologi Bandung  
**Year**: 2025  
**Status**: Barely functional but we vibing 🔥
