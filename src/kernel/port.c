#include "types.h"
#include "param.h"
#include "memlayout.h"
#include "riscv.h"
#include "spinlock.h"
#include "sleeplock.h"
#include "proc.h"
#include "defs.h"
#include "elf.h"
#include "syscall.h"
#include "port.h"

extern char volume_elf[], drive_elf[], line_elf[];
static char *images[]={0,volume_elf,drive_elf,line_elf};
static char *names[]={0,"volume","drive","line"};
enum phase { IDLE, QUEUED, BUSY, DONE };

struct port {
  uint next, serving;         // ticket held by client through copyout
  struct spinlock lock;       // protects phase and handoff
  enum phase phase;
  struct packet mail;
  uint in, out, since;
  struct counters stats;
  uint64 base, size;
  uint64 saved[4096];
};
static struct port ports[NPORT];
static struct change changes[CHANGE_MAX];

void
portinit(void)
{
  for(int i=1;i<NPORT;i++){
    initlock(&ports[i].lock,names[i]);

  }
}

// All service pages are pinned for their lifetime. Copy read-only text
// through the kernel mapping, never by temporarily granting user write.
static char *
direct(struct proc *p,uint64 va)
{
  uint64 pa=walkaddr(p->pagetable,va);
  if(!pa)
    panic("service mapping");
#ifdef ARCH_LOONGARCH
  pa|=DMWIN_MASK;
#endif
  return (char *)pa;
}

static void
snapshot(struct proc *p, int restore)
{
  struct port *s=&ports[p->role];
  for(uint i=0;i<s->size;i+=PGSIZE){
    uint64 *page=(uint64 *)direct(p,s->base+i);
    uint64 *save=&s->saved[i/8];
    uint n=s->size-i;
    if(n>PGSIZE) n=PGSIZE;
    for(uint j=0;j<n/8;j++){
      if(restore) page[j]=save[j];
      else save[j]=page[j];
    }
  }
}

static void
enter(struct proc *p)
{
  struct elfhdr *elf=(void *)images[p->role];
  memset(p->trapframe,0,sizeof(*p->trapframe));
#ifdef ARCH_LOONGARCH
  p->trapframe->era=elf->entry;
#else
  p->trapframe->epc=elf->entry;
#endif
  p->trapframe->sp=p->sz;
}

void
launch(struct proc *p,int role)
{
  struct port *s=&ports[role];
  char *image=images[role];
  struct elfhdr *elf=(void *)image;
  p->role=role;
  s->stats.pid=p->pid;
  safestrcpy(p->name,names[role],sizeof(p->name));
  if(elf->magic!=ELF_MAGIC) panic("service ELF");
  for(int i=0;i<elf->phnum;i++){
    struct proghdr *ph=(void *)(image+elf->phoff+i*sizeof(*ph));
    if(ph->type!=ELF_PROG_LOAD) continue;
    int data=ph->flags&ELF_PROG_FLAG_WRITE;
    if(ph->vaddr%PGSIZE || ph->filesz>ph->memsz ||
       (data && (ph->flags&ELF_PROG_FLAG_EXEC)))
      panic("service segment");
    p->sz=uvmalloc(p->pagetable,p->sz,ph->vaddr+ph->memsz,data ? PTE_W : PTE_X);
    if(!p->sz) panic("service memory");
    for(uint j=0;j<ph->filesz;j+=PGSIZE){
      uint n=ph->filesz-j;
      memmove(direct(p,ph->vaddr+j),image+ph->off+j,n>PGSIZE ? PGSIZE : n);
    }
    if(data){
      s->base=ph->vaddr;
      s->size=ph->filesz;
      if(s->size>sizeof(s->saved) || s->size%8)
        panic("checkpoint size");
    }
  }
  p->sz=uvmalloc(p->pagetable,p->sz,PGROUNDUP(p->sz)+8*PGSIZE,PTE_W);
  if(!p->sz) panic("service stack");
#ifdef ARCH_LOONGARCH
  for(uint64 a=s->base;a<p->sz;a+=PGSIZE)
    *walk(p->pagetable,a,0)|=PTE_NX;
#endif
  snapshot(p,0);
  enter(p);
  printf("[port] %s pid=%d state=%d bytes\n",p->name,p->pid,(int)s->size);
}

int
allowed(int role,int n)
{
  if(!role) return n<SYS_serve || n==SYS_inspect;
  return n==SYS_serve || n==SYS_report ||
         (role==VOLUME && n==SYS_fetchblock) ||
         (role==DRIVE && n==SYS_submit) ||
         (role==LINE && n==SYS_emit);
}

// Statically acyclic: ordinary processes -> volume/line, volume -> drive.
// The wire header is immutable except for result and aux.
int
rpc(int role,struct request *h,uint64 addr,int in,int out,int user)
{
  struct port *s=&ports[role];
  if((uint)in>BURST || (uint)out>BURST || h->n>BURST)
    return -1;
  acquire(&s->lock);
  uint ticket=s->next++;
  while(ticket!=s->serving)
    sleep(&s->serving,&s->lock);
  release(&s->lock);
  int r=-1;
  if(in && either_copyin(s->mail.bytes,user,addr,in)<0){
    goto leave;
  }
  acquire(&s->lock);
  s->mail.h=*h;
  s->in=in;
  s->out=out;
  s->stats.calls++;
  s->phase=QUEUED;
  wakeup(s);
  while(s->phase!=DONE)
    sleep(&s->mail,&s->lock);
  r=s->mail.h.result;
  h->aux=s->mail.h.aux;
  s->phase=IDLE;
  release(&s->lock);
  if(out && r>0 && (r>out || either_copyout(user,addr,s->mail.bytes,r)<0))
    r=-1;
leave:
  acquire(&s->lock);
  if(++s->serving!=s->next)
    wakeup(&s->serving);
  release(&s->lock);
  return r;
}

