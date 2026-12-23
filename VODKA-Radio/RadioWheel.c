// VODKA v0.8.1. Choose the D-pad direction once per top-row 1 press.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>
#include <ctype.h>
#include <stdbool.h>
typedef struct {int prev,next;bool nativeOne,light;} Keys;
static bool readmap(const wchar_t *base,Keys *k){
    wchar_t path[1024]; char line[512]; unsigned have=0;
    if(swprintf(path,1024,L"%ls\\bindings.ini",base)<0)return false;
    FILE *file=_wfopen(path,L"rb"); if(!file)return false;
    while(fgets(line,sizeof(line),file)){
        line[strcspn(line,"#;\r\n")]=0;
        char s[512];int j=0;
        for(int i=0;line[i];i++)if(!isspace((unsigned char)line[i]))s[j++]=toupper((unsigned char)line[i]);
        s[j]=0;
        if(!strcmp(s,"DPADLEFT=LEFT,1")||!strcmp(s,"DPADLEFT=1,LEFT"))have|=1;
        if(!strcmp(s,"DPADLEFT=LEFT"))have|=32;
        if(!strcmp(s,"DPADUP=UP"))have|=64;
        if(!strcmp(s,"LT=MOUSE2"))have|=128;
        if(!strcmp(s,"LB=TAB"))have|=2;
        // Mouse5 may be assigned to the horn. Only Q is used by this tool.
        if(!strcmp(s,"RB=Q")||!strcmp(s,"RB=Q,MOUSE5")||!strcmp(s,"RB=MOUSE5,Q"))have|=4;
        if(!strcmp(s,"LOOKUP=I"))have|=8;
        if(!strcmp(s,"LOOKDOWN=K"))have|=16;
    }
    fclose(file);
    // Old profiles still have a native 1 alias. Do not send a second direction.
    *k=(Keys){VK_TAB,'Q',(have&1)!=0,(have&192)==192 && !(have&1)};
    return (have&30)==30 && ((have&33)==1 || (have&33)==32);
}
enum Mode { NONE, RADIO, FLASH };
typedef struct {enum Mode mode;DWORD began;int output;} Route;
static Route choose(Keys k,bool aiming,bool modified,bool firing,DWORD now){
    if(modified)return (Route){0};
    if(aiming)return k.light?(Route){FLASH,now,VK_UP}:(Route){0};
    if(firing)return (Route){0};
    return (Route){RADIO,now,k.nativeOne?0:VK_LEFT};
}
static bool releaseKey(Route r,bool one,bool aiming,bool modified,DWORD now){
    if(!r.output)return false;
    if(modified)return true;
    if(r.output==VK_UP)return !aiming || now-r.began>=110;
    return !one;
}
static DWORD scanFlags(int vk,bool up){
    return KEYEVENTF_SCANCODE | ((vk==VK_UP||vk==VK_LEFT)?KEYEVENTF_EXTENDEDKEY:0)
        | (up?KEYEVENTF_KEYUP:0);
}
typedef struct {
    int rem; unsigned mask; int key[16]; unsigned count;
    unsigned sampled,covered,waitingUp;
    DWORD lastPoll[2];
    unsigned clicks[2],fallback,sent,dropped;
} Gestures;
static void push(Gestures *g,int key){
    if(g->count<16)g->key[g->count++]=key;
    else g->dropped++;
}
static void page(Gestures *g,Keys k,unsigned side){
    push(g,side?k.next:k.prev);
    g->clicks[side]++;
}
// The game may consume mouse input without posting a matching window message.
// Reconcile both buttons while the radio owns 1. Never repeat a held press.
static void sample(Gestures *g,Keys k,unsigned buttons,DWORD now){
    unsigned edges=buttons & ~g->sampled & ~g->mask;
    g->sampled=buttons;
    g->mask&=buttons;
    for(unsigned side=0;side<2;side++){
        unsigned bit=1u<<side;
        if(edges&bit){
            page(g,k,side);
            g->lastPoll[side]=now;
            g->covered|=bit;
            g->fallback++;
        }
    }
}
static bool gestureAt(Gestures *g, Keys k, bool ready, UINT msg,int delta,DWORD when){
    if(msg==WM_LBUTTONUP || msg==WM_RBUTTONUP){
        unsigned bit=msg==WM_LBUTTONUP?1:2;
        bool ours=(g->waitingUp&bit)!=0;
        g->mask&=~bit;g->waitingUp&=~bit;
        return ours;
    }
    if(!ready)return false;
    if(msg==WM_MOUSEWHEEL){
        if((g->rem<0 && delta>0)||(g->rem>0 && delta<0))g->rem=0;
        g->rem+=delta;
        while(g->rem>=120 || g->rem<=-120){push(g,g->rem>0?'I':'K');g->rem+=g->rem>0?-120:120;}
        return true;
    }
    if(msg==WM_LBUTTONDOWN||msg==WM_RBUTTONDOWN||msg==WM_LBUTTONDBLCLK||msg==WM_RBUTTONDBLCLK){
        unsigned side=(msg==WM_LBUTTONDOWN||msg==WM_LBUTTONDBLCLK)?0:1;
        unsigned bit=1u<<side;
        // MSG.time is the original input time, even if the pump stalls.
        bool polled=(g->covered&bit) && (LONG)(when-g->lastPoll[side])<=0;
        if(!polled && !(g->mask&bit))page(g,k,side);
        if(!polled)g->mask|=bit;
        g->waitingUp|=bit;
        return true;
    }
    return false;
}
static bool armed(bool one,bool modified,bool startedWithMouse,DWORD age){
    return one&&!modified&&!startedWithMouse&&age>=450;
}
static bool canIdle(Route r,bool one,bool was,bool hooked,int down){
    return !one && !was && !hooked && !down && !r.output && r.mode==NONE;
}
#ifdef OFFLINE
#define gesture(g,k,r,m,d) gestureAt(g,k,r,m,d,0)
#undef assert
#define assert(x) do {if(!(x)){fprintf(stderr,"Failed on line %d: %s\n",__LINE__,#x);return 1;}} while(0)
int wmain(int argc,wchar_t **argv){
    Keys k;Gestures g={0};
    assert(argc==2 || argc==3);
    if(argc==3 && !wcscmp(argv[2],L"reject")){
        assert(!readmap(argv[1],&k));
        puts("PASS unsupported bindings retained");
        return 0;
    }
    assert(readmap(argv[1],&k));
    if(argc==3 && !wcscmp(argv[2],L"legacy")){
        assert(k.nativeOne && !k.light && !choose(k,false,false,false,0).output);
        puts("PASS legacy profile: no duplicate D-pad event");
        return 0;
    }
    if(argc==3 && !wcscmp(argv[2],L"radio-only")){
        assert(!k.light && !choose(k,true,false,false,0).output);
        assert(choose(k,false,false,false,0).output==VK_LEFT);
        puts("PASS no flashlight on mismatched aim/up bindings");
        return 0;
    }
    Route f=choose(k,true,false,false,100);
    Route none={0};
    assert(canIdle(none,false,false,false,0));
    assert(!canIdle(none,true,false,false,0) && !canIdle(none,false,true,false,0));
    assert(!canIdle(none,false,false,true,0) && !canIdle(none,false,false,false,'I'));
    assert(!canIdle(f,false,false,false,0));
    assert(!canIdle(((Route){NONE,100,VK_UP}),false,false,false,0));
    assert(f.mode==FLASH && f.output==VK_UP);
    assert(!releaseKey(f,false,true,false,115)); // quick tap still reaches the game
    assert(releaseKey(f,true,true,false,210) && releaseKey(f,true,false,false,120));
    assert(releaseKey(f,true,true,true,130));
    assert(choose(k,true,true,false,0).mode==NONE);
    assert(!choose(k,false,false,true,0).output);
    assert(scanFlags(VK_UP,false)==9 && scanFlags(VK_LEFT,true)==11 && scanFlags('Q',false)==8);
    Route r=choose(k,false,false,false,500);
    assert(r.mode==RADIO && r.output==VK_LEFT);
    assert(!releaseKey(r,true,true,false,1250) && releaseKey(r,false,true,false,1270));
    assert(!armed(true,false,f.mode!=RADIO,900));
    assert(!armed(true,false,false,449)&&armed(true,false,false,450));
    assert(!armed(false,false,false,999)&&!armed(true,true,false,999)&&!armed(true,false,true,999));
    assert(!gesture(&g,k,false,WM_MOUSEWHEEL,120)&&!gesture(&g,k,true,WM_KEYDOWN,'1'));
    assert(!gesture(&g,k,true,WM_KEYDOWN,'H')&&!gesture(&g,k,true,WM_KEYDOWN,VK_F4));
    assert(gesture(&g,k,true,WM_MOUSEWHEEL,60)&&!g.count);
    assert(gesture(&g,k,true,WM_MOUSEWHEEL,60)&&gesture(&g,k,true,WM_MOUSEWHEEL,-120));
    assert(gesture(&g,k,true,WM_LBUTTONDOWN,0)&&gesture(&g,k,false,WM_LBUTTONUP,0));
    assert(gesture(&g,k,true,WM_RBUTTONDOWN,0)&&gesture(&g,k,true,WM_RBUTTONUP,0));
    assert(g.count==4 && g.key[0]=='I' && g.key[1]=='K' && g.key[2]==9 && g.key[3]=='Q');
    g=(Gestures){0};
    sample(&g,k,1,100);
    sample(&g,k,1,150);
    sample(&g,k,0,190);
    assert(gestureAt(&g,k,true,WM_LBUTTONDOWN,0,99));
    assert(gestureAt(&g,k,true,WM_LBUTTONUP,0,189));
    assert(g.count==1 && g.fallback==1);
    assert(gestureAt(&g,k,true,WM_RBUTTONDOWN,0,201));
    sample(&g,k,2,206);
    sample(&g,k,0,210);
    assert(gestureAt(&g,k,true,WM_RBUTTONDBLCLK,0,256));
    sample(&g,k,2,260);
    assert(g.count==3 && g.key[1]=='Q' && g.key[2]=='Q');
    puts("PASS aim+1, short tap, aim release, extended arrows, radio hold/click/wheel, modifiers");
    return 0;
}
#else
// Only consume mouse messages from our own foreground game thread. No global input hook.
static void status(const wchar_t *base,const char *text){
    wchar_t path[1024];
    if(swprintf(path,1024,L"%ls\\logs\\radio-status.txt",base)<0)return;
    FILE *file=_wfopen(path,L"wb");
    if(file){fprintf(file,"%s\r\n",text);fclose(file);}
}
static SRWLOCK lock=SRWLOCK_INIT;
static HWND target;
static Keys map;
static Gestures queue;
static bool active;
static bool held(int vk){return GetAsyncKeyState(vk)<0;}
static bool modkey(bool radioHeld){
    // Shift is the game's A button. Once 1 owns the radio, let A reach
    // the game without dropping D-pad Left or cancelling station controls.
    return (!radioHeld&&held(VK_SHIFT))||held(VK_CONTROL)||held(VK_MENU)||held(VK_LWIN)||held(VK_RWIN);
}
static LRESULT CALLBACK messages(int code,WPARAM removed,LPARAM param){
    if(code==HC_ACTION && removed==PM_REMOVE){
        MSG *msg=(MSG*)param;
        if(msg->message>=WM_MOUSEFIRST && msg->message<=WM_MOUSELAST && msg->message!=WM_MOUSEMOVE){
            AcquireSRWLockExclusive(&lock);
            if(msg->hwnd==target && target==GetForegroundWindow() &&
                gestureAt(&queue,map,active && held('1')&&!modkey(true),msg->message,GET_WHEEL_DELTA_WPARAM(msg->wParam),msg->time)){
                msg->message=WM_NULL;msg->wParam=0;msg->lParam=0;
            }
            ReleaseSRWLockExclusive(&lock);
        }
    }
    return CallNextHookEx(NULL,code,removed,param);
}
static bool send(int vk,bool up){
    INPUT in={0};in.type=INPUT_KEYBOARD;
    in.ki.wScan=(WORD)(MapVirtualKeyW(vk,MAPVK_VK_TO_VSC_EX)&0xff);
    in.ki.dwFlags=scanFlags(vk,up);
    return SendInput(1,&in,sizeof(in))==1;
}
static DWORD WINAPI worker(void *p){
    (void)p;
    wchar_t base[960];DWORD len=GetModuleFileNameW(NULL,base,960);
    if(!len||len>=960)return 0;
    wchar_t *leaf=wcsrchr(base,L'\\');
    if(!leaf||_wcsicmp(leaf+1,L"vodka.exe"))return 0; *leaf=0;
    status(base,"Loaded. Aim + 1 for weapon light. Hold 1 for radio, Shift to toggle.");
    int previous_status=0;
    HHOOK hook=NULL;
    DWORD last=0; int down=0; bool was=false;
    Route route={0};
    for(;;){
        HWND fg=GetForegroundWindow(); DWORD pid=0; DWORD tid=GetWindowThreadProcessId(fg,&pid);
        RECT rect={0};
        bool local=fg&&tid && pid==GetCurrentProcessId() && GetClientRect(fg,&rect) && rect.right>=640 && rect.bottom>=360;
        if(!local||fg!=target){
            if(hook){UnhookWindowsHookEx(hook);hook=NULL;}
            if(down){send(down,true);down=0;}
            if(route.output)send(route.output,true);
            route=(Route){0};
            AcquireSRWLockExclusive(&lock);active=false;target=local?fg:NULL;queue=(Gestures){0};ReleaseSRWLockExclusive(&lock);
            was=local&&held('1'); if(!local){Sleep(50);continue;}
        }
        bool one=held('1');
        // A delayed flashlight release or an outstanding station key still needs servicing.
        if(canIdle(route,one,was,hook!=NULL,down)){Sleep(5);continue;}
        DWORD now=GetTickCount();bool aim=held(VK_RBUTTON);
        bool modified=modkey(route.mode==RADIO || route.output==VK_LEFT);
        if(releaseKey(route,one,aim,modified,now) || (one&&!was&&route.output)){
            if(!send(route.output,true)){Sleep(5);continue;}
            route.output=0;
        }
        if(!one||modified)route.mode=NONE;
        if(one&&!was){
            Keys current;
            if(!modified && readmap(base,&current)){
                route=choose(current,aim,modified,held(VK_LBUTTON),now);
                if(route.output){
                    int vk=route.output;
                    if(GetForegroundWindow()!=fg || held(vk) || (vk==VK_UP&&!held(VK_RBUTTON))){
                        route=(Route){0};
                    }else if(!send(vk,false)){
                        route=(Route){0};
                        status(base,"Windows declined the D-pad key press.");
                        previous_status=5;
                    }else if(route.mode==FLASH && previous_status!=4){
                        status(base,"Aim + 1: sent DpadUp for weapon flashlight.");
                        previous_status=4;
                    }
                }
            }else {
                route=(Route){0};
                if(!modified && previous_status!=3){
                    status(base,"Unsupported bindings. Native input retained.");
                    previous_status=3;
                }
            }
            if(route.mode==RADIO){
                AcquireSRWLockExclusive(&lock);
                map=current;queue=(Gestures){0};
                ReleaseSRWLockExclusive(&lock);
                if(!hook)hook=SetWindowsHookExW(WH_GETMESSAGE,messages,NULL,tid);
                if(!hook)route.mode=NONE;
                int state=hook?1:2;
                if(state!=previous_status){
                    status(base,hook?"Ready. Game controls matched. Game window mouse handling active.":"Game window mouse handling unavailable. Native input retained.");
                    previous_status=state;
                }
            }
        }
        was=one;
        bool ready=armed(one,modified,route.mode!=RADIO,now-route.began);
        if(down&&(!ready||now-last>=130)&&send(down,true)){down=0;last=now;}
        int next=0;
        char summary[192]={0};
        AcquireSRWLockExclusive(&lock);
        if(ready){
            unsigned buttons=(held(VK_LBUTTON)?1u:0u)|(held(VK_RBUTTON)?2u:0u);
            if(!active)queue.sampled=buttons; // already held before the radio was armed
            sample(&queue,map,buttons,now);
        }else if(active){
            snprintf(summary,sizeof(summary),
                "Radio closed. Left=%u Right=%u Polled=%u Sent=%u Unsent=%u",
                queue.clicks[0],queue.clicks[1],queue.fallback,queue.sent,queue.dropped+queue.count);
            queue=(Gestures){0};
        }
        active=ready;
        if(!ready){queue.rem=0;queue.count=0;}
        else if(!down && now-last>=70 && queue.count)next=queue.key[0];
        ReleaseSRWLockExclusive(&lock);
        if(!one&&hook){UnhookWindowsHookEx(hook);hook=NULL;}
        if(summary[0]){status(base,summary);previous_status=0;}
        if(next&&GetForegroundWindow()==fg&&held('1')&&!modkey(true)&&!held(next)&&send(next,false)){
            down=next;last=now;
            AcquireSRWLockExclusive(&lock);
            queue.sent++;queue.count--;
            memmove(queue.key,queue.key+1,sizeof(int)*queue.count);
            ReleaseSRWLockExclusive(&lock);
        }
        Sleep(5);
    }
}
BOOL WINAPI DllMain(HINSTANCE instance,DWORD why,LPVOID data){
    (void)data;
    if(why==DLL_PROCESS_ATTACH){
        DisableThreadLibraryCalls(instance);
        HANDLE h=CreateThread(NULL,0,worker,NULL,0,NULL);
        if(h)CloseHandle(h);
    }
    return TRUE;
}
#endif
