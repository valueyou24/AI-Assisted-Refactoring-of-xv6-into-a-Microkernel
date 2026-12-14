#include "types.h"
#include "riscv.h"
#include "defs.h"
#include "param.h"
#include "stat.h"
#include "spinlock.h"
#include "port.h"
#include "fs.h"
#include "sleeplock.h"
#include "file.h"
#include "fcntl.h"

// Path operations adapted from HandsoMeOS sysfile.c
// Create the path new as a link to the same inode as old.
static int
make_link(char *old, char *new)
{
  char name[DIRSIZ];
  struct inode *dp, *ip;
  int r;


  begin_op();
  if((ip = namei(old)) == 0){
    end_op();
    return -1;
  }

  if((dp = nameiparent(new, name)) == 0){
    iput(ip);
    end_op();
    return -1;
  }
  r = vfs_link(ip, dp, name);
  iput(dp);
  iput(ip);

  end_op();
  return r;
}

// Is the directory dp empty except for "." and ".." ?
static int
isdirempty(struct inode *dp)
{
  int off;
  struct dirent de;

  for(off=2*sizeof(de); off<dp->size; off+=sizeof(de)){
    if(readi(dp, 0, (uint64)&de, off, sizeof(de)) != sizeof(de))
      panic("isdirempty: readi");
    if(de.inum != 0)
      return 0;
  }
  return 1;
}

static int
remove_path(char *path)
{
  struct inode *ip, *dp;
  struct dirent de;
  char name[DIRSIZ];
  uint off;


  begin_op();
  if((dp = nameiparent(path, name)) == 0){
    end_op();
    return -1;
  }

  ilock(dp);

  // Cannot unlink "." or "..".
  if(namecmp(name, ".") == 0 || namecmp(name, "..") == 0)
    goto bad;

  if(dp->fstype != FS_XV6){
    if(vfs_unlink(dp, name) < 0)
      goto bad;
    iunlockput(dp);
    end_op();
    return 0;
  }

  if((ip = dirlookup(dp, name, &off)) == 0)
    goto bad;
  ilock(ip);

  if(vfs_mountpoint(ip) != 0){
    // Cannot unlink a directory that is used as a mount point.
    iunlockput(ip);
    goto bad;
  }

  if(ip->nlink < 1)
    panic("unlink: nlink < 1");
  if(ip->type == T_DIR && !isdirempty(ip)){
    iunlockput(ip);
    goto bad;
  }

  memset(&de, 0, sizeof(de));
  if(writei(dp, 0, (uint64)&de, off, sizeof(de)) != sizeof(de))
    panic("unlink: writei");
  if(ip->type == T_DIR){
    dp->nlink--;
    iupdate(dp);
  }
  iunlockput(dp);

  ip->nlink--;
  iupdate(ip);
  iunlockput(ip);

  end_op();

  return 0;

bad:
  iunlockput(dp);
  end_op();
  return -1;
}

static struct inode*
create(char *path, short type, short major, short minor)
{
  struct inode *ip, *dp;
  char name[DIRSIZ];

  if((dp = nameiparent(path, name)) == 0)
    return 0;

  ilock(dp);

  if((ip = vfs_lookup(dp, name)) != 0){
    iunlockput(dp);
    ilock(ip);
    if(type == T_FILE && (ip->type == T_FILE || ip->type == T_DEVICE))
      return ip;
    iunlockput(ip);
    return 0;
  }

  if(dp->fstype != FS_XV6){
    ip = vfs_create(dp, name, type, major, minor);
    iunlockput(dp);
    if(ip)
      ilock(ip);
    return ip;
  }

  if((ip = ialloc(dp->dev, type)) == 0){
    iunlockput(dp);
    return 0;
  }

  ilock(ip);
  ip->major = major;
  ip->minor = minor;
  ip->nlink = 1;
  iupdate(ip);

  if(type == T_DIR){  // Create . and .. entries.
    // No ip->nlink++ for ".": avoid cyclic ref count.
    if(dirlink(ip, ".", ip->inum) < 0 || dirlink(ip, "..", dp->inum) < 0)
      goto fail;
  }

  if(dirlink(dp, name, ip->inum) < 0)
    goto fail;

  if(type == T_DIR){
    // now that success is guaranteed:
    dp->nlink++;  // for ".."
    iupdate(dp);
  }

  iunlockput(dp);

  return ip;

 fail:
  // something went wrong. de-allocate ip.
  ip->nlink = 0;
  iupdate(ip);
  iunlockput(ip);
  iunlockput(dp);
  return 0;
}

