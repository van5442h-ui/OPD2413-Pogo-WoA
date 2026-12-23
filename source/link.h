/* OPD2413 host protocol. Independent C implementation. No I/O or allocation. */
#pragma once
#include <stdint.h>
typedef uint8_t Byte;
typedef uint32_t U32;
typedef struct {
    unsigned frames, sync, heart, key, pad, crcBad, badTail, echoes, badInput, faults;
    unsigned head, pos, need, active, wake, awake, last;
    Byte data[265];
    unsigned mask,started,lastPad,actions,consumer,media[2];
    Byte held[6],mapped[6],mods;
    int startX[5],startY[5],remX,remY,tap,peak;
    unsigned swipeMask,swipeStart,swipeDone,desktop;
    int swipeX,swipeY;
    struct { U32 three,tap3,four,leftSwipe,rightSwipe,notifyErrors,middleDown,middleUp; } gestures;
    struct {
        U32 media,fnDown,fnCombo,consumerDown,back,mic,lock,padSwitch;
        U32 motion,two,wheels,left,right,tap1,tap2;
    } events;
    int x[5],y[5], mode, prevx, prevy, scroll, click;
} Link;
typedef void (*Sink)(void *,const Byte *,unsigned);
static unsigned crc16(const Byte *b,unsigned n) {
    unsigned v=0xc596;
    while(n--) {
        v^=(unsigned)*b++<<8;
        for(unsigned i=0;i<8;i++)v=((v<<1)^((v&0x8000)?0x8005:0))&65535;
    }
    return v;
}
static unsigned encode(Byte *d,Byte src,Byte cmd,const Byte *p,unsigned n) {
    if(n>255)return 0;
    for(unsigned i=0;i<8;i++)d[i]=0x55;
    d[8]=0xf1; d[9]=src; d[10]=(Byte)(src==0xa1?0xa2:0xa1); d[11]=cmd; d[12]=(Byte)n;
    for(unsigned i=0;i<n;i++)d[13+i]=p[i];
    unsigned c=crc16(d+8,n+5);
    d[13+n]=(Byte)(c>>8); d[14+n]=(Byte)c; d[15+n]=0xfe;
    for(unsigned i=0;i<4;i++)d[16+n+i]=0xaa;
    return n+20;
}
static int clampMove(int a){return a>127?127:a< -127?-127:a;}
#include "input.h"
static void receive(Link *l,Byte v,unsigned now,Sink out,void *ctx) {
    Byte *b=l->data;
    if(!l->pos){
        if(v==0x55){if(l->head<8)l->head++;return;}
        if((v==0xf1||v==0xf2)&&l->head>=4){b[0]=v;l->pos=1;}
        l->head=0;return;
    }
    b[l->pos++]=v;
    if(l->pos==5)l->need=10u+b[4];
    if(l->pos<5||l->pos<l->need)return;
    l->pos=l->need=0;
    unsigned len=b[4],off=5+len;
    if(b[off+2]!=0xfe||b[off+3]!=0xaa||b[off+4]!=0xaa){l->badTail++;return;}
    if(crc16(b,off)!=((unsigned)b[off]*256u+b[off+1])){l->crcBad++;return;}
    if(b[1]==0xa2&&b[2]==0xa1){l->echoes++;return;}
    if(b[1]!=0xa1||b[2]!=0xa2)return;
    l->frames++;l->last=now;
    const Byte *d=b+5;
    if(b[3]==0x2f && len>=3 && d[1]==2 && (d[0]==1||d[0]==5)) {
        if(l->active&&d[0]==1)lift(l,out,ctx);if(!l->active||d[0]==1)l->wake=1;
        if(d[0]==1){l->sync++;l->awake=0;}else l->heart++;
        l->active=1;return;
    }
    if(!l->active)return;
    if(b[3]==0x3b && len>=4 && d[0]==2 && d[1]==2 && !d[2] && d[3]==1){l->awake=1;l->wake=0;}
    if(b[3]==1||b[3]==2)inputKeys(l,d,len,b[3]==2,out,ctx);
    else if(b[3]==3)touch(l,d,len,out,ctx);
}
/* A 32-bit FIFO entry with four packed bytes; RX_LAST reports the tail width. */
static void fifo(Link *l,U32 s,U32 value,unsigned now,Sink out,void *ctx){
    unsigned count=s&0x01ffffffu;
    unsigned valid=count==1 && (s>>31)?(s>>28)&7:0;
    if(!count||valid>4){l->faults++;l->head=l->pos=l->need=0;return;}
    for(unsigned i=0;i<(valid?valid:4);i++)receive(l,(Byte)(value>>(8*i)),now,out,ctx);
}
static U32 rateHz(U32 cfg,U32 m,U32 nn){
    unsigned parent=(cfg>>8)&7,div=cfg&31;
    uint64_t hz=parent==0?19200000:parent==1?600000000:parent==6?300000000:0;
    if(div)hz=hz*2/(div+1);
    if(cfg&0x3000){m&=65535;U32 n=((~nn)&65535)+m;hz=n?hz*m/n:0;}
    return (U32)hz;
}
static int exactDiv(U32 rate,U32 sample) {
    U32 goal=921600u*sample;
    if(!goal||!rate||rate%goal||rate/goal>4095)return 0;
    return (int)(rate/goal);
}

