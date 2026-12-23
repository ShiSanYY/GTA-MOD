// LMB 0.6.3. Aim and radio controls for the foreground game window only.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>
#include <ctype.h>
#include <stdbool.h>
// Secondary bindings. Keep the actual arrow keys and Space usable independently.
enum { PAD_X = VK_F13, PAD_LEFT = VK_F14, PAD_UP = VK_F15 };
typedef struct {int radio,prev,next,light,jump,aim;} Keys;
static char *trim(char *s){
    while(*s && isspace((unsigned char)*s))s++;
    size_t n=strlen(s);
    while(n && isspace((unsigned char)s[n-1]))s[--n]=0;
    return s;
}
static void parse(Keys *k,char *line){
    if(!strncmp(line,"\xef\xbb\xbf",3))line+=3;
    line[strcspn(line,"#;@")]=0;
    char *v=strchr(line,'='); if(!v)return;*v++=0;
    char *name=trim(line);v=trim(v);
    if((!_stricmp(name,"inherit_bindings") && !strcmp(v,"0")) ||
       (!_stricmp(name,"profile") && _stricmp(v,"custom") && _stricmp(v,"default"))) {*k=(Keys){0};return;}
    int *field=NULL;
    if(!_stricmp(name,"dpadleft")||!_stricmp(name,"dpad_left"))field=&k->radio;
    else if(!_stricmp(name,"dpadup")||!_stricmp(name,"dpad_up"))field=&k->light;
    else if(!_stricmp(name,"X")||!_stricmp(name,"jump"))field=&k->jump;
    else if(!_stricmp(name,"LT")||!_stricmp(name,"aim"))field=&k->aim;
    else if(!_stricmp(name,"LB")||!_stricmp(name,"weapon_wheel"))field=&k->prev;
    else if(!_stricmp(name,"RB")||!_stricmp(name,"cover"))field=&k->next;
    else return;
    *field=0;
    while(v){
        char *next=strchr(v,',');if(next)*next++=0;
        char *x=trim(v);
        if(field==&k->radio){if(!_stricmp(x,"0x7D"))*field=PAD_LEFT;}
        else if(field==&k->light){if(!_stricmp(x,"0x7E"))*field=PAD_UP;}
        else if(field==&k->jump){if(!_stricmp(x,"0x7C"))*field=PAD_X;}
        else if(field==&k->aim){if(!_stricmp(x,"Mouse2")||!_stricmp(x,"RMB"))*field=VK_RBUTTON;}
        else if(!*field){
            if(!_stricmp(x,"Tab"))*field=VK_TAB;
            else if(strlen(x)==1 && isalpha((unsigned char)*x))*field=toupper((unsigned char)*x);
        }
        v=next;
    }
}
static bool readmap(const wchar_t *base,Keys *k){
    *k=(Keys){0};wchar_t path[1024];char line[1024];
    for(int i=0;i<2;i++){
        if(swprintf(path,1024,L"%ls\\%ls",base,i?L"controls.ini":L"bindings.ini")<0)return false;
        FILE *f=_wfopen(path,L"rb");
        if(!f){if(!i)return false; continue;}
        while(fgets(line,sizeof(line),f))parse(k,line);
        fclose(f);
    }
    return k->radio && k->light && k->jump && k->aim && k->prev && k->next && k->prev!=k->next;
}
// Latch each key at press time. A station click must not turn into a flashlight
// press, and releasing aim first must not open the radio or start a jump.
typedef struct {bool one,x; int oneOut,xOut; DWORD oneAt,xAt;} Routes;
static unsigned route(Routes *r,Keys k,bool one,bool x,bool aim,bool block,DWORD now){
    bool radioWasHeld=r->one && r->oneOut==PAD_LEFT;
    // A quick tap must reach the next input sample even at low frame rates.
    // Stop as soon as aim ends, so the pulse cannot carry into normal play.
    if(!one){
        if(r->oneOut!=PAD_UP||now-r->oneAt>=65)r->oneOut=0;
    }else if(!r->one){
        r->oneAt=now;
        r->oneOut=block?0:(aim?k.light:k.radio);
    }
    if(!x){
        if(r->xOut!=PAD_LEFT||now-r->xAt>=65)r->xOut=0;
    }else if(!r->x){
        r->xAt=now;
        r->xOut=(block||radioWasHeld||r->oneOut==PAD_LEFT)?0:(aim?k.radio:k.jump);
    }
    if(r->oneOut==PAD_UP && (!aim||now-r->oneAt>=100))r->oneOut=0;
    if(r->xOut==PAD_LEFT && (!aim||now-r->xAt>=100))r->xOut=0;
    r->one=one;r->x=x;
    return (r->oneOut ? 1u<<(r->oneOut-PAD_X):0u) |
           (r->xOut ? 1u<<(r->xOut-PAD_X):0u);
}
typedef struct {int rem; unsigned mask; int key[8];unsigned count;} Gestures;
static void push(Gestures *g,int key){
    if(g->count<8)g->key[g->count++]=key;
}
static bool gesture(Gestures *g, Keys k, bool ready, UINT msg,int delta){
    if(msg==WM_LBUTTONUP || msg==WM_RBUTTONUP){
        unsigned bit=msg==WM_LBUTTONUP?1:2;
        bool ours=(g->mask&bit)!=0; g->mask&=~bit; return ours;
    }
    if(!ready)return false;
    if(msg==WM_MOUSEWHEEL){
        if((g->rem<0 && delta>0)||(g->rem>0 && delta<0))g->rem=0;
        g->rem+=delta;
        while(g->rem>=120 || g->rem<=-120){push(g,g->rem>0?'I':'K');g->rem+=g->rem>0?-120:120;}
        return true;
    }
    if(msg==WM_LBUTTONDOWN||msg==WM_RBUTTONDOWN||msg==WM_LBUTTONDBLCLK||msg==WM_RBUTTONDBLCLK){
        unsigned bit=msg==WM_LBUTTONDOWN||msg==WM_LBUTTONDBLCLK?1:2;
        if(!(g->mask&bit))push(g,bit==1?k.prev:k.next);
        g->mask|=bit;return true;
    }
    return false;
}
static bool armed(bool one,bool modified,bool startedWithMouse,DWORD age){
    return one&&!modified&&!startedWithMouse&&age>=450;
}
#ifdef OFFLINE
#undef assert
#define assert(x) do {if(!(x)){fprintf(stderr,"Failed on line %d: %s\n",__LINE__,#x);return 1;}} while(0)
int wmain(int argc,wchar_t **argv){
    Keys k;Gestures g={0};
    assert(argc==2 && readmap(argv[1],&k));
    assert(k.radio==PAD_LEFT&&k.light==PAD_UP&&k.jump==PAD_X&&k.aim==VK_RBUTTON&&k.prev==9&&k.next=='Q');
    Routes r={0};
    assert(route(&r,k,false,true,true,false,0)==2); // aim + X = left only
    assert(route(&r,k,false,true,true,false,110)==0);
    assert(route(&r,k,false,true,false,false,120)==0);
    assert(route(&r,k,true,false,true,false,130)==4); // aim + top-row 1 = up only
    assert(route(&r,k,true,false,false,false,160)==0);
    assert(route(&r,k,true,false,true,false,650)==0);
    assert(route(&r,k,false,false,false,false,660)==0);
    assert(route(&r,k,true,false,false,false,700)==2); // 1 = radio
    assert(route(&r,k,true,false,true,false,1200)==2); // station click
    assert(route(&r,k,false,true,false,false,1210)==0);
    assert(route(&r,k,false,false,false,false,1220)==0);
    assert(route(&r,k,false,true,false,false,1230)==1); // original X
    assert(route(&r,k,false,true,true,false,1400)==1);
    assert(route(&r,k,false,false,false,false,1410)==0);
    assert(route(&r,k,true,true,true,true,1500)==0);
    assert(route(&r,k,false,false,true,false,1600)==0);
    assert(route(&r,k,true,false,true,false,1610)==4);
    assert(route(&r,k,false,false,true,false,1620)==4);
    assert(route(&r,k,false,false,true,false,1675)==0);
    assert(route(&r,k,false,true,true,false,1710)==2);
    assert(route(&r,k,false,false,true,false,1720)==2);
    assert(route(&r,k,false,false,false,false,1725)==0);
    assert(!armed(true,false,false,449)&&armed(true,false,false,450));
    assert(!armed(false,false,false,999)&&!armed(true,true,false,999)&&!armed(true,false,true,999));
    assert(!gesture(&g,k,false,WM_MOUSEWHEEL,120)&&!gesture(&g,k,true,WM_KEYDOWN,'1'));
    assert(!gesture(&g,k,true,WM_KEYDOWN,'H')&&!gesture(&g,k,true,WM_KEYDOWN,VK_F4));
    assert(gesture(&g,k,true,WM_MOUSEWHEEL,60)&&!g.count);
    assert(gesture(&g,k,true,WM_MOUSEWHEEL,60)&&gesture(&g,k,true,WM_MOUSEWHEEL,-120));
    assert(gesture(&g,k,true,WM_LBUTTONDOWN,0)&&gesture(&g,k,false,WM_LBUTTONUP,0));
    assert(gesture(&g,k,true,WM_RBUTTONDOWN,0)&&gesture(&g,k,true,WM_RBUTTONUP,0));
    assert(g.count==4 && g.key[0]=='I' && g.key[1]=='K' && g.key[2]==9 && g.key[3]=='Q');
    char alt[]="cover = T, Mouse5",off[]="dpad_left = Left";
    parse(&k,alt);assert(k.next=='T');parse(&k,off);assert(!k.radio);
    puts("PASS: configured aim+X, aim+1, no repeat, aim release, ordinary X, radio hold, station clicks, scroll, modifiers, H/F4 untouched.");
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
static bool modkey(void){return held(VK_SHIFT)||held(VK_CONTROL)||held(VK_MENU)||held(VK_LWIN)||held(VK_RWIN);}
static LRESULT CALLBACK messages(int code,WPARAM removed,LPARAM param){
    if(code==HC_ACTION && removed==PM_REMOVE){
        MSG *msg=(MSG*)param;
        if(msg->message>=WM_MOUSEFIRST && msg->message<=WM_MOUSELAST && msg->message!=WM_MOUSEMOVE){
            AcquireSRWLockExclusive(&lock);
            if(msg->hwnd==target && target==GetForegroundWindow() &&
                gesture(&queue,map,active && held('1')&&!modkey(),msg->message,GET_WHEEL_DELTA_WPARAM(msg->wParam))){
                msg->message=WM_NULL;msg->wParam=0;msg->lParam=0;
            }
            ReleaseSRWLockExclusive(&lock);
        }
    }
    return CallNextHookEx(NULL,code,removed,param);
}
static bool send(int vk,bool up){
    INPUT in={0};in.type=INPUT_KEYBOARD;
    if(vk>=PAD_X && vk<=PAD_UP)in.ki.wVk=(WORD)vk;
    else {
        in.ki.wScan=(WORD)MapVirtualKeyW(vk,MAPVK_VK_TO_VSC);
        in.ki.dwFlags=KEYEVENTF_SCANCODE;
    }
    if(up)in.ki.dwFlags|=KEYEVENTF_KEYUP;
    return SendInput(1,&in,sizeof(in))==1;
}
static void output(HWND window,unsigned *pressed,unsigned desired){
    for(int i=0;i<3;i++){
        unsigned bit=1u<<i;
        if((*pressed&bit)&&!(desired&bit)&&send(PAD_X+i,true))*pressed&=~bit;
    }
    for(int i=0;i<3;i++){
        unsigned bit=1u<<i;
        if((desired&bit)&&!(*pressed&bit)&&window==GetForegroundWindow()&&
           !held(PAD_X+i)&&send(PAD_X+i,false))*pressed|=bit;
    }
}
static DWORD WINAPI worker(void *p){
    (void)p;
    wchar_t base[960];DWORD len=GetModuleFileNameW(NULL,base,960);
    if(!len||len>=960)return 0;
    wchar_t *leaf=wcsrchr(base,L'\\');
    if(!leaf||(_wcsicmp(leaf+1,L"larp.exe")&&_wcsicmp(leaf+1,L"larp-alderlake.exe")&&_wcsicmp(leaf+1,L"larp-znver5.exe")))return 0;
    *leaf=0;leaf=wcsrchr(base,L'\\');if(!leaf||_wcsicmp(leaf+1,L"bin"))return 0;*leaf=0;
    Keys keys;
    if(!readmap(base,&keys)){status(base,"Bindings changed. Aim and radio helper inactive.");return 0;}
    status(base,"Loaded. Aim: X shoulder, 1 flashlight. Hold 1 without aim: radio.");
    Routes r={0};unsigned pressed=0;
    int previous_status=0;
    HHOOK hook=NULL;
    DWORD began=0,last=0; int down=0; bool was=false,skip=false;
    for(;;){
        HWND fg=GetForegroundWindow(); DWORD pid=0; DWORD tid=GetWindowThreadProcessId(fg,&pid);
        RECT rect={0};
        bool local=fg&&tid && pid==GetCurrentProcessId() && GetClientRect(fg,&rect) && rect.right>=640 && rect.bottom>=360;
        if(!local||fg!=target){
            output(NULL,&pressed,0);
            r=(Routes){.one=local&&held('1'),.x=local&&held('X')};
            if(hook){UnhookWindowsHookEx(hook);hook=NULL;}
            if(down){send(down,true);down=0;}
            AcquireSRWLockExclusive(&lock);active=false;target=local?fg:NULL;queue=(Gestures){0};ReleaseSRWLockExclusive(&lock);
            was=false;skip=local&&held('1'); if(!local){Sleep(100);continue;}
        }
        DWORD now=GetTickCount();bool rawOne=held('1'),x=held('X');
        bool block=held(VK_MENU)||held(VK_LWIN)||held(VK_RWIN);
        unsigned wanted=route(&r,keys,rawOne,x,held(keys.aim),block,now);
        output(fg,&pressed,wanted);
        bool one=r.oneOut==PAD_LEFT;
        if(one&&!was){
            began=now;skip=skip||modkey()||held(VK_RBUTTON)||held(VK_LBUTTON);
            Keys current;
            if(!skip && readmap(base,&current)){
                AcquireSRWLockExclusive(&lock);map=current;ReleaseSRWLockExclusive(&lock);
                if(!hook)hook=SetWindowsHookExW(WH_GETMESSAGE,messages,NULL,tid);
                if(!hook)skip=true;
                int state=hook?1:2;
                if(state!=previous_status){
                    status(base,hook?"Ready. Game controls matched. Game window mouse handling active.":"Game window mouse handling unavailable. Native input retained.");
                    previous_status=state;
                }
            }else {
                if(!skip && previous_status!=3){
                    status(base,"Unsupported bindings. Native input retained.");
                    previous_status=3;
                }
                skip=true;
            }
        }
        if(!one)skip=false;
        was=one;
        bool ready=armed(one,modkey(),skip,now-began);
        if(down&&(!ready||now-last>=130)){send(down,true);down=0;last=now;}
        int next=0;
        AcquireSRWLockExclusive(&lock);
        active=ready;
        if(!ready){queue.rem=0;queue.count=0;}
        else if(!down && now-last>=35 && queue.count){
            next=queue.key[0];queue.count--;
            memmove(queue.key,queue.key+1,sizeof(int)*queue.count);
        }
        bool idle=!one && !queue.mask;
        ReleaseSRWLockExclusive(&lock);
        if(idle&&hook){UnhookWindowsHookEx(hook);hook=NULL;}
        if(next&&GetForegroundWindow()==fg&&held('1')&&!modkey()&&!held(next)&&send(next,false)){down=next;last=now;}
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