extern struct change staged[];
extern int count;
static struct packet msg TRANSIENT;
struct inode *volume_cwd;
static struct inode *root;
// Open file descriptions, chdir pins and concurrent exec loads.
static struct inode *pins[NFILE+2*NPROC+2];

static int
pin(struct inode *ip)
{
  for(int i=1;i<NELEM(pins);i++)
    if(!pins[i]){
      pins[i]=ip;
      return i;
    }
  iput(ip);
  return -1;
}

static int
operate(struct request *h)
{
  struct inode *ip=h->token<NELEM(pins) ? pins[h->token] : 0;
  int mode=h->arg;
  switch(h->op){
  case CD:
  case OPEN:
    if(h->op==OPEN && (mode&O_CREATE)){
      if(!(ip=create(h->path,T_FILE,0,0)))
        return -1;
    } else {
      if(!(ip=namei(h->path)))
        return -1;
      ilock(ip);
    }
    if((ip->type==T_DIR && mode!=O_RDONLY) ||
       (h->op==CD && ip->type!=T_DIR) ||
       (ip->type==T_DEVICE && (ip->major<0 || ip->major>=NDEV))){
      iunlockput(ip);
      return -1;
    }
    if((mode&O_TRUNC) && ip->type==T_FILE)
      vfs_itrunc(ip);
    h->aux=ip->type==T_DEVICE ? ip->major+1 : 0;
    iunlock(ip);
    return pin(ip);
  case MKDIR:
  case NODE:
    ip=create(h->path,h->op==NODE ? T_DEVICE : T_DIR,h->arg,h->aux);
    if(!ip)
      return -1;
    iunlockput(ip);
    return 0;
  case DROP:
    if(!ip)
      return -1;
    pins[h->token]=0;
    iput(ip);
    return 0;
  case DISCARD:
    // Exercise rollback after a complete user-level transaction.
    if(!(ip=create(".rollback",T_FILE,0,0)))
      return -1;
    iunlockput(ip);
    return 0;
  }
  if(!ip || h->n>BURST)
    return -1;
  int r=-1;
  ilock(ip);
  if(h->op==READ)
    r=vfs_readi(ip,0,(uint64)msg.bytes,h->off,h->n);
  if(h->op==WRITE)
    r=vfs_writei(ip,0,(uint64)msg.bytes,h->off,h->n);
  if(h->op==STAT){
    memset(msg.bytes,0,sizeof(struct stat));
    vfs_stati(ip,(struct stat *)msg.bytes);
    r=sizeof(struct stat);
  }
  iunlock(ip);
  return r;
}

static int
dispatch(struct request *h)
{
  exercise(h->op);
  if(h->op==BOOT){
    iinit();
    vfsinit();
    fsinit(ROOTDEV);
    root=namei("/");
    return root ? 0 : -1;
  }
  volume_cwd=h->cwd && h->cwd<NELEM(pins) ? pins[h->cwd] : root;
  if(!volume_cwd)
    return -1;
  switch(h->op){
  case PROBE: return 0;
  case MOUNT: return vfs_mount(h->path,h->other,h->aux);
  case UMOUNT: return vfs_umount(h->path);
  case UNLINK: return remove_path(h->path);
  case LINK: return make_link(h->path,h->other);
  }
  begin_op();
  int result=operate(h);
  end_op();
  if(h->op==DISCARD && count>0)
    __builtin_trap();
  return result;
}

void
service_main(void)
{
  binit();
  count=0;
  for(;;){
    serve(&msg,staged,count);
    count=0;
    msg.h.result=dispatch(&msg.h);
  }
}
