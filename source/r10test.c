#include <assert.h>
#include <stdio.h>
#include "link.h"
static Link t;
static int down,up,btn,scroll,other;
static void capture(void *ctx,const Byte *v,unsigned n){
    (void)ctx;
    assert(n==5&&v[0]==2);
    if(v[1]&&!btn)down++;
    if(!v[1]&&btn)up++;
    if(v[1]&&v[1]!=8)other++;
    btn=v[1];scroll+=(int8_t)v[4];
}
static void frame(int n,int x,int y,int buttons,unsigned time,int different){
    Byte p[27]={0};
    for(int i=0;i<n;i++){
        int a=x+(i*110)+(i==0?different:0);
        p[i*5]=(Byte)(i*16+3);p[i*5+1]=(Byte)a;p[i*5+2]=(Byte)(a>>8);
        p[i*5+3]=(Byte)y;p[i*5+4]=(Byte)(y>>8);
    }
    p[n*5]=(Byte)n;p[n*5+1]=(Byte)buttons;
    t.last=time;touch(&t,p,n*5+2,capture,NULL);
}
static void liftSlot(int id,unsigned now){
    Byte r[7]={(Byte)(16*id+1),0,0,0,0,1,0};t.last=now;touch(&t,r,7,capture,NULL);
}
static void end(unsigned now){frame(0,0,0,0,now,0);}
int main(void){
    frame(2,500,200,0,0,0);frame(2,500,280,0,30,0);assert(scroll==1);
    frame(2,500,120,0,70,0);assert(scroll==-1);end(100);
    frame(1,500,200,0,200,0);frame(2,500,200,0,220,0);frame(3,500,200,0,235,0);
    liftSlot(0,300);liftSlot(1,310);liftSlot(2,315);
    assert(down==1&&up==1&&!btn&&!other&&t.gestures.tap3==1);
    frame(3,500,200,0,400,0);frame(3,750,200,0,450,0);end(480);
    frame(3,500,200,0,500,0);end(820);
    assert(down==1&&!t.desktop);
    frame(4,900,400,0,900,0);frame(4,700,400,0,930,0);assert(!t.desktop);
    frame(4,600,410,0,980,0);assert(t.desktop==1);t.desktop=0;
    frame(4,300,410,0,1030,0);liftSlot(3,1040);liftSlot(2,1050);end(1060);
    assert(!t.desktop&&down==1&&t.gestures.leftSwipe==1);
    frame(4,900,400,0,1200,0);frame(4,1220,400,0,1260,0);
    assert(t.desktop==2&&t.gestures.rightSwipe==1);t.desktop=0;end(1290);
    frame(4,900,400,0,1300,0);frame(4,600,900,0,1390,0);end(1400);
    frame(4,900,400,0,1500,0);frame(4,900,400,0,1560,1000);end(1590);
    frame(5,900,400,0,1600,0);liftSlot(4,1630);frame(4,1220,400,0,1690,0);end(1710);
    assert(!t.desktop&&down==1&&up==1&&!other&&!btn);
    t.mods=2;frame(4,400,500,0,1800,0);frame(4,100,500,0,1850,0);end(1890);
    assert(!t.desktop&&t.gestures.leftSwipe==1&&t.gestures.rightSwipe==1);
    t.mods=0;
    frame(3,500,200,0,2000,0);frame(3,502,200,1,2030,0);
    assert(btn==4&&down==2&&t.gestures.middleDown==1);
    frame(3,580,200,1,2070,0);frame(3,610,200,1,2800,0);
    assert(btn==4&&down==2&&up==1&&t.gestures.middleUp==0);
    Byte drop[7]={33,0,0,0,0,1,1};
    t.last=2820;touch(&t,drop,7,capture,NULL);assert(btn==4);
    frame(2,610,200,0,2860,0);end(2900);
    assert(!btn&&down==2&&up==2&&t.gestures.middleUp==1&&t.gestures.tap3==1);
    frame(3,800,400,2,3000,0);assert(btn==4);
    frame(3,800,400,0,3050,0);end(3100);
    assert(!btn&&down==3&&up==3&&t.gestures.middleUp==2&&t.gestures.tap3==1);
    frame(3,800,400,0,3200,0);end(3290);
    assert(t.gestures.tap3==2&&down==4&&up==4);
    frame(3,800,400,1,3400,0);cancelPad(&t,capture,NULL);
    assert(!btn&&t.gestures.middleDown==3&&t.gestures.middleUp==3);
    puts("PASS R10.1 middle down/drag/hold/finger lift/release, short press, next XButton1, cancellation");
    puts("PASS R10 reversed scroll both signs, staggered XButton1, swipes both ways, single shot, no diagonal, outlier, 5 fingers or held modifier");
}
