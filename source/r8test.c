#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "link.h"
static Link l;
static Byte key[9],consumer[3],mouseReport[5],lastDown;
static unsigned checks,clicks,shortcuts,emitted;
#define T(v) do{checks++;if(!(v)){printf("FAIL %d %s\n",__LINE__,#v);exit(1);}}while(0)
static void sink(void *ctx,const Byte *p,unsigned n){
    (void)ctx;
    if(p[0]==1&&n==9){
        memcpy(key,p,9);
        if(p[1]==12&&p[3]==14)shortcuts++;
        if(p[1]==8&&p[3]==15)shortcuts+=10;
    }else if(p[0]==2&&n==5){
        if(!mouseReport[1]&&p[1]){clicks++;lastDown=p[1];}
        memcpy(mouseReport,p,5);
    }else if(p[0]==3&&n==3){memcpy(consumer,p,3);emitted++;}
    else abort();
}
static void feed(int cmd,const Byte *d,unsigned n,unsigned time){
    Byte f[280];unsigned size=encode(f,0xa1,(Byte)cmd,d,n);
    for(unsigned i=0;i<size;i++)receive(&l,f[i],time,sink,NULL);
}
#define K(m,a,b,c) feed(1,(Byte[8]){m,0,a,b,c},8,1)
#define M(a,b) feed(2,(Byte[4]){(a)&255,(a)>>8,(b)&255,(b)>>8},4,1)
#define P(t,x,y,b) feed(3,(Byte[7]){3,x,0,y,0,1,b},7,t)
#define D(t,y,b) feed(3,(Byte[12]){3,40,0,y,0,19,100,0,y,0,2,b},12,t)
#define U(t) feed(3,(Byte[2]){0,0},2,t)
int main(void){
    feed(0x2f,(Byte[3]){1,2,1},3,0);
    for(int i=0;i<12;i++){
        Byte k=i<10?30+i:45+i-10;
        K(0,114,0,0);T(!key[3]&&!key[1]);
        K(2,114,k,0);T(key[1]==2&&key[3]==58+i&&!key[4]);
        K(2,k,0,0);T(key[3]==58+i);K(0,0,0,0);T(!key[3]);
        K(0,k,0,0);K(0,114,k,0);T(key[3]==k);K(0,0,0,0);
    }
    M(0x393,0);K(0,30,0,0);T(key[3]==58);M(0,0);K(0,0,0,0);
    K(0,114,45,46);T(key[3]==68&&key[4]==69);
    K(0,46,4,45);T(key[3]==69&&key[4]==4&&key[5]==68);
    K(0,0,0,0);K(0,70,0,0);T(key[3]==70);K(0,0,0,0);
    K(0,0x4c,0,0);T(key[3]==0x4c);K(0,0,0,0);
    M(0x224,0);T(key[3]==41);K(1,4,0,0);T(key[1]==1&&key[3]==4&&key[4]==41);
    M(0,0);T(key[1]==1&&key[3]==4&&!key[4]);K(0,0,0,0);
    K(0,0x68,0,0);K(0,0x68,0,0);T(shortcuts==1&&!key[1]&&!key[3]);
    K(0,0x73,0,0);T(shortcuts==11&&!key[1]&&!key[3]);K(0,0,0,0);
    K(1,0x73,4,0);T(shortcuts==11&&key[3]==4);K(0,0,0,0);
    int keys[]={111,112,181,182,205,226,233,234};
    for(int j=0;j<8;j++){
        unsigned before=emitted;
        M(0,keys[j]);M(0,keys[j]);T(consumer[1]==keys[j]&&emitted==before+1);
        M(0,0);T(!consumer[1]&&emitted==before+2);
    }
    M(0xe9,0);M(0xe9,0xea);T(consumer[1]==233);M(0,0xea);T(consumer[1]==234);
    M(0,0);P(10,80,90,0);U(80);T(clicks==1&&lastDown==1&&!mouseReport[1]);
    P(100,40,90,0);D(130,90,0);
    feed(3,(Byte[7]){17,0,0,0,0,1,0},7,160);
    feed(3,(Byte[7]){1,0,0,0,0,1,0},7,180);
    T(clicks==2&&lastDown==2&&!mouseReport[1]);
    D(210,80,0);D(220,80,1);T(clicks==3&&mouseReport[1]==2);
    feed(3,(Byte[7]){17,0,0,0,0,1,1},7,235);T(mouseReport[1]==2);
    U(250);T(clicks==3&&!mouseReport[1]);
    D(260,180,0);D(300,100,0);T(mouseReport[4]==255);U(310);T(clicks==3);
    P(350,80,80,1);P(370,80,80,0);U(380);T(clicks==4&&lastDown==1);
    P(400,80,80,0);P(420,150,80,0);U(430);T(clicks==4);
    P(460,80,80,0);U(780);T(clicks==4);
    P(800,80,80,0);feed(3,(Byte[7]){2,0,0,0,0,1,0},7,820);U(830);T(clicks==4);
    P(900,50,80,1);K(0,0x6b,0,0);T(!mouseReport[1]&&!l.mask);
    K(0,114,30,0);M(0x70,0);D(950,80,1);lift(&l,sink,NULL);
    T(!l.active&&!mouseReport[1]&&!key[3]&&!consumer[1]&&!l.mask&&!l.held[0]);
    T(l.events.tap1==1&&l.events.tap2==1&&l.events.wheels==1);
    printf("PASS %u R8 protocol, Fn, shortcut, button and gesture checks\n",checks);
}

