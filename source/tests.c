#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "link.h"
static unsigned checks;
#define CHECK(v) do{checks++;if(!(v)){printf("FAIL %d %s\n",__LINE__,#v);exit(1);}}while(0)
static Byte lastKey[9],lastMouse[5];
static unsigned keys,mice;
static void sink(void *ctx,const Byte *d,unsigned n){
    (void)ctx;
    if(n==9&&d[0]==1){keys++;memcpy(lastKey,d,9);}
    else if(n==5&&d[0]==2){mice++;memcpy(lastMouse,d,5);}
    else if(n!=3||d[0]!=3)abort();
}
static void feed(Link *l,Byte *f,unsigned n) {
    for(unsigned i=0;i<n;i+=4){
        U32 item=0,left=n-i,a=left<4?left:4;
        for(unsigned j=0;j<a;j++)item|=(U32)f[i+j]<<(j*8);
        fifo(l,left<=4?0x80000001u|((a%4)<<28):((left+3)/4),item,1,sink,NULL);
    }
}
static void send(Link *l,Byte cmd,const Byte *d,unsigned n){
    Byte f[280]; unsigned size=encode(f,0xa1,cmd,d,n);feed(l,f,size);
}
int main(void){
    Link x={0};Byte f[280],d[256]={2,1,0};
    unsigned size=encode(f,0xa2,0x3a,d,3);
    CHECK(size==23 && f[16]==0x3e && f[17]==0xc0);
    feed(&x,f,size);CHECK(x.echoes==1&&!x.active);
    const Byte key[]={2,0,4,0,0,0,0,0},pow[]={1,2,1},heart[]={5,2,1,1},ack[]={2,2,0,1};
    send(&x,1,key,8);CHECK(keys==0);
    send(&x,0x2f,pow,3);CHECK(x.sync==1&&x.wake&&x.active);
    send(&x,0x3b,ack,4);CHECK(x.awake&&!x.wake);
    send(&x,0x2f,heart,4);CHECK(x.heart==1&&!x.wake);
    send(&x,1,key,8);CHECK(keys==1&&lastKey[1]==2&&lastKey[3]==4);
    send(&x,1,(Byte[8]){0},8);CHECK(keys==2&&!lastKey[1]&&!lastKey[3]);
    size=encode(f,0xa1,1,key,8);
    f[13]^=4;feed(&x,f,size);CHECK(x.crcBad==1&&keys==2);
    f[13]^=4;f[23]^=1;feed(&x,f,size);CHECK(x.badTail==1&&keys==2);
    f[23]^=1;f[8]=0xf2;unsigned crc=crc16(f+8,13);f[21]=(Byte)(crc>>8);f[22]=(Byte)crc;
    feed(&x,f+5,size-5);CHECK(keys==2);
    feed(&x,f+4,size-4);CHECK(keys==3);
    Byte p[12]={3,40,0,80,0,1,0};
    send(&x,3,p,7);CHECK(!mice);
    p[1]=50;p[3]=70;p[6]=1;send(&x,3,p,7);CHECK(mice==1&&lastMouse[1]==1&&lastMouse[2]==5&&lastMouse[3]==251);
    p[0]=1;p[6]=0;send(&x,3,p,7);CHECK(mice==2&&lastMouse[1]==0);
    Byte two[]={3,10,0,160,0,19,80,0,160,0,2,0};
    send(&x,3,two,12);two[3]=two[8]=80;send(&x,3,two,12);CHECK(lastMouse[4]==255);
    two[5]=3;send(&x,3,two,12);CHECK(x.badInput==1);
    p[0]=0xf3;send(&x,3,p,7);CHECK(x.badInput==2);
    p[5]=5;send(&x,3,p,7);CHECK(x.badInput==3);
    lift(&x,sink,NULL);CHECK(!x.mask&&!x.active&&!lastMouse[1]&&!lastKey[3]);
    send(&x,0x2f,heart,4);CHECK(x.wake&&x.active);
    fifo(&x,0,0,1,sink,NULL);fifo(&x,0xd0000001u,0,1,sink,NULL);CHECK(x.faults==2);
    for(unsigned n=0;n<=255;n++){
        unsigned before=x.frames;send(&x,0x7e,d,n);CHECK(x.frames==before+1);
    }
    CHECK(rateHz(0x2601,768,~(15625u-768))==14745600);
    CHECK(rateHz(0x2601,1536,~(15625u-1536))==29491200);
    CHECK(rateHz(0x0201,768,0)==0);
    CHECK(!exactDiv(0,16));CHECK(!exactDiv(19200000,16));CHECK(!exactDiv(14745600,32));
    CHECK(exactDiv(29491200,16)==2);CHECK(exactDiv(29491200,32)==1);
    U32 seed=9933;
    for(unsigned i=0;i<200000;i++){
        seed=1664525u*seed+1013904223u;
        receive(&x,(Byte)(seed>>24),i,sink,NULL);
        if(!(i%20)){
            for(unsigned j=0;j<28;j++){seed=1664525u*seed+1013904223u;d[j]=(Byte)(seed>>24);}
            touch(&x,d,seed%29,sink,NULL);
        }
    }
    CHECK(x.pos<sizeof(x.data));printf("PASS %u checks, 200000 noise bytes, 10000 randomized touch inputs\n",checks);
    return 0;
}


