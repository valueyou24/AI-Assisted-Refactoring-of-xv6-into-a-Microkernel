"""Rebuild the imported monolith with just host and LLVM compatibility edits."""
from pathlib import Path
from build import ROOT, build
import shutil, subprocess, argparse, zipfile, io

if __name__=="__main__":
    a=argparse.ArgumentParser()
    a.add_argument("arch",choices=["riscv","loongarch"])
    o=a.parse_args()
    root=ROOT/"build"/"reference"
    data=subprocess.check_output(["git","archive","--format=zip","dfe18a29ac218eff44b630ed480098506ea380ba","src"],cwd=ROOT)
    with zipfile.ZipFile(io.BytesIO(data)) as z:
        z.extractall(root)
    for name in ["mkfs/mkfs.c","user/user.ld","kernel/arch/loongarch/user.ld",
                 *["kernel/arch/loongarch/"+x+".S" for x in ("entry","kernelvec","merror","tlbrefill","uservec")]]:
        shutil.copyfile(ROOT/"src"/name,root/"src"/name)
    build(o.arch,root/"src",root/o.arch)
