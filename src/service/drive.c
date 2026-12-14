#include "types.h"
#include "param.h"
#include "fs.h"
#include "virtio.h"
#include "port.h"

static struct packet msg TRANSIENT;

// The addresses here are object indices. Only the kernel can pin DMA targets.
static int
issue(struct request *h)
{
  static const uint first[] = {0, 0, FSSIZE, FAT32START};
  static const uint size[] = {0, FSSIZE, EXT2SIZE, FAT_BLOCKS};
  if(h->arg > FAT32DEV || h->off >= size[h->arg])
    return -1;
  int out = h->op == SECTOR_OUT;
  struct virtio_blk_req req = {
    .type = out ? VIRTIO_BLK_T_OUT : VIRTIO_BLK_T_IN,
    .sector = (first[h->arg] + h->off) * (BSIZE / 512)
  };
  struct virtq_desc chain[] = {
    {0, sizeof(req), VRING_DESC_F_NEXT, 1},
    {1, BSIZE, VRING_DESC_F_NEXT | (out ? 0 : VRING_DESC_F_WRITE), 2},
    {2, 1, VRING_DESC_F_WRITE, 0}
  };
  for(int attempt=0; attempt<2; attempt++){
    int status = submit(&req, chain, msg.bytes);
    if(status == 0)
      return out ? 0 : BSIZE;
    if(status != 1) // only retry VIRTIO_BLK_S_IOERR
      break;
  }
  return -1;
}

void
service_main(void)
{
  for(;;){
    serve(&msg, 0, 0);
    exercise(msg.h.op);
    if(msg.h.op==PROBE){
      // A probe grants no sector. Even a syntactically valid request must fail.
      struct request invalid={.op=SECTOR_IN,.arg=ROOTDEV,.off=1};
      msg.h.result=issue(&invalid)==-1 ? 0 : -1;
    } else {
      msg.h.result=issue(&msg.h);
    }
  }
}
