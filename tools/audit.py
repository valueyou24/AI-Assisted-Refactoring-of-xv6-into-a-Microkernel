"""Verify service isolation in the linked ELF files (pip install pyelftools)."""
from pathlib import Path
from elftools.elf.elffile import ELFFile
import hashlib,sys

root=Path(__file__).resolve().parents[1]/"build"
for arch in ["riscv","loongarch"]:
    print(arch)
    for name in ("kernel/kernel","service/volume","service/line","service/drive"):
        p=root/arch/name
        with p.open("rb") as f:
            elf=ELFFile(f)
            print(name,elf.header.e_machine,hashlib.sha256(p.read_bytes()).hexdigest())
            if elf.header.e_machine!=("EM_RISCV" if arch=="riscv" else "EM_LOONGARCH"):
                sys.exit("wrong machine")
            if name=="kernel/kernel":
                names={s.name for s in elf.get_section_by_name(".symtab").iter_symbols()}
                for n in ("rpc","restart","transfer","volume_elf","drive_elf","line_elf"):
                    if n not in names: sys.exit("missing "+n)
                for n in ("fsinit","ilock","bread","vfs_mount","ext2_get_fs_ops","fat32_get_fs_ops","log_write","virtio_disk_rw"):
                    if n in names: sys.exit("unexpected kernel symbol "+n)
                print("PASS kernel symbol boundary")
            else:
                if p.read_bytes() not in (root/arch/"kernel/kernel").read_bytes():
                    sys.exit("stale embedded "+name)
                segments=[s.header for s in elf.iter_segments() if s.header.p_type=="PT_LOAD"]
                if [s.p_flags for s in segments]!=[5,6] or segments[1].p_filesz>32768:
                    sys.exit("invalid service segments")
                print("RX",segments[0].p_memsz,"RW",segments[1].p_memsz,"saved",segments[1].p_filesz)
