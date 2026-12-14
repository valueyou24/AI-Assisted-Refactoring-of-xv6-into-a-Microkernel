#include <stdarg.h>

#include "types.h"
#include "param.h"
#include "spinlock.h"
#include "sleeplock.h"
#include "fs.h"
#include "file.h"
#include "memlayout.h"
#include "riscv.h"
#include "defs.h"
#include "proc.h"

#include "port.h"

// Interrupt context only appends raw bytes. Never perform an RPC here.
static struct {
  struct spinlock lock;
  struct sleeplock reader;
  uint r,w;
  uchar raw[256];
} cons;

void consputc(int c) { uartputc_sync(c); }

void
consoleintr(int c)
{
  if(c==16){
    procdump();
    return;
  }
  acquire(&cons.lock);
  if(cons.w-cons.r<sizeof(cons.raw)){
    cons.raw[cons.w++%sizeof(cons.raw)]=c;
    wakeup(&cons);
  }
  release(&cons.lock);
}

static int
consoleread(int user,uint64 dst,int n)
{
  if(n<=0) return n;
  struct request h={.op=RX,.n=n>128 ? 128 : n};
  acquiresleep(&cons.reader);
  int r;
  while((r=rpc(LINE,&h,dst,0,h.n,user))==-2){
    acquire(&cons.lock);
    while(cons.r==cons.w && !killed(myproc()))
      sleep(&cons,&cons.lock);
    if(killed(myproc())){
      release(&cons.lock);
      r=-1;
      break;
    }
    h.arg=cons.raw[cons.r++%sizeof(cons.raw)];
    release(&cons.lock);
  }
  releasesleep(&cons.reader);
  return r;
}

static int
consolewrite(int user,uint64 src,int n)
{
  int i=0;
  while(i<n){
    int m=n-i>BURST ? BURST : n-i;
    struct request h={.op=TX,.n=m};
    if(rpc(LINE,&h,src+i,m,0,user)!=m)
      break;
    i+=m;
  }
  return i;
}

void
consoleinit(void)
{
  initlock(&cons.lock, "cons");

  initsleeplock(&cons.reader,"rx");
  uartinit();

  // connect read and write system calls
  // to consoleread and consolewrite.
  devsw[CONSOLE].read = consoleread;
  devsw[CONSOLE].write = consolewrite;
}
