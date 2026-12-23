/* Experimental OPD2413-only KMDF function driver. No kernel/user command
 * interface. Only maps exact resources granted by the Windows PnP manager.
 * Uses R7 clock branch enable and restoration on this board. */
#ifdef HOST_MOCK
#include "mock.h"
#else
#include <ntddk.h>
#include <wdf.h>
#include <vhf.h>
#include "link.h"
#define TARGET_ID L"ACPI\\ERKB8750"
DRIVER_INITIALIZE DriverEntry;
EVT_WDF_DRIVER_DEVICE_ADD Add;
EVT_WDF_DEVICE_FILTER_RESOURCE_REQUIREMENTS FilterRemove;
EVT_WDF_DEVICE_FILTER_RESOURCE_REQUIREMENTS Need;
EVT_WDF_DEVICE_REMOVE_ADDED_RESOURCES RemoveAdded;
EVT_WDF_DEVICE_PREPARE_HARDWARE Prepare;
EVT_WDF_DEVICE_RELEASE_HARDWARE Release;
EVT_WDF_DEVICE_D0_ENTRY Start;
EVT_WDF_DEVICE_D0_EXIT Stop;
EVT_WDF_TIMER Tick;
EVT_WDF_OBJECT_CONTEXT_CLEANUP Cleanup;
#endif
enum Region { UART,WRAP,RCG,BRANCH,TX,RX,DIR,PWR,DET,CLKEN,REGIONS };
#define RCG_WORDS (0xd0u/4u)
#define BRANCH_WORDS (0x20u/4u)
#ifndef HOST_MOCK
static VOID R7Trace(PCWSTR name, ULONG value);
#endif
/* Only listed bytes. No externally configurable addresses. */
static const struct { ULONG start,size; } range[REGIONS]={
    {0x880000,0x1000},{0x8c0004,4},{0x11e004,0xd0},{0x123298,0x20},
    {0xf102000,8},{0xf103000,8},{0xf153000,8},{0xf155000,8},{0xf160000,8},{0x152010,4}
};
static UCHAR descriptor[]={
    5,1,9,6,0xa1,1,0x85,1,5,7,0x19,0xe0,0x29,0xe7,0x15,0,0x25,1,
    0x75,1,0x95,8,0x81,2,0x75,8,0x95,1,0x81,3,
    0x19,0,0x29,0xe7,0x26,0xe7,0,0x95,6,0x81,0,0xc0,
    5,1,9,2,0xa1,1,0x85,2,9,1,0xa1,0,5,9,0x19,1,0x29,4,0x15,0,0x25,1,
    0x75,1,0x95,4,0x81,2,0x75,4,0x95,1,0x81,3,
    5,1,9,0x30,9,0x31,9,0x38,0x15,0x81,0x25,0x7f,0x75,8,0x95,3,0x81,6,0xc0,0xc0,
    /* Consumer Control: single 16-bit usage, release = 0. */
    5,0x0c,9,1,0xa1,1,0x85,3,0x15,0,0x26,0xff,3,0x19,0,0x2a,0xff,3,
    0x75,16,0x95,1,0x81,0,0xc0
};
static const ULONG regset[]={0x20,0x24,0x28,0x48,0x4c,0x7c,0x22c,0x254,0x258,0x25c,
    0x260,0x264,0x268,0x26c,0x270,0x280,0x284,0x288,0x28c,0x294,0x2a4,0x2a8,
    0x2ac,0x614,0x644,0x810,0x814,0xe18,0xe1c};
