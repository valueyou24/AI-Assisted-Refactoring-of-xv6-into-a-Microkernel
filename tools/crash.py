"""Power-cut tests, separate from restarting a single service."""
import argparse,time,sys,re
from guest import ROOT,Guest,clone_disk

def one(arch,cmd,log,attempt):
    disk=clone_disk(ROOT/"build",arch)
    try:
        with Guest(arch,disk.name,log) as g:
            g.wait()
            if cmd=="logstress":
                g.conn.sendall(b"logstress f0 f1 f2 f3 f4 f5\n")
                time.sleep(.19+attempt*.061)
            else:
                g.cmd(cmd,pattern=b"wait for kill and reclaim")
        log.write(b"\n--- host cut power / same disk ---\n")
        with Guest(arch,disk.name,log) as g:
            g.wait()
            g.cmd("ls")
            if cmd=="logstress":
                return bool(re.search(rb"\nrecovering tail \d+ dst \d+",g.data)) and b"\nf5 " in g.data
            return bool(re.search(rb"\nireclaim: orphaned inode \d+",g.data))
    finally:
        disk.unlink()

if __name__=="__main__":
    a=argparse.ArgumentParser()
    a.add_argument("arch",choices=["riscv","loongarch"])
    arch=a.parse_args().arch
    out=ROOT/"build"/arch/"results"
    out.mkdir(exist_ok=True)
    success=True
    for cmd in ["forphan","dorphan","logstress"]:
        with open(out/(cmd+".txt"),"wb") as f:
            for i in range(5 if cmd=="logstress" else 1):
                if one(arch,cmd,f,i):
                    print(arch,cmd,"PASS attempt",i+1,flush=True)
                    break
            else:
                print(arch,cmd,"FAIL",flush=True)
                success=False
    sys.exit(not success)
