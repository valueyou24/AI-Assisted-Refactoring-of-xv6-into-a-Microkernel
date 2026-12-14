//
// driver for qemu's virtio disk device.
// uses qemu's mmio interface to virtio.
//
// qemu ... -drive file=fs.img,if=none,format=raw,id=x0 -device virtio-blk-device,drive=x0,bus=virtio-mmio-bus.0
//

#include "types.h"
#include "riscv.h"
#include "defs.h"
#include "param.h"
#include "memlayout.h"
#include "spinlock.h"
#include "sleeplock.h"
#include "fs.h"
#include "proc.h"
#include "port.h"
#include "virtio.h"

#ifdef ARCH_LOONGARCH
void virtio_pci_init(void);
uint8 virtio_pci_get_status(void);
void virtio_pci_set_status(uint8);
uint64 virtio_pci_get_features(void);
void virtio_pci_set_features(uint64);
void virtio_pci_select_queue(uint16);
uint16 virtio_pci_queue_max(void);
uint16 virtio_pci_queue_ready(void);
void virtio_pci_set_queue_num(uint16);
void virtio_pci_set_queue_desc(uint64);
void virtio_pci_set_queue_avail(uint64);
void virtio_pci_set_queue_used(uint64);
void virtio_pci_set_queue_ready(uint16);
void virtio_pci_notify(uint16);
void virtio_pci_intr_ack(void);
#else
// the address of virtio mmio register r.
#define R(r) ((volatile uint32 *)(VIRTIO0 + (r)))
#endif

static uint64
virtio_dma_addr(void *addr)
{
#ifdef ARCH_LOONGARCH
  return ((uint64)addr) & ~DMWIN_MASK;
#else
  return (uint64)addr;
#endif
}

static uint8
virtio_get_status(void)
{
#ifdef ARCH_LOONGARCH
  return virtio_pci_get_status();
#else
  return *R(VIRTIO_MMIO_STATUS);
#endif
}

static void
virtio_set_status(uint8 status)
{
#ifdef ARCH_LOONGARCH
  virtio_pci_set_status(status);
#else
  *R(VIRTIO_MMIO_STATUS) = status;
#endif
}

static uint64
virtio_get_features(void)
{
#ifdef ARCH_LOONGARCH
  return virtio_pci_get_features();
#else
  return *R(VIRTIO_MMIO_DEVICE_FEATURES);
#endif
}

static void
virtio_set_features(uint64 features)
{
#ifdef ARCH_LOONGARCH
  virtio_pci_set_features(features);
#else
  *R(VIRTIO_MMIO_DRIVER_FEATURES) = features;
#endif
}

static void
virtio_select_queue(uint16 queue)
{
#ifdef ARCH_LOONGARCH
  virtio_pci_select_queue(queue);
#else
  *R(VIRTIO_MMIO_QUEUE_SEL) = queue;
#endif
}

static uint16
virtio_queue_max(void)
{
#ifdef ARCH_LOONGARCH
  return virtio_pci_queue_max();
#else
  return *R(VIRTIO_MMIO_QUEUE_NUM_MAX);
#endif
}

static uint16
virtio_queue_ready(void)
{
#ifdef ARCH_LOONGARCH
  return virtio_pci_queue_ready();
#else
  return *R(VIRTIO_MMIO_QUEUE_READY);
#endif
}

static void
virtio_setup_queue(uint16 queue, uint16 num, void *desc, void *avail, void *used)
{
#ifdef ARCH_LOONGARCH
  virtio_pci_select_queue(queue);
  virtio_pci_set_queue_num(num);
  virtio_pci_set_queue_desc(virtio_dma_addr(desc));
  virtio_pci_set_queue_avail(virtio_dma_addr(avail));
  virtio_pci_set_queue_used(virtio_dma_addr(used));
#else
  *R(VIRTIO_MMIO_QUEUE_NUM) = num;
  *R(VIRTIO_MMIO_QUEUE_DESC_LOW) = virtio_dma_addr(desc);
  *R(VIRTIO_MMIO_QUEUE_DESC_HIGH) = virtio_dma_addr(desc) >> 32;
  *R(VIRTIO_MMIO_DRIVER_DESC_LOW) = virtio_dma_addr(avail);
  *R(VIRTIO_MMIO_DRIVER_DESC_HIGH) = virtio_dma_addr(avail) >> 32;
  *R(VIRTIO_MMIO_DEVICE_DESC_LOW) = virtio_dma_addr(used);
  *R(VIRTIO_MMIO_DEVICE_DESC_HIGH) = virtio_dma_addr(used) >> 32;
#endif
}

