#include "kernel/types.h"
#include "kernel/stat.h"
#include "kernel/fcntl.h"
#include "kernel/port.h"
#include "user/user.h"

int inspect(int,int,struct counters *);
int serve(void *,void *,int);
static void
check(int ok,char *what)
{
  if(!ok){
    printf("DEEPCHECK FAIL %s\n",what);
    exit(1);
  }
}
static void
show(void)
{
  char *names[]={"","volume","drive","line"};
  for(int i=1;i<NPORT;i++){
    struct counters c;
    check(inspect(i,0,&c)==0,"stats");
    printf("%s pid=%d calls=%d resets=%d cancelled=%d blocks=%d\n",
        names[i],c.pid,c.calls,c.resets,c.cancelled,c.committed);
  }
}
int
main(int argc,char **argv)
{
  show();
  if(argc==1) exit(0);
  check(serve(0,0,0)==-1,"untrusted receive");
  check(open("keep.deep",O_RDONLY)==-1,"keep.deep already exists");
  int fd=open("keep.deep",O_CREATE|O_RDWR|O_TRUNC);
  check(fd>=0 && write(fd,"AB",2)==2,"seed");
  int rd=open("keep.deep",O_RDONLY);
  char bytes[4];
  check(rd>=0 && read(rd,bytes,1)==1 && bytes[0]=='A',"offset");
  check(open(".rollback",O_RDONLY)==-1,"fixture already exists");
  for(int role=1;role<NPORT;role++){
    struct counters a,b;
    inspect(role,0,&a);
    int op=role==VOLUME ? DISCARD : FAULT;
    check(inspect(role,op,0)==-1,"fault response");
    check(inspect(role,PROBE,0)==0,"probe");
    inspect(role,0,&b);
    check(b.resets==a.resets+1 && b.cancelled==a.cancelled+1,"restart count");
    check(write(fd,"C",1)==1,"open writer");
    printf("role %d recovered, same fd writable\n",role);
  }
  check(open(".rollback",O_RDONLY)==-1,"discard uncommitted inode");
  check(read(rd,bytes,4)==4 && memcmp(bytes,"BCCC",4)==0,"shared state");
  close(rd);
  close(fd);
  unlink("keep.deep");
  check(inspect(DRIVE,HANG,0)==-1 && inspect(DRIVE,PROBE,0)==0,"timeout");
  show();
  printf("DEEPCHECK PASS rollback + offset + 3 faults + timeout\n");
  exit(0);
}
