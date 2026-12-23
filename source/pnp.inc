/* Included once by device.c. All timer access runs at PASSIVE_LEVEL. */
/* R7: bounded early-stage progress markers in our own temporary service Parameters key. */
#define R7_TRACE_KEY L"\\Registry\\Machine\\SYSTEM\\CurrentControlSet\\Services\\OpdR8Keys\\Parameters"
static VOID R7Trace(PCWSTR name, ULONG value){
    UNICODE_STRING p=RTL_CONSTANT_STRING(R7_TRACE_KEY), n;OBJECT_ATTRIBUTES oa;HANDLE k=NULL;NTSTATUS s;
    RtlInitUnicodeString(&n,name);
    InitializeObjectAttributes(&oa,&p,OBJ_CASE_INSENSITIVE|OBJ_KERNEL_HANDLE,NULL,NULL);
    s=ZwOpenKey(&k,KEY_SET_VALUE,&oa);
    if(NT_SUCCESS(s)){(void)ZwSetValueKey(k,&n,0,REG_DWORD,&value,sizeof(value));ZwClose(k);}
}
VOID Tick(WDFTIMER t) {
    Board *b=GetBoard((WDFDEVICE)WdfTimerGetParentObject(t));
    if(InterlockedCompareExchange(&b->stopping,0,0))return;
    ULONG now=(ULONG)(KeQueryInterruptTime()/10000);
    unsigned wait=50;
    if(b->stage==1) {
        if(rd(b,DET,4)&1) {b->lowSince=0;b->attempt=0;}
        else if(!b->lowSince)b->lowSince=now;
        else if(now-b->lowSince>=150 && b->attempt<3 && (LONG)(now-b->offUntil)>=0){
            b->attempt++;b->why=setup(b);
            if(b->why){
                stopUart(b);b->stage=4;stats(b);return;
            }
            b->stage=2;b->startMs=now;b->txTries=0;b->txAt=now;
            wait=2;
        }
    } else if(b->stage==2 || b->stage==3) {
        if(!live(b)){b->why=1;goto fault;}
        wait=2;b->polls++;
        for(int count=0;count<64;count++){
            ULONG status=U(0x804);
            if(!(status&0x1ffffff))break;
            ULONG word=U(0x780);b->items++;
            fifo(&b->link,status,word,now,report,b);
        }
        if(b->link.desktop){
            DECLARE_CONST_UNICODE_STRING(swipeName,L"PogoDesktopSwipe");
            ULONG msg[2]={now,b->link.desktop};
            b->link.desktop=0;
            if(!b->status||!NT_SUCCESS(WdfRegistryAssignValue(b->status,&swipeName,REG_BINARY,sizeof(msg),msg)))
                b->link.gestures.notifyErrors++;
        }
        ULONG irq=U(0x640);b->irq|=irq;
        if(irq)W(0x648,irq);
        if(b->link.active){
            b->stage=3;
            if(b->link.wake && !b->link.awake && b->txTries<3 && (LONG)(now-b->txAt)>=0){
                b->txTries++;b->txAt=now+125;
                if(!wake(b)){b->why=10;goto fault;}
            }
            if(now-b->link.last<700)goto next;
            b->attempt=0;
        } else if(now-b->startMs<2000)goto next;
        lift(&b->link,report,b);
        RtlSecureZeroMemory(b->link.data,sizeof(b->link.data));
        stopUart(b);b->stage=b->why?4:1;b->lowSince=0;b->offUntil=now+600;wait=50;stats(b);
    }
next:
    if(now-b->lastStats>2000){stats(b);b->lastStats=now;}
    if(b->stage!=4&&!InterlockedCompareExchange(&b->stopping,0,0))WdfTimerStart(t,WDF_REL_TIMEOUT_IN_MS(wait));
    return;
fault:
    lift(&b->link,report,b);stopUart(b);b->stage=4;stats(b);
}
static NTSTATUS NeedWorker(WDFDEVICE d,WDFIORESREQLIST all) {
    UNREFERENCED_PARAMETER(d);
    /* Only supply missing requirements on the known resource-less firmware.
     * Do not replace any existing resource list. */
    ULONG n=WdfIoResourceRequirementsListGetCount(all);
    WDFIORESLIST list;
    NTSTATUS s;
    R7Trace(L"T4_NeedCountBefore",n);
    if(n>1)return STATUS_SUCCESS;
    if(n){
        list=WdfIoResourceRequirementsListGetIoResList(all,0);
        ULONG existing=WdfIoResourceListGetCount(list);
        R7Trace(L"T4_NeedExistingListCount",existing);
        if(existing!=0)return STATUS_SUCCESS;
    }else{
        s=WdfIoResourceListCreate(all,WDF_NO_OBJECT_ATTRIBUTES,&list);
        if(!NT_SUCCESS(s))return s;
    }
    for(unsigned i=0;i<REGIONS;i++){
        IO_RESOURCE_DESCRIPTOR a={0};
        a.Type=CmResourceTypeMemory;
        a.ShareDisposition=CmResourceShareDeviceExclusive;
        a.Flags=(i==WRAP||i==BRANCH||i==DET)?CM_RESOURCE_MEMORY_READ_ONLY:CM_RESOURCE_MEMORY_READ_WRITE;
        a.u.Memory.Length=range[i].size;a.u.Memory.Alignment=4;
        a.u.Memory.MinimumAddress.QuadPart=range[i].start;
        a.u.Memory.MaximumAddress.QuadPart=range[i].start+range[i].size-1;
        s=WdfIoResourceListAppendDescriptor(list,&a);
        if(!NT_SUCCESS(s))return s;
    }
    s=n?STATUS_SUCCESS:WdfIoResourceRequirementsListAppendIoResList(all,list);
    R7Trace(L"T4_NeedCountAfter",WdfIoResourceRequirementsListGetCount(all));
    return s;
}
NTSTATUS Need(WDFDEVICE d,WDFIORESREQLIST all) {
    NTSTATUS s;
    R7Trace(L"T4_NeedEntered",1);
    s=NeedWorker(d,all);
    R7Trace(L"T4_NeedStatus",(ULONG)s);
    return s;
}
NTSTATUS FilterRemove(WDFDEVICE d,WDFIORESREQLIST all) {
    UNREFERENCED_PARAMETER(d);
    R7Trace(L"T4_FilterRemoveEntered",1);
    R7Trace(L"T4_FilterRemoveCount",WdfIoResourceRequirementsListGetCount(all));
    R7Trace(L"T4_FilterRemoveStatus",(ULONG)STATUS_SUCCESS);
    return STATUS_SUCCESS;
}
static ULONG RemoveOurRanges(WDFCMRESLIST list) {
    ULONG removed=0;
    if(!list)return 0;
    ULONG count=WdfCmResourceListGetCount(list);
    for(ULONG k=count;k>0;k--){
        ULONG index=k-1;
        PCM_PARTIAL_RESOURCE_DESCRIPTOR r=WdfCmResourceListGetDescriptor(list,index);
        if(!r||r->Type!=CmResourceTypeMemory)continue;
        for(unsigned i=0;i<REGIONS;i++){
            if(r->u.Memory.Start.QuadPart==range[i].start&&r->u.Memory.Length==range[i].size){
                WdfCmResourceListRemove(list,index);removed|=1u<<i;break;
            }
        }
    }
    return removed;
}
NTSTATUS RemoveAdded(WDFDEVICE d,WDFCMRESLIST raw,WDFCMRESLIST resources) {
    UNREFERENCED_PARAMETER(d);
    R7Trace(L"T4_RemoveAddedEntered",1);
    R7Trace(L"T4_RemoveAddedRawBefore",raw?WdfCmResourceListGetCount(raw):0);
    R7Trace(L"T4_RemoveAddedTranslatedBefore",resources?WdfCmResourceListGetCount(resources):0);
    R7Trace(L"T4_RemoveAddedRawMask",RemoveOurRanges(raw));
    R7Trace(L"T4_RemoveAddedTranslatedMask",RemoveOurRanges(resources));
    R7Trace(L"T4_RemoveAddedRawAfter",raw?WdfCmResourceListGetCount(raw):0);
    R7Trace(L"T4_RemoveAddedTranslatedAfter",resources?WdfCmResourceListGetCount(resources):0);
    return STATUS_SUCCESS;
}
static VOID unmap(Board *b){
    for(unsigned i=0;i<REGIONS;i++)if(b->map[i]){
        MmUnmapIoSpace(b->map[i],range[i].size);b->map[i]=NULL;
    }
}
NTSTATUS Prepare(WDFDEVICE dev,WDFCMRESLIST raw,WDFCMRESLIST resources){
    Board *b=GetBoard(dev);
    ULONG mapped=0;
    R7Trace(L"T5_PrepareEntered",1);
    R7Trace(L"T5_RawCount",raw?WdfCmResourceListGetCount(raw):0);
    if(!resources){R7Trace(L"T5_PrepareReturn",(ULONG)STATUS_DEVICE_CONFIGURATION_ERROR);return STATUS_DEVICE_CONFIGURATION_ERROR;}
    ULONG count=WdfCmResourceListGetCount(resources);
    R7Trace(L"T5_TranslatedCount",count);
    for(unsigned i=0;i<REGIONS;i++){
        for(ULONG j=0;j<count;j++){
            PCM_PARTIAL_RESOURCE_DESCRIPTOR r=WdfCmResourceListGetDescriptor(resources,j);
            if(r&&r->Type==CmResourceTypeMemory && r->ShareDisposition==CmResourceShareDeviceExclusive &&
                r->u.Memory.Start.QuadPart==range[i].start&&r->u.Memory.Length==range[i].size) {
                BOOLEAN ro=i==WRAP||i==BRANCH||i==DET;
                if(!ro&&(r->Flags&CM_RESOURCE_MEMORY_READ_ONLY))break;
                b->map[i]=MmMapIoSpaceEx(r->u.Memory.Start,range[i].size,
                    (ro?PAGE_READONLY:PAGE_READWRITE)|PAGE_NOCACHE);
                if(b->map[i])mapped|=1u<<i;
                break;
            }
        }
        R7Trace(L"T5_MappedMask",mapped);
        if(!b->map[i]){b->stage=4;b->why=100+i;stats(b);unmap(b);R7Trace(L"T5_PrepareReturn",(ULONG)STATUS_DEVICE_CONFIGURATION_ERROR);return STATUS_DEVICE_CONFIGURATION_ERROR;}
    }
    R7Trace(L"T5_PrepareReturn",(ULONG)STATUS_SUCCESS);
    return STATUS_SUCCESS;
}
NTSTATUS Release(WDFDEVICE d,WDFCMRESLIST resources){
    Board *b=GetBoard(d);UNREFERENCED_PARAMETER(resources);R7Trace(L"T6_ReleaseEntered",1);
    if(b->clkSaved){wr(b,CLKEN,0,b->clkOld);b->clkSaved=FALSE;R7Trace(L"D_CLKEN_RESTORED",b->clkOld);}
    unmap(b);return STATUS_SUCCESS;
}
NTSTATUS Start(WDFDEVICE d,WDF_POWER_DEVICE_STATE previous){
    Board *b=GetBoard(d);UNREFERENCED_PARAMETER(previous);
    R7Trace(L"T7_D0Entry",1);
    b->stage=1;b->why=0;b->attempt=0;b->lowSince=0;
    b->offUntil=(ULONG)(KeQueryInterruptTime()/10000);
    InterlockedExchange(&b->stopping,0);
    WdfTimerStart(b->timer,WDF_REL_TIMEOUT_IN_MS(100));R7Trace(L"T7_TimerStarted",1);return STATUS_SUCCESS;
}
NTSTATUS Stop(WDFDEVICE d,WDF_POWER_DEVICE_STATE target){
    Board *b=GetBoard(d);UNREFERENCED_PARAMETER(target);
    R7Trace(L"T8_D0Exit",1);
    InterlockedExchange(&b->stopping,1);WdfTimerStop(b->timer,TRUE);
    if(b->link.active)lift(&b->link,report,b);
    stopUart(b);restoreSe0(b);b->stage=0;stats(b);RtlSecureZeroMemory(&b->link,sizeof(b->link));
    b->polls=b->items=b->irq=b->baud=b->rate=b->dfs=b->vhfErrors=b->txCount=0;
    return STATUS_SUCCESS;
}
VOID Cleanup(WDFOBJECT obj){
    Board *b=GetBoard((WDFDEVICE)obj);
    R7Trace(L"T9_CleanupEntered",1);
    if(b->vhf){VhfDelete(b->vhf,TRUE);b->vhf=NULL;}
    if(b->status){WdfRegistryClose(b->status);b->status=NULL;}
}
static NTSTATUS AddWorker(WDFDRIVER driver,PWDFDEVICE_INIT init){
    UNREFERENCED_PARAMETER(driver);
    WCHAR ids[256]={0};
    ULONG bytes=0;
    NTSTATUS q=WdfFdoInitQueryProperty(init,DevicePropertyHardwareID,sizeof(ids),ids,&bytes);
    R7Trace(L"T2_QueryIdStatus",(ULONG)q);R7Trace(L"T2_QueryIdBytes",bytes);
    if(!NT_SUCCESS(q)||bytes<sizeof(TARGET_ID)||bytes>sizeof(ids)||bytes%sizeof(WCHAR))return STATUS_NO_SUCH_DEVICE;
    BOOLEAN match=FALSE;
    for(ULONG i=0;i+RTL_NUMBER_OF(TARGET_ID)<=bytes/sizeof(WCHAR);i++) {
        if((i==0||!ids[i-1])&&RtlCompareMemory(&ids[i],TARGET_ID,sizeof(TARGET_ID))==sizeof(TARGET_ID)){match=TRUE;break;}
    }
    R7Trace(L"T2_IdMatch",match?1u:0u);
    if(!match)return STATUS_NO_SUCH_DEVICE;
    WDF_FDO_EVENT_CALLBACKS fdo;WDF_FDO_EVENT_CALLBACKS_INIT(&fdo);
    fdo.EvtDeviceFilterRemoveResourceRequirements=FilterRemove;
    fdo.EvtDeviceFilterAddResourceRequirements=Need;
    fdo.EvtDeviceRemoveAddedResources=RemoveAdded;
    WdfFdoInitSetEventCallbacks(init,&fdo);
    R7Trace(L"T2_ResourceCallbackTrioSet",1);
    WDF_PNPPOWER_EVENT_CALLBACKS power;WDF_PNPPOWER_EVENT_CALLBACKS_INIT(&power);
    power.EvtDevicePrepareHardware=Prepare;power.EvtDeviceReleaseHardware=Release;
    power.EvtDeviceD0Entry=Start;power.EvtDeviceD0Exit=Stop;
    WdfDeviceInitSetPnpPowerEventCallbacks(init,&power);
    R7Trace(L"T2_PnpPowerCallbackSet",1);
    WDF_OBJECT_ATTRIBUTES opt;WDF_OBJECT_ATTRIBUTES_INIT_CONTEXT_TYPE(&opt,Board);
    opt.EvtCleanupCallback=Cleanup;opt.ExecutionLevel=WdfExecutionLevelPassive;
    WDFDEVICE d;
    NTSTATUS s=WdfDeviceCreate(&init,&opt,&d);R7Trace(L"T3_WdfDeviceCreateStatus",(ULONG)s);if(!NT_SUCCESS(s))return s;R7Trace(L"T3_DeviceCreated",1);
    Board *b=GetBoard(d);
    s=WdfDeviceOpenRegistryKey(d,PLUGPLAY_REGKEY_DEVICE,KEY_SET_VALUE,WDF_NO_OBJECT_ATTRIBUTES,&b->status);
    R7Trace(L"T3_OpenStatusKeyStatus",(ULONG)s);
    if(!NT_SUCCESS(s))return s;
    WDF_TIMER_CONFIG tick;WDF_TIMER_CONFIG_INIT(&tick,Tick);tick.AutomaticSerialization=FALSE;
    WDF_OBJECT_ATTRIBUTES_INIT(&opt);opt.ParentObject=d;opt.ExecutionLevel=WdfExecutionLevelPassive;
    s=WdfTimerCreate(&tick,&opt,&b->timer);R7Trace(L"T3_WdfTimerCreateStatus",(ULONG)s);if(!NT_SUCCESS(s))return s;
    VHF_CONFIG h;VHF_CONFIG_INIT(&h,WdfDeviceWdmGetDeviceObject(d),(USHORT)sizeof(descriptor),descriptor);
    s=VhfCreate(&h,&b->vhf);R7Trace(L"T3_VhfCreateStatus",(ULONG)s);if(!NT_SUCCESS(s))return s;
    s=VhfStart(b->vhf);R7Trace(L"T3_VhfStartStatus",(ULONG)s);return s;
}
NTSTATUS Add(WDFDRIVER driver,PWDFDEVICE_INIT init){
    NTSTATUS s;
    R7Trace(L"T2_AddEntered",1);
    s=AddWorker(driver,init);
    R7Trace(L"T2_AddStatus",(ULONG)s);
    return s;
}
NTSTATUS DriverEntry(PDRIVER_OBJECT driver,PUNICODE_STRING key){
    WDF_DRIVER_CONFIG cfg;WDF_DRIVER_CONFIG_INIT(&cfg,Add);
    R7Trace(L"T0_DriverEntry",1);
    NTSTATUS s=WdfDriverCreate(driver,key,WDF_NO_OBJECT_ATTRIBUTES,&cfg,WDF_NO_HANDLE);
    R7Trace(L"T1_WdfCreateStatus",(ULONG)s);if(NT_SUCCESS(s))R7Trace(L"T1_WdfCreated",1);
    return s;
}

