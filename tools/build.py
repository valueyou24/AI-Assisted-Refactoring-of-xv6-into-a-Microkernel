"""Build in an isolated directory with Zig 0.14.1 (no WSL or cross GCC required)."""
import hashlib, argparse, os, re, shutil, subprocess, sys
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
from disk import ext2

ROOT = Path(__file__).resolve().parents[1]

def run(*args):
    subprocess.run(args, check=True)

def build(arch, src, out):
    la = arch == "loongarch"
    out.mkdir(parents=True, exist_ok=True)
    os.chdir(out)
    for folder in ("kernel", "service", "user", "tests", "mkfs"):
        if (src/folder).exists():
            shutil.copytree(src/folder, folder, dirs_exist_ok=True,
                            ignore=shutil.ignore_patterns("*.o", "*.d", "*.asm", "*.sym", "_*"))
    for f in ("hello.c", "README"):
        shutil.copyfile(src/f, f)
    flags = ("-target loongarch64-freestanding-none -mabi=lp64s -DARCH_LOONGARCH -Ikernel/arch/loongarch"
             if la else "-target riscv64-freestanding-none -mcpu=generic_rv64+m+a+c+zicsr+zifencei -mabi=lp64 -mcmodel=medany -DARCH_RISCV")
    flags += " -I. -Ikernel -O2 -ffreestanding -fno-stack-protector -fno-pic -fno-sanitize=all -fno-omit-frame-pointer -fno-unwind-tables -fno-asynchronous-unwind-tables -Wall -Wno-gnu-designator -Wno-deprecated-non-prototype"
    flags += " "+os.getenv("EXTRA_CFLAGS","")
    def cc(file):
        run("zig","cc",*flags.split(),*(["-DSERVICE"] if file.startswith("service/") else []),"-c",file,"-o",file[:-2]+".o")
    def link(target, ld, obj, *args):
        run("zig","ld.lld","-z","max-page-size=4096","-T",ld,"-o",target,*args,*[f[:-2]+".o" for f in obj])
    with open("user/usys.S","wb") as fp:
        subprocess.run(["perl","user/usys.pl"],stdout=fp,check=True)
    mk = (src/"Makefile").read_text()
    def objects(line):
        return re.findall(r"\$K/([\w/]+)\.o",line)
    common = objects(mk.split("COMMON_OBJS =")[1].split("ifeq")[0])
    platform = objects(mk.split("ARCH_OBJS =")[1+int(la)].split("KERNEL_LD")[0])
    kernel = ["kernel/"+f+(".S" if Path("kernel/"+f+".S").exists() else ".c") for f in platform+common]
    progs = re.findall(r"\$U/_(\w+)",mk.split("UPROGS=")[1].split("EXT2IMG")[0])
    lib = ["user/ulib.c","user/usys.S","user/printf.c","user/umalloc.c"]
    services = sorted("service/"+p.name for p in (src/"service").glob("*.c"))
    with ThreadPoolExecutor(6) as pool:
        list(pool.map(cc, [f for f in kernel if f!="kernel/images.S"]+services+lib+["user/"+p+".c" for p in progs]))
        if services:
            for name in ("volume","drive","line"):
                group = [s for s in services if Path(s).stem not in {"drive","line"}] if name=="volume" else ["service/"+name+".c"]
                link("service/"+name,"service/service.ld",group+["user/usys.S","kernel/string.c"],"-s")
            # Zig does not include .incbin dependencies in all cache keys.
            # Name the assembly unit by digest, then check the linked bytes.
            blobs=[Path("service",x).read_bytes() for x in ("volume","drive","line")]
            digest=hashlib.sha256(b"".join(blobs)).hexdigest()
            unit="kernel/embed_"+digest+".S"
            shutil.copyfile("kernel/images.S",unit)
            cc(unit)
            kernel[kernel.index("kernel/images.S")]=unit
        prefix = "kernel/arch/loongarch/" if la else "kernel/"
        link("kernel/kernel",prefix+"kernel.ld",kernel)
        if services:
            image=Path("kernel/kernel").read_bytes()
            if any(blob not in image for blob in blobs):
                raise RuntimeError("stale embedded service ELF")
        def user(name):
            link("user/_"+name,prefix+"user.ld" if la else "user/user.ld",["user/"+name+".c"]+lib,"-e","start","-s")
        list(pool.map(user,progs))
    for tool in ("mkfs","mkfat32"):
        exe = Path("mkfs")/(tool+(".exe" if os.name=="nt" else ""))
        if not exe.exists() or exe.stat().st_mtime < Path("mkfs/"+tool+".c").stat().st_mtime:
            run("zig","cc","-O2","-I.","-o",exe,"mkfs/"+tool+".c")
    for p in ("hello","test1","test2"):
        shutil.copyfile("user/_"+p,"tests/"+p)
    run("./mkfs/mkfs","fs.img","README","hello.c","tests/cmds.sh","tests/hello.c","tests/test1","tests/test2","tests/hello",*["user/_"+p for p in progs])
    run("./mkfs/mkfat32","fat32.img")
    with open("fs.img","ab") as disk:
        disk.write(ext2(Path("hello.c").read_bytes()))
        with open("fat32.img","rb") as fat:
            shutil.copyfileobj(fat,disk)
    print(arch, out, "OK")

if __name__=="__main__":
    a=argparse.ArgumentParser()
    a.add_argument("arch", choices=["riscv","loongarch"])
    a.add_argument("--src",type=Path,default=ROOT/"src")
    a.add_argument("--out",type=Path,default=ROOT/"build")
    opt=a.parse_args()
    build(opt.arch,opt.src.resolve(),opt.out.resolve()/opt.arch)