typedef struct {
    PUCHAR map[REGIONS];
    WDFTIMER timer;
    VHFHANDLE vhf;
    WDFKEY status;
    Link link;
    ULONG old[RTL_NUMBER_OF(regset)],pins[5],outputs[2];
    ULONG stage,why,attempt,polls,items,irq,baud,txCount,vhfErrors,dfs,rate,offUntil,startMs,lastStats,txAt,txTries,lowSince;
    ULONG clkOld;
    BOOLEAN saved,powered,clkSaved,rcgOwned;
    volatile LONG stopping;
} Board;
#ifdef HOST_MOCK
static ULONG rd(Board *,unsigned,unsigned);
static void wr(Board *,unsigned,unsigned,ULONG);
#else
WDF_DECLARE_CONTEXT_TYPE_WITH_NAME(Board,GetBoard)
static ULONG rd(Board *b,unsigned region,unsigned off) {
    return READ_REGISTER_ULONG((PULONG)(b->map[region]+off));
}
static void wr(Board *b,unsigned region,unsigned off,ULONG v) {
    WRITE_REGISTER_ULONG((PULONG)(b->map[region]+off),v);
}
#endif
#define U(o) rd(b,UART,(o))
#define W(o,v) wr(b,UART,(o),(v))
#define C(o) rd(b,RCG,(o)-4)
#ifndef HOST_MOCK
static void report(void *ctx,const Byte *p,unsigned n) {
    Board *b=ctx;
    HID_XFER_PACKET pkt={(PUCHAR)p,n,p[0]};
    if(!NT_SUCCESS(VhfReadReportSubmit(b->vhf,&pkt)))b->vhfErrors++;
}
static void stats(Board *b) {
    /* One atomic registry value. Never include FIFO items, payload or addresses. */
    ULONG v[]={1,b->stage,b->why,b->attempt,b->dfs,b->rate,b->baud,b->polls,b->items,b->irq,
        b->link.frames,b->link.sync,b->link.heart,b->link.key,b->link.pad,b->link.crcBad,b->link.badTail,
        b->link.faults,b->link.badInput,b->txCount,b->link.echoes,b->link.awake,b->vhfErrors};
    DECLARE_CONST_UNICODE_STRING(name,L"PogoSummaryV1");
    DECLARE_CONST_UNICODE_STRING(extra,L"PogoR8Counts");
    DECLARE_CONST_UNICODE_STRING(gestures,L"PogoR10Counts");
    if(b->status){
        (void)WdfRegistryAssignValue(b->status,&gestures,REG_BINARY,sizeof(b->link.gestures),&b->link.gestures);
        (void)WdfRegistryAssignValue(b->status,&extra,REG_BINARY,sizeof(b->link.events),&b->link.events);
        (void)WdfRegistryAssignValue(b->status,&name,REG_BINARY,sizeof(v),v);
    }
}
#endif
static int live(Board *b){
    return ((C(4)|rd(b,BRANCH,0)|rd(b,BRANCH,4)|rd(b,BRANCH,8)|rd(b,BRANCH,0x1c))&0x80000000u)==0;
}
/* SE0 only. Addresses are relative to 0x11e004, not the GCC base.
 * Use only the two states measured on this OPD2413: the boot XO state
 * and the working 300 MHz * 768 / 15625 state. No PLL/DFS writes. */
