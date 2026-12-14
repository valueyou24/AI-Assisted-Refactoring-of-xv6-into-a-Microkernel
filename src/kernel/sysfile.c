//
// File-system system calls.
// Mostly argument checking, since we don't trust
// user code, and calls into file.c and fs.c.
//

#include "types.h"
#include "riscv.h"
#include "defs.h"
#include "param.h"
#include "stat.h"
#include "spinlock.h"
#include "proc.h"
#include "fs.h"
#include "sleeplock.h"
#include "file.h"
#include "fcntl.h"

#include "port.h"
static int
pathop(uint op)
{
  struct request h={.op=op,.cwd=myproc()->cwd};
  if(argstr(0,h.path,op==MOUNT ? 16 : MAXPATH)<0)
    return -1;
  if((op==LINK || op==MOUNT) && argstr(1,h.other,MAXPATH)<0)
    return -1;
  int a=0,b=0;
  if(op==NODE)
    argint(1,&a);
  if(op==NODE || op==MOUNT)
    argint(2,&b);
  h.arg=a;
  h.aux=b;
  return rpc(VOLUME,&h,0,0,0,0);
}

uint64 sys_mount(void) { return pathop(MOUNT); }
uint64 sys_umount(void) { return pathop(UMOUNT); }
uint64 sys_link(void) { return pathop(LINK); }
uint64 sys_unlink(void) { return pathop(UNLINK); }
uint64 sys_mkdir(void) { return pathop(MKDIR); }
uint64 sys_mknod(void) { return pathop(NODE); }

uint64
sys_chdir(void)
{
  int t=pathop(CD);
  if(t<=0)
    return -1;
  struct proc *p=myproc();
  cwdget(t);
  cwdput(p->cwd);
  p->cwd=t;
  return 0;
}

// Fetch the nth word-sized system call argument as a file descriptor
// and return both the descriptor and the corresponding struct file.
static int
argfd(int n, int *pfd, struct file **pf)
{
  int fd;
  struct file *f;

  argint(n, &fd);
  if(fd < 0 || fd >= NOFILE || (f=myproc()->ofile[fd]) == 0)
    return -1;
  if(pfd)
    *pfd = fd;
  if(pf)
    *pf = f;
  return 0;
}

// Allocate a file descriptor for the given file.
// Takes over file reference from caller on success.
static int
fdalloc(struct file *f)
{
  int fd;
  struct proc *p = myproc();

  for(fd = 0; fd < NOFILE; fd++){
    if(p->ofile[fd] == 0){
      p->ofile[fd] = f;
      return fd;
    }
  }
  return -1;
}

uint64
sys_dup(void)
{
  struct file *f;
  int fd;

  if(argfd(0, 0, &f) < 0)
    return -1;
  if((fd=fdalloc(f)) < 0)
    return -1;
  filedup(f);
  return fd;
}

uint64
sys_read(void)
{
  struct file *f;
  int n;
  uint64 p;

  argaddr(1, &p);
  argint(2, &n);
  if(argfd(0, 0, &f) < 0)
    return -1;
  return fileread(f, p, n);
}

uint64
sys_write(void)
{
  struct file *f;
  int n;
  uint64 p;

  argaddr(1, &p);
  argint(2, &n);
  if(argfd(0, 0, &f) < 0)
    return -1;

  return filewrite(f, p, n);
}

uint64
sys_close(void)
{
  int fd;
  struct file *f;

  if(argfd(0, &fd, &f) < 0)
    return -1;
  myproc()->ofile[fd] = 0;
  fileclose(f);
  return 0;
}

uint64
sys_fstat(void)
{
  struct file *f;
  uint64 st; // user pointer to struct stat

  argaddr(1, &st);
  if(argfd(0, 0, &f) < 0)
    return -1;
  return filestat(f, st);
}

uint64
sys_open(void)
{
  char path[MAXPATH];
  int mode, device=-1;
  argint(1,&mode);
  if(argstr(0,path,sizeof(path))<0)
    return -1;
  struct file *f=filealloc();
  if(!f)
    return -1;
  int fd=fdalloc(f);
  if(fd<0){
    fileclose(f);
    return -1;
  }
  int t=vopen(path,mode,&device);
  if(t<=0){
    myproc()->ofile[fd]=0;
    fileclose(f);
    return -1;
  }
  f->type=device<0 ? FD_INODE : FD_DEVICE;
  f->major=device;
  f->token=t;
  f->off=0;
  f->readable=!(mode & O_WRONLY);
  f->writable=mode & (O_WRONLY|O_RDWR);
  return fd;
}

uint64
sys_exec(void)
{
  char path[MAXPATH], *argv[MAXARG];
  int i;
  uint64 uargv, uarg;

  argaddr(1, &uargv);
  if(argstr(0, path, MAXPATH) < 0) {
    return -1;
  }
  memset(argv, 0, sizeof(argv));
  for(i=0;; i++){
    if(i >= NELEM(argv)){
      goto bad;
    }
    if(fetchaddr(uargv+sizeof(uint64)*i, (uint64*)&uarg) < 0){
      goto bad;
    }
    if(uarg == 0){
      argv[i] = 0;
      break;
    }
    argv[i] = kalloc();
    if(argv[i] == 0)
      goto bad;
    if(fetchstr(uarg, argv[i], PGSIZE) < 0)
      goto bad;
  }

  int ret = kexec(path, argv);

  for(i = 0; i < NELEM(argv) && argv[i] != 0; i++)
    kfree(argv[i]);

  return ret;

 bad:
  for(i = 0; i < NELEM(argv) && argv[i] != 0; i++)
    kfree(argv[i]);
  return -1;
}

uint64
sys_pipe(void)
{
  uint64 fdarray; // user pointer to array of two integers
  struct file *rf, *wf;
  int fd0, fd1;
  struct proc *p = myproc();

  argaddr(0, &fdarray);
  if(pipealloc(&rf, &wf) < 0)
    return -1;
  fd0 = -1;
  if((fd0 = fdalloc(rf)) < 0 || (fd1 = fdalloc(wf)) < 0){
    if(fd0 >= 0)
      p->ofile[fd0] = 0;
    fileclose(rf);
    fileclose(wf);
    return -1;
  }
  if(copyout(p->pagetable, fdarray, (char*)&fd0, sizeof(fd0)) < 0 ||
     copyout(p->pagetable, fdarray+sizeof(fd0), (char *)&fd1, sizeof(fd1)) < 0){
    p->ofile[fd0] = 0;
    p->ofile[fd1] = 0;
    fileclose(rf);
    fileclose(wf);
    return -1;
  }
  return 0;
}