static void
virtio_set_queue_ready(uint16 ready)
{
#ifdef ARCH_LOONGARCH
  virtio_pci_set_queue_ready(ready);
#else
  *R(VIRTIO_MMIO_QUEUE_READY) = ready;
#endif
}

static void
virtio_notify(uint16 queue)
{
#ifdef ARCH_LOONGARCH
  virtio_pci_notify(queue);
#else
  (void)queue;
  *R(VIRTIO_MMIO_QUEUE_NOTIFY) = 0;
#endif
}

static void
virtio_intr_ack(void)
{
#ifdef ARCH_LOONGARCH
  virtio_pci_intr_ack();
#else
  *R(VIRTIO_MMIO_INTERRUPT_ACK) = *R(VIRTIO_MMIO_INTERRUPT_STATUS) & 0x3;
#endif
}

static struct disk {
  // a set (not a ring) of DMA descriptors, with which the
  // driver tells the device where to read and write individual
  // disk operations. there are NUM descriptors.
  // most commands consist of a "chain" (a linked list) of a couple of
  // these descriptors.
  struct virtq_desc *desc;

  // a ring in which the driver writes descriptor numbers
  // that the driver would like the device to process.  it only
  // includes the head descriptor of each chain. the ring has
  // NUM elements.
  struct virtq_avail *avail;

  // a ring in which the device writes descriptor numbers that
  // the device has finished processing (just the head of each chain).
  // there are NUM used ring entries.
  struct virtq_used *used;

  // Exactly one request is in flight. User mode never sees these addresses.
  struct virtio_blk_req req;
  uchar payload[BSIZE];
  volatile uchar status;
  uint16 used_idx;
  struct spinlock vdisk_lock;
} disk;

void
virtio_disk_init(void)
{
  uint32 status = 0;

  initlock(&disk.vdisk_lock, "virtio_disk");

#ifdef ARCH_LOONGARCH
  virtio_pci_init();
#else
  if(*R(VIRTIO_MMIO_MAGIC_VALUE) != 0x74726976 ||
     *R(VIRTIO_MMIO_VERSION) != 2 ||
     *R(VIRTIO_MMIO_DEVICE_ID) != 2 ||
     *R(VIRTIO_MMIO_VENDOR_ID) != 0x554d4551){
    panic("could not find virtio disk");
  }
#endif

  // reset device
  virtio_set_status(status);
#ifdef ARCH_LOONGARCH
  while(virtio_get_status() != 0)
    ;
#endif

  // set ACKNOWLEDGE status bit
  status |= VIRTIO_CONFIG_S_ACKNOWLEDGE;
  virtio_set_status(status);

  // set DRIVER status bit
  status |= VIRTIO_CONFIG_S_DRIVER;
  virtio_set_status(status);

  // negotiate features
  uint64 features = virtio_get_features();
  features &= ~(1 << VIRTIO_BLK_F_RO);
  features &= ~(1 << VIRTIO_BLK_F_SCSI);
  features &= ~(1 << VIRTIO_BLK_F_CONFIG_WCE);
  features &= ~(1 << VIRTIO_BLK_F_MQ);
  features &= ~(1 << VIRTIO_F_ANY_LAYOUT);
  features &= ~(1 << VIRTIO_RING_F_EVENT_IDX);
  features &= ~(1 << VIRTIO_RING_F_INDIRECT_DESC);
#ifdef ARCH_LOONGARCH
  features &= (1ULL << VIRTIO_F_VERSION_1);
#endif
  virtio_set_features(features);

  // tell device that feature negotiation is complete.
  status |= VIRTIO_CONFIG_S_FEATURES_OK;
  virtio_set_status(status);

  // re-read status to ensure FEATURES_OK is set.
  status = virtio_get_status();
  if(!(status & VIRTIO_CONFIG_S_FEATURES_OK))
    panic("virtio disk FEATURES_OK unset");

  // initialize queue 0.
  virtio_select_queue(0);

  // ensure queue 0 is not in use.
  if(virtio_queue_ready()){
#ifdef ARCH_LOONGARCH
    virtio_set_queue_ready(0);
#else
    panic("virtio disk should not be ready");
#endif
  }

  // check maximum queue size.
  uint32 max = virtio_queue_max();
  if(max == 0)
    panic("virtio disk has no queue 0");
  if(max < NUM)
    panic("virtio disk max queue too short");

  // allocate and zero queue memory.
  disk.desc = kalloc();
  disk.avail = kalloc();
  disk.used = kalloc();
  if(!disk.desc || !disk.avail || !disk.used)
    panic("virtio disk kalloc");
  memset(disk.desc, 0, PGSIZE);
  memset(disk.avail, 0, PGSIZE);
  memset(disk.used, 0, PGSIZE);

  // set queue size and addresses.
  virtio_setup_queue(0, NUM, disk.desc, disk.avail, disk.used);

  // queue is ready.
  virtio_set_queue_ready(0x1);

  // tell device we're completely ready.
  status |= VIRTIO_CONFIG_S_DRIVER_OK;
  virtio_set_status(status);

  // plic.c and trap.c arrange for interrupts from VIRTIO0_IRQ.
}

