// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// The VODKA monitor samples only the two configured arrows, only while
// the car menu is open. The script callback alone operates game objects.
enum { TAP_SLOTS=8, TAP_WAIT=65, TAP_EXPIRE=250, TAP_ECHO=100 };
typedef struct {uint32_t session,at,key;} PageTap;
static struct {
    volatile LONG session,read,write;
    PageTap ring[TAP_SLOTS];
} pageInput;
static bool page_bindings(FILE *f){
    bool enabled=false,up=false,dn=false;
    char line[512],name[40],value[80];
    while(fgets(line,sizeof line,f)){
        if(sscanf(line," %39[^= \t] = %79s",name,value)!=2)continue;
        if(!_stricmp(name,"Enabled"))enabled=!strcmp(value,"1");
        if(!_stricmp(name,"DpadUp"))up=!_stricmp(value,"Up");
        if(!_stricmp(name,"DpadDown"))dn=!_stricmp(value,"Down");
    }
    return enabled && up && dn;
}
static bool use_page_keys(void){
    wchar_t path[1100];
    DWORD n=GetEnvironmentVariableW(L"MEDITATION_TEST_DIR",path,ARRAYSIZE(path));
    if(!n){
        n=GetModuleFileNameW(NULL,path,ARRAYSIZE(path));
        if(!n || n>=ARRAYSIZE(path))return false;
        wchar_t *leaf=wcsrchr(path,L'\\');
        if(!leaf)return false;
        n=(DWORD)(leaf-path);path[n]=0;
    }
    if(n>1050 || cfg.key==VK_UP || cfg.key==VK_DOWN)return false;
    wcscat(path,L"\\bindings.ini");
    FILE *f=_wfopen(path,L"rb");
    if(!f)return false;
    bool ok=page_bindings(f);fclose(f);return ok;
}
static void sample_page_keys(uint32_t session,unsigned keys,uint32_t now){
    static uint32_t priorSession;
    static unsigned prior;
    unsigned pressed=keys&~prior;
    prior=keys;
    if(priorSession!=session){priorSession=session;return;}
    if(!session || keys==3 || !pressed)return;
    LONG i=pageInput.write,next=(i+1)%TAP_SLOTS;
    if(next==InterlockedCompareExchange(&pageInput.read,0,0))return;
    pageInput.ring[i]=(PageTap){session,now,pressed};
    InterlockedExchange(&pageInput.write,next);
}
#ifndef MED_TEST
static void monitor_page_keys(bool blocked,uint32_t now){
    static uint32_t prior;
    static bool mapped;
    uint32_t session=blocked?0:(uint32_t)InterlockedCompareExchange(&pageInput.session,0,0);
    if(session && session!=prior)mapped=use_page_keys();
    prior=session;
    unsigned keys=session && mapped ? (unsigned)down(VK_UP)|((unsigned)down(VK_DOWN)<<1) : 0;
    sample_page_keys(session,keys,now);
}
#endif
typedef struct {uint32_t session,lastNative,lastAt,echo,echoAt;} PageKeys;
static void begin_page_keys(PageKeys *p){
    static uint32_t sequence;
    if(!++sequence)sequence++;
    p->session=sequence;
    InterlockedExchange(&pageInput.read,InterlockedCompareExchange(&pageInput.write,0,0));
    InterlockedExchange(&pageInput.session,(LONG)sequence);
}
static void end_page_keys(void){InterlockedExchange(&pageInput.session,0);}
// Give the mapped PAD edge first refusal. A short keyboard tap entirely
// between callbacks can then move a label, never accept a sleep request.
static unsigned page_direction(PageKeys *p,unsigned native,uint32_t now,bool cancel){
    LONG i=pageInput.read;
    LONG end=InterlockedCompareExchange(&pageInput.write,0,0);
    if(cancel){InterlockedExchange(&pageInput.read,end);p->echo=0;return 0;}
    while(i!=end){
        PageTap tap=pageInput.ring[i];
        int32_t age=(int32_t)(now-tap.at);
        if(tap.session==p->session && age<=TAP_EXPIRE){
            if(native==tap.key){
                InterlockedExchange(&pageInput.read,(i+1)%TAP_SLOTS);
                p->echo=0;p->lastNative=0;
                return native;
            }
            if(p->lastNative==tap.key && (int32_t)(tap.at-p->lastAt)>=0 && tap.at-p->lastAt<32){
                p->lastNative=0;
            }else if(native || age<TAP_WAIT)break;
            else{
                InterlockedExchange(&pageInput.read,(i+1)%TAP_SLOTS);
                p->echo=tap.key;p->echoAt=now;
                event(tap.key==1?"Car sleep: short Up tap recovered.":"Car sleep: short Down tap recovered.");
                return tap.key;
            }
        }
        i=(i+1)%TAP_SLOTS;
        InterlockedExchange(&pageInput.read,i);
    }
    if(native){
        if(p->echo==native && now-p->echoAt<TAP_ECHO){p->echo=0;return 0;}
        p->lastNative=native;p->lastAt=now;
    }
    return native;
}
