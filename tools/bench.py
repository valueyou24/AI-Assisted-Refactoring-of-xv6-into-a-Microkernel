"""End-to-end time of unchanged vfsbench, including shell, exec and serial output."""
import csv,io,statistics,time
from guest import Guest,ROOT,clone_disk

def measure(arch,root):
    image=clone_disk(root,arch)
    results=[]
    try:
        with Guest(arch,image.name,io.BytesIO(),root=root) as g:
            g.wait()
            for path in ("/bench", "/mnt/b", "/fat/b"):
                if path!="/bench":
                    directory=path[:-2]
                    g.cmd("mkdir "+directory)
                    g.cmd("mount "+("ext2" if directory=="/mnt" else "fat32")+" "+directory)
                    if b"mount: failed" in g.data:
                        raise RuntimeError("mount")
                start=len(g.data)
                t=time.perf_counter_ns()
                g.cmd("vfsbench "+path+" 2 64")
                ms=(time.perf_counter_ns()-t)/1e6
                text=g.data[start:].decode()
                if "vfsbench: read 2 x 65536 bytes" not in text or "failed" in text:
                    raise RuntimeError(text)
                results.append(round(ms,2))
        return results
    finally:
        image.unlink()

if __name__=="__main__":
    out=ROOT/"build"/"timings.csv"
    with out.open("w",newline="") as f:
        w=csv.writer(f)
        w.writerow(["arch","build","trial","xv6_ms","ext2_ms","fat32_ms"])
        for arch in ("riscv","loongarch"):
            series={"reference":[],"deep":[]}
            for i in range(5):
                for label in list(series)[::1 if i%2==0 else -1]:
                    root=ROOT/"build"
                    r=measure(arch,root/"reference" if label=="reference" else root)
                    series[label].append(r)
                    w.writerow([arch,label,i+1,*r])
                    f.flush()
            for key,rows in series.items():
                print(arch,key,[statistics.median(a) for a in zip(*rows)],flush=True)
