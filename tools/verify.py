"""Drive unchanged HandsoMeOS command lists and enforce their literal assertions."""
import argparse, re, time, hashlib, subprocess, sys
from guest import ROOT, Guest, clone_disk

SUITE="public_vfs error semantics mount_lifecycle ext2 fat32 persist mount_storm remount_io smp".split()

def validate(text,rules):
    errors=[]
    for pattern in re.findall(r'--expect\s+"([^"]+)"',rules):
        if pattern not in text:
            errors.append("missing "+pattern)
    for pattern in re.findall(r'--reject\s+"([^"]+)"',rules):
        if pattern in text:
            errors.append("rejected "+pattern)
    for pattern,n in re.findall(r'--expect-count\s+"([^"]+)"\s+(\d+)',rules):
        if text.count(pattern)!=int(n):
            errors.append(f"{pattern!r} expected {n} got {text.count(pattern)}")
    if not re.search(r'--expect\s+"',rules):
        errors.append("no assertions found")
    if errors:
        raise ValueError(", ".join(errors))

def session(arch,case,disk,log,cpus,phase):
    with Guest(arch,disk.name,log,cpus) as g:
        g.wait()
        if case in ("quick","full"):
            g.cmd("usertests"+(" -q" if case=="quick" else ""),900)
            text=g.data.decode(errors="replace")
            if "\nALL TESTS PASSED" not in text or "FAILED" in text:
                raise ValueError("usertests failure")
        elif case=="recover":
            for line in ["mkdir /mnt","mkdir /fat","mount ext2 /mnt","mount fat32 /fat",
                         "echo EXT2_LIVE > /mnt/test","echo FAT_LIVE > /fat/test"]:
                g.cmd(line)
            for _ in range(3):
                g.cmd("deepcheck run")
            g.cmd("cat /mnt/test")
            g.cmd("cat /fat/test")
            if b"\nEXT2_LIVE\n" not in g.data or b"\nFAT_LIVE\n" not in g.data:
                raise ValueError("lost mount")
            if g.data.count(b"DEEPCHECK PASS")!=3 or b"DEEPCHECK FAIL" in g.data:
                raise ValueError("recovery failure")
        else:
            folder=ROOT/"tests"/case
            commands=(folder/(phase+"cmds.sh")).read_text(encoding="utf8").splitlines()
            for line in commands:
                line=line.strip()
                if line and not line.startswith("#"):
                    g.cmd(line,300,b"\nPUBLIC_VFS_DONE\n$ " if line=="echo PUBLIC_VFS_DONE" else b"$ ")
                    if line.endswith("&") and case=="error":
                        time.sleep(.2)
            rules=(folder/"run.sh").read_text(encoding="utf8").split("run_qemu_case.py")[2 if phase=="read." else 1]
            validate(g.data.decode(errors="replace"),rules)
            if case=="smp":
                for mode,n in (("keep",4),("full",2),("verify",4)):
                    if g.data.count(f"bigfile: ok (1048576 bytes, {mode})".encode())!=n:
                        raise ValueError("incomplete concurrent I/O: "+mode)
                if b"bigfile: write failed" in g.data:
                    raise ValueError("short write")
        if case!="recover" and b"[port] restored" in g.data:
            raise ValueError("unexpected service restart")

def run(arch,case,out):
    cpus=3 if case in ("smp","mount_storm","recover") else 1
    disk=clone_disk(ROOT/"build",arch)
    try:
        with open(out/(case+".txt"),"wb") as log:
            for phase in (["write.","read."] if case=="persist" else [""]):
                session(arch,case,disk,log,cpus,phase)
    finally:
        disk.unlink()
    return cpus

if __name__=="__main__":
    p=argparse.ArgumentParser()
    p.add_argument("arch",choices=["riscv","loongarch"])
    p.add_argument("tests",nargs="*")
    o=p.parse_args()
    out=ROOT/"build"/o.arch/"results"
    out.mkdir(exist_ok=True)
    failures=0
    print(subprocess.check_output(["qemu-system-"+o.arch+"64","--version"]).decode().splitlines()[0])
    for f in ["kernel/kernel","fs.img"]:
        print(f,hashlib.sha256((out.parent/f).read_bytes()).hexdigest())
    for t in o.tests or [*SUITE,"recover","quick","full"]:
        start=time.monotonic()
        try:
            cpu=run(o.arch,t,out)
            print(o.arch,t,"PASS",cpu,"CPU",round(time.monotonic()-start,2),"s",flush=True)
        except Exception as e:
            print(o.arch,t,"FAIL",str(e),flush=True)
            failures+=1
    sys.exit(bool(failures))