static const ULONG bootRcg[4]={0x00100000,0,0,0};
static const ULONG uartRcg[4]={0x00102601,0x0300,0xc5f6,0xc2f6};
static int matchesRcg(Board *b,const ULONG *v){
    for(unsigned i=0;i<4;i++)if(rd(b,RCG,0x14+4*i)!=v[i])return 0;
    return 1;
}
static int idleSe0(Board *b){
    return live(b)&&rd(b,WRAP,0)==0x40000000u&&C(0x28)==0x8020u&&!(C(0x14)&~0xf0u)&&
        ((U(0x68)>>8)&255)==2&&!(U(0x64)&1)&&!(U(0x40)&0x1001)&&
        !(U(0x800)&0xfffffff)&&!(U(0x804)&0x1ffffff);
}
static int commitSe0(Board *b,const ULONG *v){
    /* M, N, D first; only then select source and latch. */
    for(unsigned j=1;j<4;j++)wr(b,RCG,0x14+4*j,v[j]);
    wr(b,RCG,0x14,v[0]);
    /* CMD[7:4] report pending D/M/N/CFG changes. They must be allowed
     * before UPDATE, and checked for clearance after the latch. */
    ULONG cmd=C(0x14);
    if(!matchesRcg(b,v)||(cmd&~0xf0u))return 0;
    wr(b,RCG,0x10,cmd|1u);
    for(unsigned i=0;i<400;i++){
        if(C(0x14)==0)return live(b)&&matchesRcg(b,v);
        KeStallExecutionProcessor(5);
    }
    return 0;
}
static void restoreSe0(Board *b){
    if(!b->rcgOwned)return;
    b->rcgOwned=FALSE;
    int ok=idleSe0(b)&&matchesRcg(b,uartRcg)&&commitSe0(b,bootRcg);
    R7Trace(L"R9_Restore",ok?1u:2u);
}
static int initSe0(Board *b){
    R7Trace(L"R9_BootCfg",C(0x18));
    if(!idleSe0(b))return 0;
    ULONG pending=C(0x14);
    if(!(pending==0&&matchesRcg(b,bootRcg))&&
       !(pending==0xf0&&matchesRcg(b,uartRcg)))return 0;
    b->rcgOwned=TRUE;
    int result=commitSe0(b,uartRcg);
    R7Trace(L"R9_CommandAfter",C(0x14));
    R7Trace(L"R9_Latch",result?1u:2u);
    R7Trace(L"R9_AfterCfg",C(0x18));
    if(!result){
        /* Only undo our own exact writes, never overwrite a busy engine. */
        restoreSe0(b);
        return 0;
    }
    return 1;
}
static int getclock(Board *b,ULONG *sel,ULONG *cfg) {
    ULONG ver=rd(b,WRAP,0);
    R7Trace(L"D_WRAP_VER",ver);
    R7Trace(L"D_RCG_DFS",C(0x28));
    R7Trace(L"D_RCG_MODE",C(0x14));
    /* Raw hardware on this tablet reports QUP major 4.0: 0x40000000. Original Cc accepts
     * this and chooses 16x for anything above 0x2004FFFF; only obvious invalid reads are rejected. */
    if(ver==0 || ver==0xffffffffu)return 0;
    unsigned sample=ver>=0x20050000?16:32;
    b->dfs=(C(0x28)&1)?1:2;
    if(b->dfs==2 && (C(0x14)&1))return 0;
    if(b->dfs==2 && (matchesRcg(b,bootRcg)||(C(0x14)&0xf0)) && !initSe0(b))return 0;
    for(unsigned j=0;j<(b->dfs==1?8u:1u);j++){
        U32 rate=b->dfs==1?rateHz(C(0x30+j*4),C(0x70+j*4),C(0xb0+j*4)):
              rateHz(C(0x18),C(0x1c),C(0x20));
        int div=exactDiv(rate,sample);
        if(div){
            b->rate=rate;*sel=j;*cfg=1u|((ULONG)div<<4);
            R7Trace(L"D_CLOCK_OK",1);R7Trace(L"D_SAMPLE",sample);R7Trace(L"D_RATE",rate);R7Trace(L"D_CFG",*cfg);
            return 1;
        }
    }
    R7Trace(L"D_CLOCK_OK",0);
    return 0;
}
static BOOLEAN waitClear(Board *b,ULONG bits) {
    for(int k=0;k<100;k++){if(!(U(0x40)&bits))return TRUE;KeStallExecutionProcessor(5);}
    return (U(0x40)&bits)==0;
}
static void stopUart(Board *b) {
    if(!b->saved)return;
    wr(b,DIR,4,0);wr(b,PWR,4,0);
    if(live(b)){
        if(U(0x40)&1){W(0x604,4);if(!waitClear(b,1))W(0x604,2);}
        if(U(0x40)&0x1000){W(0x634,4);if(!waitClear(b,0x1000))W(0x634,2);}
        if(waitClear(b,0x1001)) {
            W(0x618,U(0x610));W(0x648,U(0x640));
            for(int j=RTL_NUMBER_OF(regset)-1;j>=0;j--)W(regset[j],b->old[j]);
        } else b->why=9;
    } else b->why=1;
    for(unsigned r=TX;r<=PWR;r++)wr(b,r,0,b->pins[r-TX]);
    wr(b,DIR,4,b->outputs[0]);wr(b,PWR,4,b->outputs[1]);
    b->saved=FALSE;b->powered=FALSE;
}
#ifndef HOST_MOCK
static VOID R7Trace(PCWSTR name, ULONG value);
/* R7 iteration diagnostic: only called when live() is already false. Reads the
 * same read-only clock status blocks that live()/getclock() read; never touches
 * the possibly gated UART or writable pin/clock blocks here. */
