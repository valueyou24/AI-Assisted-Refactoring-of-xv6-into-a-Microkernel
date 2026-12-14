#include <stdarg.h>
#include "types.h"
#include "riscv.h"
#include "defs.h"
#include "param.h"
#include "spinlock.h"
#include "sleeplock.h"
#include "fs.h"
#include "buf.h"
#include "port.h"

// Single consumer. Keep lock assertions so re-entrant bugs trap in user mode.
void initlock(struct spinlock *l,char *s) { l->locked=0; l->name=s; }
void acquire(struct spinlock *l) { if(l->locked++) panic("recursive lock"); }
void release(struct spinlock *l) { if(!l->locked--) panic("bad unlock"); }
int holding(struct spinlock *l) { return l->locked; }
void initsleeplock(struct sleeplock *l,char *s) { l->locked=0; l->name=s; }
void acquiresleep(struct sleeplock *l) { if(l->locked++) panic("recursive sleep lock"); }
void releasesleep(struct sleeplock *l) { if(!l->locked--) panic("bad sleep unlock"); }
int holdingsleep(struct sleeplock *l) { return l->locked; }
void sleep(void *p,struct spinlock *l) { panic("unexpected wait"); }
void wakeup(void *p) {}
// Backend diagnostics use decimal fields only. Do not pass format strings
// from a server to the kernel's variadic printer.
int
printf(char *s,...)
{
  va_list ap;
  va_start(ap,s);
  char buf[80];
  int i=0;
  while(*s && i<sizeof(buf)-1){
    if(s[0]=='%' && s[1]=='d'){
      char digits[10];
      int n=0;
      uint v=va_arg(ap,uint);
      do {
        digits[n++]='0'+v%10;
      } while((v/=10)!=0);
      while(n && i<sizeof(buf)-1)
        buf[i++]=digits[--n];
      s+=2;
    } else {
      buf[i++]=*s++;
    }
  }
  va_end(ap);
  buf[i]=0;
  return report(buf);
}
void panic(char *s) { report(s); __builtin_trap(); }

int either_copyin(void *dst,int user,uint64 src,uint64 n)
{
  if(user) return -1;
  memmove(dst,(void *)src,n);
  return 0;
}

int either_copyout(int user,uint64 dst,void *src,uint64 n)
{
  return either_copyin((void *)dst,user,(uint64)src,n);
}

// Volatile redo set, owned by a single RPC. Nothing reaches the drive until
// the kernel accepts the response. Preserve xv6's log barriers and ordering.
struct change staged[CHANGE_MAX] TRANSIENT;
int count TRANSIENT;

void
hal_disk_rw(struct buf *b,int writing)
{
  int i;
  for(i=count-1;i>=0;i--)
    if(staged[i].dev==b->dev && staged[i].block==b->blockno)
      break;
  if(!writing){
    if(i>=0)
      memmove(b->data,staged[i].data,BSIZE);
    else if(fetchblock(b->dev,b->blockno,b->data)!=BSIZE)
      panic("block read failed");
    return;
  }
  if(i<0 || b->dev==ROOTDEV){
    if(count==CHANGE_MAX)
      panic("redo set full");
    i=count++;
    staged[i].dev=b->dev;
    staged[i].block=b->blockno;
  }
  memmove(staged[i].data,b->data,BSIZE);
}
