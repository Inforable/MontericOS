[![Review Assignment Due Date](https://classroom.github.com/assets/deadline-readme-button-22041afd0340ce965d47ae6ef1cefeee28c7c493a6346c4f15d667ab976d596c.svg)](https://classroom.github.com/a/RYoGTaJ4)

# montericOS

A simple operating system implementation for IF2130 - Sistem Operasi 2025.

## About

montericOS is an educational operating system project developed as part of the Operating Systems course (IF2130) at Institut Teknologi Bandung. This project demonstrates fundamental OS concepts including process management, memory management, file systems, and kernel development.

## Features

- **Kernel Development**: Basic kernel implementation with system calls
- **Process Management**: Process creation, scheduling, and termination
- **Memory Management**: Virtual memory and paging system
- **File System**: Simple file system implementation
- **Shell Interface**: Basic command-line interface
- **Device Drivers**: Basic I/O device management

## Prerequisites

- GCC Cross-Compiler
- NASM (Netwide Assembler)
- QEMU (for emulation)
- Make
- Git

## Installation & Setup

1. Clone the repository:

   ```bash
   git clone <repository-url>
   cd os-2025-montericos
   ```

2. Install required dependencies:

   ```bash
   # On Ubuntu/Debian
   sudo apt update
   sudo apt install build-essential nasm qemu-system-x86 qemu-utils

   # On macOS (using Homebrew)
   brew install nasm qemu
   ```
3. (Optional) Clean the object files first:
   ```bash
   make clean
   ```

4. Build the operating system:
   ```bash
   make build && make disk && make insert-shell && make insert-clock
   ```

## Running montericOS

To run montericOS in QEMU emulator:

```bash
make run
```

## Project Structure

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

## 🎯 Usage

Once montericOS boots, you can use the following basic commands:

- `ls` - List files and directories
- `cat <filename>` - Display file contents
- `mkdir <dirname>` - Create directory
- `rm <filename>` - Remove file
- `ps` - Show running processes
- `help` - Display available commands
- `clear` - Clear screen
- `exec` - Execute binary files

## 👥 Team - montericOS

This project is developed by:

- Frederiko Eldad Mugiyono - 13523147 - MVP COOOO
- Naufarrel Zhafif Abhista - 13523149 - Izin ngeco-ck
- Hasri Fayadh Muqaffa - 13523156 - bang mv gmn bang
- I Made Wiweka Putera - 13523160 - info ngetik kibrot

## 📄 License

This project is for educational purposes as part of IF2130 - Sistem Operasi at Institut Teknologi Bandung.

## 🙏 Acknowledgments

- IF2130 Assistants (Ril thanks!!!)
- Institut Teknologi Bandung
- OSDev Community
- Various OS development resources and tutorials

---

**Course**: IF2130 - Sistem Operasi  
**Institution**: Institut Teknologi Bandung  
**Year**: 2025
