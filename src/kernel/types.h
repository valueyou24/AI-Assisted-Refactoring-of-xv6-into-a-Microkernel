// Proj7-Deep source attribution (shared kernel, service and user header).
// Base: MIT xv6-riscv rev5 (MIT, src/LICENSE) via Beihang HandsoMeOS
// 41290d3 (BSD-2-Clause, root LICENSE). The latter supplies the HAL,
// LoongArch port (credits xv6-loongarch-exp), VFS, ext2 and FAT32.
// Public xv6-extend-vfs tests 21a6ac68 are separate GPLv3 test inputs.
// DeepSystem added user services, IPC, recovery and fault experiments.
// See src/README.md and docs/compliance.md for paths, changes and licenses.

typedef unsigned int   uint;
typedef unsigned short ushort;
typedef unsigned char  uchar;

typedef unsigned char uint8;
typedef unsigned short uint16;
typedef unsigned int  uint32;
typedef unsigned long uint64;

typedef uint64 pde_t;
