#ifndef DEEP_PORT_H
#define DEEP_PORT_H
// Wire ABI. No pointer in a request can be dereferenced by the recipient.
enum { VOLUME=1, DRIVE, LINE, NPORT };
enum command {
  BOOT=1, OPEN, DROP, READ, WRITE, STAT, MKDIR, NODE, LINK, UNLINK, CD,
  MOUNT, UMOUNT, SECTOR_IN, SECTOR_OUT, TX, RX, PROBE, FAULT, HANG, DISCARD
};
#define BURST 4096
#define CHANGE_MAX 160
#define FAT_BLOCKS 65536
struct request {
  uint op, token, cwd, off, n, arg, aux;
  int result;
  char path[128], other[128];
};
struct packet {
  struct request h;
  char bytes[BURST];
};
struct change {
  uint dev, block;
  char data[1024];
};
struct counters {
  uint calls, resets, cancelled, committed;
  int pid;
};
#ifdef SERVICE
#define TRANSIENT __attribute__((section(".scratch")))
int serve(struct packet *, struct change *, int);
int fetchblock(int, int, void *);
int emit(void *, int);
int submit(void *, void *, void *);
int report(char *);
static inline void
exercise(uint op)
{
  if(op == FAULT)
    __builtin_trap();
  if(op == HANG)
    for(;;) asm volatile("" ::: "memory");
}
#else
struct proc;
int rpc(int, struct request *, uint64, int, int, int);
int vopen(char *, int, int *);
void vdrop(uint);
void cwdput(uint);
void cwdget(uint);
void portinit(void);
void launch(struct proc *, int);
void restart(struct proc *);
void watch(struct proc *);
int allowed(int, int);
int transfer(uint64, uint64, uint64, const struct request *);
#endif
#endif
