"""Run both rev5 sets on three vCPUs as an extra scheduler check."""
import sys
from verify import ROOT, clone_disk, session

if __name__=="__main__":
    arch=sys.argv[1]
    if arch not in ["riscv","loongarch"]:
        raise SystemExit("choose riscv or loongarch")
    out=ROOT/"build"/arch/"results"
    out.mkdir(exist_ok=True)
    for case in ["quick","full"]:
        disk=clone_disk(ROOT/"build",arch)
        try:
            with (out/(case+"3.txt")).open("wb") as f:
                session(arch,case,disk,f,3,"")
            print(arch,case,"3 CPU PASS",flush=True)
        finally:
            disk.unlink()