static int
drive(uint dev,uint block,uint64 addr,int write)
{
  struct request h={.op=write ? SECTOR_OUT : SECTOR_IN,.arg=dev,.off=block,.n=1024};
  return rpc(DRIVE,&h,addr,write ? 1024 : 0,write ? 0 : 1024,!write);
}

// Validate the complete vector before the first side effect. A user trap
// cannot interrupt the flush, which only runs in the reply system call.
static int
flush(struct proc *p,uint64 address,int n)
{
  if(!n) return 0;
  if(p->role!=VOLUME || (uint)n>CHANGE_MAX ||
     copyin(p->pagetable,(char *)changes,address,n*sizeof(*changes))<0)
    return -1;
  static const uint limits[]={0,FSSIZE,EXT2SIZE,FAT_BLOCKS};
  for(int i=0;i<n;i++)
    if(changes[i].dev>=NELEM(limits) || changes[i].block>=limits[changes[i].dev])
      return -1;
  for(int i=0;i<n;i++){
    struct change *c=&changes[i];
    if(drive(c->dev,c->block,(uint64)c->data,1)!=0)
      return -1;
  }
  return 0;
}

static void
finish(struct port *s,int result)
{
  s->mail.h.result=result;
  s->phase=DONE;
  wakeup(&s->mail);
}

void
restart(struct proc *p)
{
  struct port *s=&ports[p->role];
  // Scratch includes the LRU cache and pending writes. Zero it and rebuild
  // cache links in service_main; only the last acknowledged state survives.
  uint64 begin=s->base+s->size;
  for(uint64 va=PGROUNDDOWN(begin);va<p->sz;va+=PGSIZE){
    uint off=va<begin ? begin-va : 0;
    memset(direct(p,va)+off,0,PGSIZE-off);
  }
  snapshot(p,1);
  enter(p);
  acquire(&p->lock);
  p->killed=0;
  release(&p->lock);
  acquire(&s->lock);
  s->stats.resets++;
  if(s->phase==BUSY){
    s->stats.cancelled++;
    finish(s,-1);
  }
  release(&s->lock);
  printf("[port] restored %s pid=%d\n",p->name,p->pid);
}

void
watch(struct proc *p)
{
  struct port *s=&ports[p->role];
  if(s->phase==BUSY && ticks-s->since>12)
    restart(p);
}

uint64
sys_serve(void)
{
  struct proc *p=myproc();
  struct port *s=&ports[p->role];
  uint64 addr,vec;
  int n;
  argaddr(0,&addr);
  argaddr(1,&vec);
  argint(2,&n);
  acquire(&s->lock);
  if(s->phase==BUSY){
    release(&s->lock);
    struct request reply;
    if(copyin(p->pagetable,(char *)&reply,addr,sizeof(reply))<0)
      goto failed;
    if(s->out && reply.result>0 &&
       (reply.result>s->out || copyin(p->pagetable,s->mail.bytes,addr+sizeof(reply),reply.result)<0))
      goto failed;
    if(flush(p,vec,n)<0)
      goto failed;
    snapshot(p,0);
    acquire(&s->lock);
    s->stats.committed+=n;
    s->mail.h.aux=reply.aux;
    finish(s,reply.result);
  }
  while(s->phase!=QUEUED)
    sleep(s,&s->lock);
  s->phase=BUSY;
  s->since=ticks;
  release(&s->lock);
  if(copyout(p->pagetable,addr,(char *)&s->mail,sizeof(struct request)+s->in)==0)
    return 0;
failed:
  setkilled(p);
  return -1;
}

uint64
sys_fetchblock(void)
{
  int dev,block;
  uint64 dst;
  argint(0,&dev);
  argint(1,&block);
  argaddr(2,&dst);
  int r=drive(dev,block,dst,0);
  ports[VOLUME].since=ticks;
  return r;
}

uint64
sys_submit(void)
{
  uint64 req,desc,data;
  argaddr(0,&req);
  argaddr(1,&desc);
  argaddr(2,&data);
  struct port *s=&ports[DRIVE];
  if(s->phase!=BUSY)
    return -1;
  return transfer(req,desc,data,&s->mail.h);
}

uint64
sys_emit(void)
{
  uint64 addr;
  int n;
  char buf[64];
  argaddr(0,&addr);
  argint(1,&n);
  if((uint)n>BURST) return -1;
  for(int i=0;i<n;i+=sizeof(buf)){
    int m=n-i>sizeof(buf) ? sizeof(buf) : n-i;
    if(copyin(myproc()->pagetable,buf,addr+i,m)<0) return -1;
    uartwrite(buf,m);
  }
  ports[LINE].since=ticks;
  return n;
}

uint64
sys_report(void)
{
  char text[80];
  if(argstr(0,text,sizeof(text))<0) return -1;
  printf("%s",text);
  return 0;
}

uint64
sys_inspect(void)
{
  int role,op;
  uint64 addr;
  argint(0,&role);
  argint(1,&op);
  argaddr(2,&addr);
  if(role<=0 || role>=NPORT) return -1;
  struct port *s=&ports[role];
  if(op==0){
    acquire(&s->lock);
    struct counters stats=s->stats;
    release(&s->lock);
    return copyout(myproc()->pagetable,addr,(char *)&stats,sizeof(stats));
  }
#ifdef DEEP_NO_INJECT
  if(op!=PROBE) return -1;
#endif
  if(op!=PROBE && op!=FAULT && op!=HANG && !(role==VOLUME && op==DISCARD))
    return -1;
  struct request h={.op=op};
  return rpc(role,&h,0,0,0,0);
}
