#define HOST_MOCK
#include "device.c"
static Board obj;
static ULONG bank[REGIONS][1024],seq,uartAccess,transmitted[6],count;
static int failStart,failBaud,failTx;
static unsigned rcgWrites,stuck;
static ULONG rd(Board *b,unsigned reg,unsigned off){
    assert(b==&obj&&reg<REGIONS&&off<range[reg].size&&off%4==0);
    if(reg==UART)uartAccess++;
    if(reg==UART&&off==0x48&&failBaud)return 0;
    return bank[reg][off/4];
}
static void wr(Board *b,unsigned reg,unsigned off,ULONG val){
    assert(b==&obj&&reg<REGIONS&&off<range[reg].size&&off%4==0);
    if(reg==RCG){
        const unsigned order[5]={0x18,0x1c,0x20,0x14,0x10};
        assert(off==order[rcgWrites%5]&&!(bank[UART][0x40/4]&0x1001));
        rcgWrites++;
        if(off==0x10){assert(val==0xf1);if(!stuck)val=0;}
        else bank[RCG][4]|=(off==0x14?16u:off==0x18?64u:off==0x1c?32u:128u);
        bank[reg][off/4]=val;
        return;
    }
    assert(reg==UART||(reg>=TX&&reg<=PWR));
    if(reg==PWR&&val==2&&off==4)assert(seq==1);
    if(reg==UART){
        uartAccess++;
        if(off==0x630&&val==(1u<<27)&&!failStart){bank[UART][0x40/4]|=0x1000;seq=1;}
        if(off==0x634){bank[UART][0x40/4]&=~0x1000;seq=0;}
        if(off==0x618)bank[UART][0x610/4]&=~val;
        if(off==0x700){
            assert(count<6 && bank[DIR][1]==2);
            transmitted[count++]=val;
            if(count==6&&!failTx)bank[UART][0x610/4]|=1;
        }
    }
    bank[reg][off/4]=val;
}
static void init(void){
    rcgWrites=stuck=0;
    memset(&obj,0,sizeof obj); memset(bank,0,sizeof bank);
    failStart=failBaud=failTx=seq=uartAccess=count=0;
    bank[WRAP][0]=0x300a0000;bank[UART][0x68/4]=0x201;
    bank[UART][0xe24/4]=bank[UART][0xe28/4]=0x20100000;
    bank[RCG][(0x18-4)/4]=0x2601;bank[RCG][(0x1c-4)/4]=768;bank[RCG][(0x20-4)/4]=~(15625u-768);
}
static void cold(void){
    init();
    bank[WRAP][0]=0x40000000;
    bank[RCG][0]=0x08004000;
    bank[RCG][5]=0x100000;
    bank[RCG][6]=bank[RCG][7]=bank[RCG][8]=0;
    bank[RCG][9]=0x8020;
}
int main(void){
    Board *b=&obj;
    init();bank[BRANCH][0]=1u<<31;assert(setup(b)==1&&uartAccess==0);
    init();bank[UART][0x68/4]=0;assert(setup(b)==2&&!b->saved);
    init();bank[UART][0x40/4]=1;assert(setup(b)==3&&!b->saved);
    init();bank[RCG][4]=1;assert(setup(b)==4&&!b->saved);
    init();bank[RCG][9]=1;assert(setup(b)==4&&!b->saved);
    init();bank[UART][0xe28/4]=0;assert(setup(b)==5&&!b->saved);
    init();bank[PWR][1]=2;assert(setup(b)==6&&!b->saved);
    init();failBaud=1;assert(setup(b)==7&&!b->powered);stopUart(b);
    init();failStart=1;assert(setup(b)==8&&!b->powered);stopUart(b);
    init();bank[RCG][9]=1;bank[RCG][11+3]=0x2601;bank[RCG][27+3]=1536;bank[RCG][43+3]=~(15625u-1536);
    assert(setup(b)==0&&b->dfs==1&&U(0x7c)==3&&U(0x48)==33&&b->baud==921600);stopUart(b);
    init();assert(setup(b)==0&&b->dfs==2&&b->baud==921600&&b->powered&&seq==1);
    assert(U(0x284)==0x4380e&&U(0x288)==0xc3e0e);
    assert(wake(b)&&count==6&&transmitted[0]==0x55555555&&transmitted[2]==0x3aa1a2f1&&bank[DIR][1]==0);
    stopUart(b);assert(!seq&&!bank[PWR][1]&&!b->saved&&U(0x284)==0&&U(0x48)==0);
    init();assert(!setup(b));failTx=1;assert(!wake(b)&&!bank[DIR][1]);stopUart(b);
    puts("PASS 12 mock board scenarios, including power order, TX gate release and register bounds");
    cold();assert(setup(b)==0&&rcgWrites==5&&b->rate==14745600&&b->baud==921600&&b->rcgOwned);
    assert(bank[RCG][5]==0x102601&&bank[RCG][6]==768&&bank[RCG][7]==0xc5f6&&bank[RCG][8]==0xc2f6);
    stopUart(b);assert(setup(b)==0&&rcgWrites==5);stopUart(b);restoreSe0(b);
    assert(rcgWrites==10&&matchesRcg(b,bootRcg)&&!b->rcgOwned);
    assert(setup(b)==0&&rcgWrites==15);stopUart(b);restoreSe0(b);assert(rcgWrites==20);
    cold();bank[WRAP][0]=0x30000000;assert(setup(b)==4&&!rcgWrites);
    cold();bank[RCG][9]=0x8021;assert(setup(b)==4&&!rcgWrites);
    cold();bank[RCG][9]=0x8000;assert(setup(b)==4&&!rcgWrites);
    cold();bank[RCG][8]=1;assert(setup(b)==4&&!rcgWrites);
    cold();bank[RCG][4]=1;assert(setup(b)==4&&!rcgWrites);
    cold();bank[UART][0x40/4]=1;assert(setup(b)==3&&!rcgWrites);
    cold();bank[PWR][1]=2;assert(setup(b)==6&&!rcgWrites);
    cold();stuck=1;assert(setup(b)==4&&rcgWrites==5&&!b->powered&&!b->saved);
    cold();assert(!setup(b));stopUart(b);bank[RCG][6]=1536;restoreSe0(b);assert(rcgWrites==5);
    cold();failBaud=1;assert(setup(b)==7&&!b->powered);stopUart(b);restoreSe0(b);
    assert(rcgWrites==10&&matchesRcg(b,bootRcg));
    cold();bank[RCG][4]=0xf0;
    for(unsigned i=0;i<4;i++)bank[RCG][5+i]=uartRcg[i];
    assert(!setup(b)&&rcgWrites==5&&!bank[RCG][4]&&b->baud==921600);
    stopUart(b);restoreSe0(b);assert(rcgWrites==10&&matchesRcg(b,bootRcg));
    cold();bank[RCG][4]=0xf0;assert(setup(b)==4&&!rcgWrites);
    cold();bank[RCG][4]=2;assert(setup(b)==4&&!rcgWrites);
    puts("PASS R9 cold start, pending latch, reattach, restore, power cycle, wrong hardware, DFS, busy, timeout and readback guards");
    return 0;
}