static VOID R7Snap(PCWSTR name,PVOID data,ULONG length){
    UNICODE_STRING p=RTL_CONSTANT_STRING(L"\\Registry\\Machine\\SYSTEM\\CurrentControlSet\\Services\\OpdR8Keys\\Parameters"),n;
    OBJECT_ATTRIBUTES oa;HANDLE k=NULL;NTSTATUS s;
    RtlInitUnicodeString(&n,name);
    InitializeObjectAttributes(&oa,&p,OBJ_CASE_INSENSITIVE|OBJ_KERNEL_HANDLE,NULL,NULL);
    s=ZwOpenKey(&k,KEY_SET_VALUE,&oa);
    if(NT_SUCCESS(s)){(void)ZwSetValueKey(k,&n,0,REG_BINARY,data,length);ZwClose(k);}
}
static VOID R7ClockSnapshot(Board *b){
    ULONG rcg[RCG_WORDS],branch[BRANCH_WORDS],wrap=rd(b,WRAP,0);
    for(unsigned i=0;i<RCG_WORDS;i++)rcg[i]=rd(b,RCG,i*4);
    for(unsigned i=0;i<BRANCH_WORDS;i++)branch[i]=rd(b,BRANCH,i*4);
    R7Snap(L"D_RCG",rcg,sizeof(rcg));
    R7Snap(L"D_BRANCH",branch,sizeof(branch));
    R7Snap(L"D_WRAP", &wrap,sizeof(wrap));
}
/* Reproduce original Cc's first-start clock-branch enable: set bits 0..4 of GCC+0x52010,
 * then poll the same branch/root status bits it polls. The old value is restored in Release. */
