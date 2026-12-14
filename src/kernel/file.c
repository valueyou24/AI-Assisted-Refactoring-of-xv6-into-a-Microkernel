//
// Support functions for system calls that involve file descriptors.
//

#include "types.h"
#include "riscv.h"
#include "defs.h"
#include "param.h"
#include "fs.h"
#include "spinlock.h"
#include "sleeplock.h"
#include "file.h"
#include "stat.h"
#include "proc.h"
#include "port.h"

struct devsw devsw[NDEV];
static struct sleeplock offsets[NFILE];
static int dirs[NFILE+2*NPROC+2];
struct {
  struct spinlock lock;
  struct file file[NFILE];
} ftable;

void
fileinit(void)
{
  for(int i=0;i<NFILE;i++) initsleeplock(&offsets[i],"offset");
  initlock(&ftable.lock, "ftable");
}

// Allocate a file structure.
struct file*
filealloc(void)
{
  struct file *f;

  acquire(&ftable.lock);
  for(f = ftable.file; f < ftable.file + NFILE; f++){
    if(f->ref == 0){
      f->ref = 1;
      f->type = FD_NONE;
      release(&ftable.lock);
      return f;
    }
  }
  release(&ftable.lock);
  return 0;
}

// Increment ref count for file f.
struct file*
filedup(struct file *f)
{
  acquire(&ftable.lock);
  if(f->ref < 1)
    panic("filedup");
  f->ref++;
  release(&ftable.lock);
  return f;
}

// Close file f.  (Decrement ref count, close when reaches 0.)
void
fileclose(struct file *f)
{
  struct file ff;

  acquire(&ftable.lock);
  if(f->ref < 1)
    panic("fileclose");
  if(--f->ref > 0){
    release(&ftable.lock);
    return;
  }
  ff = *f;
  f->ref = 0;
  f->type = FD_NONE;
  release(&ftable.lock);

  if(ff.type == FD_PIPE){
    pipeclose(ff.pipe, ff.writable);
  } else if(ff.type == FD_INODE || ff.type == FD_DEVICE){
    vdrop(ff.token);
  }
}

int
vopen(char *path,int mode,int *device)
{
  struct request h={.op=OPEN,.arg=mode,.cwd=myproc()->cwd};
  safestrcpy(h.path,path,sizeof(h.path));
  int t=rpc(VOLUME,&h,0,0,0,0);
  if(device) *device=(int)h.aux-1;
  return t;
}

void
vdrop(uint t)
{
  struct request h={.op=DROP,.token=t};
  rpc(VOLUME,&h,0,0,0,0);
}

// A fork only increments the local directory pin, without sleeping while
// allocproc still owns the child lock. Token zero denotes the permanent root.
void cwdget(uint t)
{
  if(t && t<NELEM(dirs))
    __sync_fetch_and_add(&dirs[t],1);
}

void cwdput(uint t)
{
  if(t && t<NELEM(dirs) && __sync_sub_and_fetch(&dirs[t],1)==0)
    vdrop(t);
}

int
filestat(struct file *f,uint64 addr)
{
  if(f->type!=FD_INODE && f->type!=FD_DEVICE)
    return -1;
  struct request h={.op=STAT,.token=f->token};
  return rpc(VOLUME,&h,addr,0,sizeof(struct stat),1)==sizeof(struct stat) ? 0 : -1;
}

static int
stream(struct file *f,uint64 addr,int n,int wr)
{
  if(n<0 || (wr ? !f->writable : !f->readable))
    return -1;
  if(f->type==FD_PIPE)
    return wr ? pipewrite(f->pipe,addr,n) : piperead(f->pipe,addr,n);
  if(f->type==FD_DEVICE){
    if(f->major!=CONSOLE)
      return -1;
    return wr ? devsw[CONSOLE].write(1,addr,n) : devsw[CONSOLE].read(1,addr,n);
  }
  int limit=wr ? ((MAXOPBLOCKS-4)/2)*BSIZE : BURST;
  struct sleeplock *l=&offsets[f-ftable.file];
  int done=0;
  while(done<n){
    int m=n-done;
    if(m>limit) m=limit;
    acquiresleep(l);
    struct request h={.op=wr ? WRITE : READ,.token=f->token,.off=f->off,.n=m};
    int r=rpc(VOLUME,&h,addr+done,wr ? m : 0,wr ? 0 : m,1);
    if(r>0 && r<=m) f->off+=r;
    releasesleep(l);
    if(r<0 || r>m || (wr && r!=m))
      return -1;
    done+=r;
    if(r<m)
      break;
  }
  return done;
}
int fileread(struct file *f,uint64 addr,int n) { return stream(f,addr,n,0); }
int filewrite(struct file *f,uint64 addr,int n) { return stream(f,addr,n,1); }
