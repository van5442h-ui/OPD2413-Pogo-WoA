#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#define _WIN32_WINNT 0x0a00
#include <windows.h>
#include <string.h>
/* Never request COM objects from Explorer. Only read the published desktop IDs. */
static const WCHAR root[]=L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\VirtualDesktops";
typedef struct {DWORD count,position;GUID current;} State;
static State parse(const GUID *ids,DWORD bytes,const GUID *cur){
    State result={0};
    GUID zero={0};
    if(!bytes||bytes%sizeof(GUID)||!memcmp(cur,&zero,sizeof(zero)))return result;
    DWORD n=bytes/sizeof(GUID);
    for(DWORD i=0;i<n;i++){
        if(!memcmp(&ids[i],&zero,sizeof(zero)))return (State){0};
        for(DWORD j=0;j<i;j++)if(!memcmp(&ids[i],&ids[j],sizeof(GUID)))return (State){0};
        if(!memcmp(&ids[i],cur,sizeof(GUID)))result.position=i+1;
    }
    if(result.position){result.current=*cur;result.count=n;}
    return result;
}
static State sampleDesktop(void){
    GUID ids[256],cur={0};
    DWORD bytes=sizeof(ids),size=sizeof(cur);
    LONG a=RegGetValueW(HKEY_CURRENT_USER,root,L"VirtualDesktopIDs",RRF_RT_REG_BINARY,NULL,ids,&bytes);
    LONG b=RegGetValueW(HKEY_CURRENT_USER,root,L"CurrentVirtualDesktop",RRF_RT_REG_BINARY,NULL,&cur,&size);
    if(a==ERROR_SUCCESS&&b==ERROR_SUCCESS&&size==sizeof(cur))return parse(ids,bytes,&cur);
    /* The initial one-desktop setup here had no ID values and only one entry. */
    if(a==ERROR_FILE_NOT_FOUND&&b==ERROR_FILE_NOT_FOUND){
        HKEY key=NULL;DWORD n=0;
        if(RegOpenKeyExW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\VirtualDesktops\\Desktops",0,KEY_READ,&key)==ERROR_SUCCESS){
            LONG status=RegQueryInfoKeyW(key,NULL,NULL,NULL,&n,NULL,NULL,NULL,NULL,NULL,NULL,NULL);
            RegCloseKey(key);
            if(status==ERROR_SUCCESS&&n==1)return (State){1,1,{0}};
        }
    }
    return (State){0};
}
static BOOL atEnd(State a,State b){
    return a.position&&a.count==a.position&&a.count==b.count&&a.position==b.position&&!memcmp(&a.current,&b.current,sizeof(GUID));
}
static DWORD shellPid(void){
    HWND shell=GetShellWindow();
    DWORD pid=0;
    if(shell)GetWindowThreadProcessId(shell,&pid);
    return pid;
}
static BOOL selftest(void){
    GUID ids[3]={{1,0,0,{0}},{2,0,0,{0}},{3,0,0,{0}}};
    State only=parse(ids,16,&ids[0]),first=parse(ids,32,&ids[0]),last=parse(ids,32,&ids[1]),third=parse(ids,48,&ids[2]);
    if(!atEnd(only,only)||atEnd(first,first)||!atEnd(last,last)||!atEnd(third,third)||atEnd(last,third))return FALSE;
    if(parse(ids,15,&ids[0]).count||parse(ids,32,&ids[2]).count)return FALSE;
    ids[0]=ids[1];return !parse(ids,48,&ids[2]).count;
}
typedef struct {DWORD stamp,dir;} Swipe;
static Swipe sample(HKEY key){
    Swipe r={0};DWORD n=sizeof(r),type=0;
    if(RegQueryValueExW(key,L"PogoDesktopSwipe",NULL,&type,(BYTE*)&r,&n)!=ERROR_SUCCESS||
            type!=REG_BINARY||n!=sizeof(r))return (Swipe){0};
    return r;
}
static WORD action(DWORD dir,BOOL end){
    return dir==1?(end?'D':VK_RIGHT):dir==2?VK_LEFT:0;
}
static BOOL recent(DWORD now,DWORD stamp){
    LONG age=(LONG)(now-stamp);
    return age>=-50&&age<800;
}
static BOOL clean(void){
    const int mods[]={VK_SHIFT,VK_MENU,VK_CONTROL,VK_LWIN,VK_RWIN};
    for(int i=0;i<5;i++)if(GetAsyncKeyState(mods[i])&0x8000)return FALSE;
    HDESK input=OpenInputDesktop(0,FALSE,DESKTOP_READOBJECTS);
    if(!input)return FALSE;
    WCHAR name[64];DWORD needed=0;
    BOOL ok=GetUserObjectInformationW(input,UOI_NAME,name,sizeof(name),&needed)&&!lstrcmpiW(name,L"Default");
    CloseDesktop(input);
    return ok;
}
static BOOL emit(WORD key){
    if(!key||!clean())return FALSE;
    INPUT v[6]={0}; WORD k[]={VK_LWIN,VK_LCONTROL,key,key,VK_LCONTROL,VK_LWIN};
    for(int i=0;i<6;i++){
        v[i].type=INPUT_KEYBOARD;v[i].ki.wVk=k[i];
        if(k[i]==VK_LWIN||k[i]==VK_LEFT||k[i]==VK_RIGHT)v[i].ki.dwFlags=KEYEVENTF_EXTENDEDKEY;
        if(i>=3)v[i].ki.dwFlags|=KEYEVENTF_KEYUP;
    }
    UINT sent=SendInput(6,v,sizeof(INPUT));
    if(sent&&sent<6)SendInput(3,v+3,sizeof(INPUT));
    return sent==6;
}
static int run(void){
    HANDLE mutex=CreateMutexW(NULL,FALSE,L"Local\\OPD2413_R10_Desktop");
    if(!mutex||GetLastError()==ERROR_ALREADY_EXISTS)return 1;
    HANDLE change=CreateEventW(NULL,FALSE,FALSE,NULL);
    if(!change)return 2;
    DWORD last=0,owner=shellPid(),created=0;
    BOOL acted=FALSE,createdOnce=FALSE;
    for(;;){
        HKEY key=NULL;
        if(RegOpenKeyExW(HKEY_LOCAL_MACHINE,L"SYSTEM\\CurrentControlSet\\Enum\\ACPI\\ERKB8750\\0\\Device Parameters",
                         0,KEY_NOTIFY|KEY_QUERY_VALUE,&key)!=ERROR_SUCCESS){Sleep(5000);continue;}
        Swipe prev=sample(key);
        while(RegNotifyChangeKeyValue(key,FALSE,REG_NOTIFY_CHANGE_LAST_SET,change,TRUE)==ERROR_SUCCESS){
            Swipe cur=sample(key);
            if(cur.stamp!=prev.stamp||cur.dir!=prev.dir){
                prev=cur;
                DWORD now=GetTickCount();
                DWORD pid=shellPid();
                if(!pid||owner!=pid){
                    owner=pid;last=now;acted=TRUE;
                }else if(cur.dir>=1&&cur.dir<=2&&recent(now,cur.stamp)&&(!acted||now-last>=620)&&clean()){
                    BOOL end=FALSE;
                    if(cur.dir==1){
                        State a=sampleDesktop();
                        Sleep(35);
                        State b=sampleDesktop();
                        end=atEnd(a,b);
                    }
                    DWORD then=GetTickCount();
                    if(pid==shellPid()&&recent(then,cur.stamp)&&
                       !(end&&createdOnce&&then-created<1200)&&emit(action(cur.dir,end))){
                        acted=TRUE;last=then;
                        if(end){createdOnce=TRUE;created=then;}
                    }
                }
            }
            if(WaitForSingleObject(change,INFINITE)!=WAIT_OBJECT_0)break;
        }
        RegCloseKey(key);Sleep(1500);
    }
}
int WINAPI WinMain(HINSTANCE h,HINSTANCE prev,LPSTR arg,int show){
    (void)h;(void)prev;(void)show;
    while(*arg==' '||*arg=='\t')arg++;
    size_t len=strlen(arg);
    while(len&&(arg[len-1]==' '||arg[len-1]=='\t'))arg[--len]=0;
    if(*arg&&strcmp(arg,"--test")&&strcmp(arg,"--count")&&strcmp(arg,"--last"))return 254;
    if(!strcmp(arg,"--test"))return !(selftest()&&recent(5,0xfffffff0)&&recent(50,58)&&!recent(900,0)&&action(1,TRUE)=='D'&&action(1,FALSE)==VK_RIGHT&&action(2,TRUE)==VK_LEFT&&action(2,FALSE)==VK_LEFT&&!action(0,1));
    if(!strcmp(arg,"--count"))return (int)sampleDesktop().count;
    if(!strcmp(arg,"--last")){
        State s=sampleDesktop();
        return atEnd(s,s)?1:0;
    }
    return run();
}