// Validate the service-built chain against the only permitted DMA windows.
// The device can write the bounce buffer and one status byte, never an
// address selected by a service. Queue ownership stays with the transport.
int
transfer(uint64 header,uint64 chain,uint64 payload,const struct request *h)
{
  struct virtq_desc d[3];
  pagetable_t pt=myproc()->pagetable;
  if(copyin(pt,(void *)&disk.req,header,sizeof(disk.req))<0 ||
     copyin(pt,(void *)d,chain,sizeof(d))<0)
    return -1;
  int out=disk.req.type==VIRTIO_BLK_T_OUT;
  if(disk.req.type>1 || disk.req.reserved || (disk.req.sector&1) ||
     disk.req.sector>=(FAT32START+FAT_BLOCKS)*2UL)
    return -1;
  // Bind DMA to the single grant represented by this in-flight RPC.
  // A service cannot upgrade a fetch to a write or change its destination.
  static const uint start[]={0,0,FSSIZE,FAT32START};
  static const uint blocks[]={0,FSSIZE,EXT2SIZE,FAT_BLOCKS};
  if(h->op!=(out ? SECTOR_OUT : SECTOR_IN) || h->arg>=NELEM(start) ||
     h->off>=blocks[h->arg] || disk.req.sector/2!=start[h->arg]+h->off)
    return -1;
  uint len[]={sizeof(disk.req),BSIZE,1};
  uint flags[]={VRING_DESC_F_NEXT,VRING_DESC_F_NEXT|(out ? 0 : VRING_DESC_F_WRITE),
                VRING_DESC_F_WRITE};
  void *windows[]={&disk.req,disk.payload,(void *)&disk.status};
  for(int i=0;i<3;i++){
    if(d[i].addr!=i || d[i].len!=len[i] || d[i].flags!=flags[i] ||
       d[i].next!=(i+1)%3)
      return -1;
    d[i].addr=virtio_dma_addr(windows[i]);
  }
  if(out && copyin(pt,(char *)disk.payload,payload,BSIZE)<0)
    return -1;
  acquire(&disk.vdisk_lock);
  memmove(disk.desc,d,sizeof(d));
  disk.status=0xff;
  disk.avail->ring[disk.avail->idx%NUM]=0;
  __sync_synchronize();
  disk.avail->idx++;
  __sync_synchronize();
  virtio_notify(0);
  while(disk.used_idx!=disk.avail->idx)
    sleep(&disk,&disk.vdisk_lock);
  release(&disk.vdisk_lock);
  if(!out && !disk.status && copyout(pt,payload,(char *)disk.payload,BSIZE)<0)
    return -1;
  return disk.status;
}

void
virtio_disk_intr(void)
{
  acquire(&disk.vdisk_lock);
  virtio_intr_ack();
  __sync_synchronize();
  if(disk.used && disk.used_idx!=disk.used->idx){
    __sync_synchronize();
    if(disk.used->ring[disk.used_idx%NUM].id!=0)
      disk.status=1;
    disk.used_idx++;
    wakeup(&disk);
  }
  release(&disk.vdisk_lock);
}

// Nonzero if the device has posted used-ring completions that the
// driver has not processed yet.  Used by trap code to retry after
// acknowledging the interrupt, because with legacy INTx signalling a
// completion that arrives mid-acknowledge can be swallowed by the
// interrupt-controller chain without raising a new interrupt.
int
virtio_disk_pending(void)
{
  __sync_synchronize();
  return disk.used && disk.used_idx != disk.used->idx;
}

// Backstop for lost completion interrupts (observed with LoongArch
// legacy INTx: the controller chain can swallow a completion that
// arrives while the previous one is being acknowledged, so no further
// interrupt is ever raised).  Called from the timer interrupt, which
// does not depend on that chain; drains pending completions unless
// the disk lock is busy somewhere else, in which case the next tick
// retries.
void
virtio_disk_watchdog(void)
{
  if(disk.vdisk_lock.locked)
    return;
  if(!virtio_disk_pending())
    return;
  virtio_disk_intr();
}
