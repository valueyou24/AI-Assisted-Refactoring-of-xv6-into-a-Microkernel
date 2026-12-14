"""Deterministic one-group ext2 fixture for hosts without e2fsprogs."""
import struct

def ext2(hello):
    data=bytearray(4096*1024)
    def put(pos,fmt,*values):
        struct.pack_into("<"+fmt,data,pos,*values)
    # Block 0 reserved, 1 SB, 2 GDT, 3/4 bitmaps, 5..68 inode table.
    # 69 root, 70/71 hello.c aliases, hostbig.bin is sparse.
    first=72
    put(1024,"11I",512,4096,0,4096-first,512-13,1,0,0,8192,8192,512)
    put(1024+54,"4H",65535,0xef53,1,1)
    put(1024+76,"I",1)
    put(1024+84,"IH",11,128)
    put(1024+96,"I",2)
    put(2048,"IIIHHH",3,4,5,4096-first,512-13,1)
    for base,used,limit in [(3072,first-1,4095),(4096,13,512)]:
        for i in range(8192):
            if i<used or i>=limit:
                data[base+i//8]|=1<<(i%8)
    def inode(i,mode,size,blocks,links,refs):
        addr=5*1024+(i-1)*128
        put(addr,"HHI",mode,0,size)
        put(addr+26,"HI",links,blocks*2)
        put(addr+40,"I"*len(refs),*refs)
    inode(2,0o40755,1024,1,2,[69])
    pos=0
    for i,name in [(2,b"."),(2,b".."),(11,b"hello.c"),(12,b"verylongfilename.txt"),(13,b"hostbig.bin")]:
        length=(11+len(name))&~3 if i!=13 else 1024-pos
        put(69*1024+pos,"IHBB%ds"%len(name),i,length,len(name),2 if i==2 else 1,name)
        pos+=length
    assert len(hello)<=1024
    for i in (11,12):
        block=59+i
        inode(i,0o100644,len(hello),1,1,[block])
        data[block*1024:block*1024+len(hello)]=hello
    inode(13,0o100644,1048576,0,1,[])
    return data