static ULONG R7EnableClockBranches(Board *b){
    if(!b->clkSaved){
        b->clkOld=rd(b,CLKEN,0);
        b->clkSaved=TRUE;
        R7Trace(L"D_CLKEN_OLD",b->clkOld);
        wr(b,CLKEN,0,b->clkOld|0x1fu);
        R7Trace(L"D_CLKEN_WRITTEN",rd(b,CLKEN,0));
    }
    for(unsigned i=0;i<200;i++){
        ULONG rcg=rd(b,RCG,0);
        ULONG br98=rd(b,BRANCH,0),br9c=rd(b,BRANCH,4),bra0=rd(b,BRANCH,8),brb4=rd(b,BRANCH,0x1c);
        ULONG ver=rd(b,WRAP,0);
        if(!(rcg&0x80000000u) && !(ver&0x80000000u) &&
           (br98&0x80000002u)!=0x80000000u && (br9c&0x80000002u)!=0x80000000u &&
           !(bra0&0x80000000u) && !(brb4&0x80000000u)) {
            R7Trace(L"D_CLKEN_WAIT_ITER",i);
            R7Trace(L"D_CLKEN_RCG",rcg);R7Trace(L"D_CLKEN_BR98",br98);R7Trace(L"D_CLKEN_BR9C",br9c);
            R7Trace(L"D_CLKEN_BRA0",bra0);R7Trace(L"D_CLKEN_BRB4",brb4);R7Trace(L"D_CLKEN_VER",ver);
            return 0;
        }
        KeStallExecutionProcessor(10);
    }
    R7Trace(L"D_CLKEN_WAIT_ITER",200);
    R7Trace(L"D_CLKEN_RCG_LAST",rd(b,RCG,0));R7Trace(L"D_CLKEN_VER_LAST",rd(b,WRAP,0));
    return 1;
}
#endif
static ULONG setup(Board *b) {
#ifndef HOST_MOCK
    if(!live(b)){
        ULONG clockErr=R7EnableClockBranches(b);
        R7ClockSnapshot(b);
        if(clockErr)return 1;
    }
#endif
    /* Never probe a gated UART or take over a running transfer. */
    if(!live(b))return 1;
    if(((U(0x68)>>8)&255)!=2 || (U(0x64)&1))return 2;
    if((U(0x40)&0x1001)||(U(0x800)&0xfffffff)||(U(0x804)&0x1ffffff))return 3;
    ULONG tx=U(0xe24),rx=U(0xe28);
    ULONG depth=(rx>>16)&0xff;
    if(((tx>>24)&63)!=32||((rx>>24)&63)!=32||depth<4||depth>128||((tx>>16)&255)<6)return 5;
    if((rd(b,PWR,4)&2)||(rd(b,DIR,4)&2))return 6;
    ULONG sel=0,cfg=0;
    R7Trace(L"R9_Latch",0);
    R7Trace(L"D_CLOCK_OK",0);
    if(!getclock(b,&sel,&cfg))return 4;
    b->outputs[0]=rd(b,DIR,4)&2;b->outputs[1]=rd(b,PWR,4)&2;
    for(unsigned r=TX;r<=PWR;r++)b->pins[r-TX]=rd(b,r,0);
    for(unsigned j=0;j<RTL_NUMBER_OF(regset);j++)b->old[j]=U(regset[j]);
    b->saved=TRUE;
    wr(b,DIR,4,0);wr(b,PWR,4,0);
    wr(b,DIR,0,(b->pins[DIR-TX]&~0x23fu)|0x200);
    wr(b,PWR,0,(b->pins[PWR-TX]&~0x23fu)|0x200);
    W(0xe1c,0);W(0xe18,0);W(0x258,U(0x258)&~1u);
    W(0x28,U(0x28)|0x7f);W(0x24,U(0x24)|0x7f);W(0x20,1);
    W(0x7c,sel);W(0x48,cfg);W(0x4c,cfg);
    if((U(0x7c)&7)!=sel||(U(0x48)&0xfff1)!=cfg||(U(0x4c)&0xfff1)!=cfg)return 7;
    b->baud=b->rate/(cfg>>4)/(rd(b,WRAP,0)>=0x20050000?16:32);
    if(b->baud!=921600)return 7;
    W(0x254,0);W(0x260,0x4380e);W(0x264,0xc3e0e);W(0x284,0x4380e);W(0x288,0xc3e0e);
    W(0x268,8);W(0x28c,8);W(0x26c,0);W(0x25c,2);W(0x280,0);
    W(0x2a4,0);W(0x2a8,0);W(0x22c,0);W(0x2ac,0);W(0x294,160);
    W(0x810,2);W(0x814,depth-2);
    W(0x618,U(0x610));W(0x648,U(0x640));W(0x614,0x33c0007f);W(0x644,0x03003e3e);
    wr(b,TX,0,(b->pins[0]&~1023u)|0xc4);
    wr(b,RX,0,(b->pins[1]&~1023u)|4);
    W(0x630,1u<<27);
    for(int i=0;i<100;i++){if(U(0x40)&0x1000)break;KeStallExecutionProcessor(5);}
    if(!(U(0x40)&0x1000))return 8;
    wr(b,PWR,4,2);b->powered=TRUE;return 0;
}
static BOOLEAN wake(Board *b) {
    if((U(0x40)&1)||(U(0x800)&0xfffffff))return FALSE;
    const Byte data[3]={2,1,0};Byte f[24]={0};
    unsigned n=encode(f,0xa2,0x3a,data,sizeof(data));
    wr(b,DIR,4,2);KeStallExecutionProcessor(450);
    W(0x618,U(0x610));W(0x270,n);W(0x600,1u<<27);
    for(unsigned i=0;i<n;i+=4){
        W(0x700,f[i]|((ULONG)f[i+1]<<8)|((ULONG)f[i+2]<<16)|((ULONG)f[i+3]<<24));
    }
    int k=0;
    while(k++<200 && !(U(0x610)&1))KeStallExecutionProcessor(5);
    BOOLEAN done=(U(0x610)&1)!=0;
    KeStallExecutionProcessor(300);wr(b,DIR,4,0);
    if(done)b->txCount++;
    return done;
}
#ifndef HOST_MOCK
#include "pnp.inc"
#endif


