"""Run an isolated QEMU instance. TCP on loopback avoids Windows stdio buffering."""
import argparse, socket, subprocess, time, tempfile, shutil
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]

class Guest:
    def __init__(self, arch, image, log, cpus=1, root=ROOT/"build"):
        self.log=log
        self.data=b""
        self.arch=arch
        self.image=image
        self.cpus=cpus
        self.root=root

    def __enter__(self):
        with socket.socket() as server:
            server.bind(("127.0.0.1",0))
            server.listen(1)
            server.settimeout(12)
            serial="tcp:127.0.0.1:"+str(server.getsockname()[1])
            args=["qemu-system-"+self.arch+"64","-machine","virt","-kernel","kernel/kernel",
                  "-smp",str(self.cpus),"-display","none","-monitor","none","-serial",serial,
                  "-net","none","-no-reboot","-drive",f"file={self.image},if=none,format=raw,id=x0"]
            if self.arch=="riscv":
                args+=["-bios","none","-m","128M","-global","virtio-mmio.force-legacy=false",
                       "-device","virtio-blk-device,drive=x0,bus=virtio-mmio-bus.0"]
            else:
                args+=["-m","1G","-device","virtio-blk-pci,drive=x0,disable-legacy=on,vectors=0"]
            self.proc=subprocess.Popen(args,cwd=self.root/self.arch,stdin=subprocess.DEVNULL)
            try:
                self.conn,_=server.accept()
            except BaseException:
                self.proc.kill()
                self.proc.wait()
                raise
        return self

    def __exit__(self,*_):
        self.proc.kill()
        self.proc.wait()
        self.conn.close()

    def wait(self, pattern=b"$ ", timeout=30, start=0):
        deadline=time.monotonic()+timeout
        while time.monotonic()<deadline:
            self.conn.settimeout(max(0.01,deadline-time.monotonic()))
            try:
                b=self.conn.recv(16384)
            except socket.timeout:
                break
            if not b: break
            self.data+=b
            self.log.write(b)
            self.log.flush()
            if b"panic:" in self.data[start:]:
                raise RuntimeError("kernel panic")
            if pattern in self.data[start:]:
                return
        raise TimeoutError(repr(self.data[-380:]))

    def cmd(self, text, timeout=180, pattern=b"$ "):
        start=len(self.data)
        self.conn.sendall(text.encode()+b"\n")
        self.wait(pattern,timeout,start)

def clone_disk(root,arch):
    f=tempfile.NamedTemporaryFile(dir=root/arch,suffix=".img",delete=False)
    f.close()
    image=Path(f.name)
    shutil.copyfile(root/arch/"fs.img",image)
    return image

if __name__=="__main__":
    import sys
    p=argparse.ArgumentParser()
    p.add_argument("arch",choices=("riscv","loongarch"))
    p.add_argument("commands",nargs="*")
    p.add_argument("--cpus",type=int,default=1)
    p.add_argument("--root",type=Path,default=ROOT/"build")
    o=p.parse_args()
    disk=clone_disk(o.root,o.arch)
    try:
        with Guest(o.arch,disk.name,sys.stdout.buffer,o.cpus,o.root) as g:
            g.wait(timeout=10)
            for command in o.commands:
                g.cmd(command)
            if not o.commands:
                while True:
                    try: g.cmd(input())
                    except (EOFError,KeyboardInterrupt): break
    finally:
        disk.unlink()
