#include "types.h"
#include "port.h"

static struct packet msg TRANSIENT;
static char line[128];
static uint len, pos, ready;

// RX with arg==0 polls buffered input. -2 asks the caller to wait for an IRQ.
static int
receive(int c, uint n)
{
  if(!ready && c){
    if(c == 21 || c == 8 || c == 127){
      while(len){
        len--;
        emit("\b \b",3);
        if(c != 21)
          break;
      }
    } else {
      line[len++] = c == '\r' ? '\n' : c;
      emit(&line[len-1],1);
      ready = line[len-1] == '\n' || c == 4 || len == sizeof(line);
    }
  }
  if(!ready)
    return -2;
  uint i=0;
  while(pos<len && i<n){
    if(line[pos] == 4){
      if(!i)
        pos++;
      break;
    }
    msg.bytes[i++] = line[pos++];
  }
  if(pos==len)
    pos=len=ready=0;
  return i;
}

void
service_main(void)
{
  for(;;){
    serve(&msg, 0, 0);
    exercise(msg.h.op);
    switch(msg.h.op){
    case TX: msg.h.result=emit(msg.bytes,msg.h.n); break;
    case RX: msg.h.result=receive(msg.h.arg,msg.h.n); break;
    default: msg.h.result=0;
    }
  }
}
