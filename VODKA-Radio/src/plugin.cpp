// SPDX-License-Identifier: GPL-3.0-only
#define WIN32_LEAN_AND_MEAN
#include "../../DriverWheel/src/hud.hpp"
#include "input.hpp"
#include <initializer_list>
// VISE registration, HUD reader and vehicle control guards from DriverWheel.
#include <vise.h>
#include <vise_natives.hpp>
#include <stdio.h>
#include <string.h>
#include <ctype.h>

namespace {
using namespace vise::natives;
using U=uint32_t;
using W=uint64_t;
constexpr U hash(const char* p){
    U h=0;
    for(;*p;++p){
        h+=(*p>='A' && *p<='Z') ? *p+32 : *p;
        h+=h<<10;h^=h>>6;
    }
    h+=h<<3;h^=h>>11;return h+(h<<15);
}
constexpr U fire[]={hash("INPUT_VEH_ATTACK"),hash("INPUT_VEH_CAR_ATTACK"),hash("INPUT_VEH_BOAT_ATTACK")};
constexpr U aim[]={hash("INPUT_VEH_AIM"),hash("INPUT_VEH_CAR_AIM"),hash("INPUT_VEH_BOAT_AIM")};
struct Entity {
    W lo,hi;
    bool valid() const {return (lo|hi)!=0;}
    bool operator==(Entity b) const {return lo==b.lo && hi==b.hi;}
};
const vise_host_api_v1* api;
vise_handle_t ticket;
uintptr_t base;
template<size_t N> constexpr vise_str_view_t str(const char (&s)[N]){return {s,N-1};}
template<size_t N> void note(const char (&s)[N],vise_log_level_t level=VISE_LOG_INFO){
    api->log(api->ctx,level,str(s));
}
template<typename... T> bool invoke(W id,Entity& out,unsigned need,T... values){
    vise_native_ctx_v1 c{};
    c.size=sizeof c;
    ((c.args[c.arg_count++]=W(values)),...);
    if(api->invoke_native(api->ctx,id,&c)!=VISE_OK || c.return_count<need)return false;
    out={c.returns[0],c.returns[1]};
    return true;
}

using radio::Move;
constexpr U openMenuAction=hash("INPUT_VEH_OPEN_VEHICLE_MENU");
constexpr U lampAction=hash("INPUT_WEAPON_SPECIAL");
constexpr U direction[]={0,hash("INPUT_HUD_QUICK_SELECT_STICK_LEFT"),
    hash("INPUT_HUD_QUICK_SELECT_STICK_RIGHT"),hash("INPUT_HUD_QUICK_SELECT_STICK_UP"),
    hash("INPUT_HUD_QUICK_SELECT_STICK_DOWN")};
static_assert(direction[1]==0x7043ca3e && direction[2]==0x2ceb131b &&
              direction[3]==0x69cf4b1f && direction[4]==0x7e8db55c);
bool sendAction(U action){
    Entity result{};
    return invoke(PAD::SET_CONTROL_VALUE_NEXT_FRAME,result,1,0,action,0x3f800000u) && U(result.lo);
}
struct Owner {
    Entity ped{},car{};
    bool operator==(Owner other) const {return ped==other.ped && car==other.car;}
};
bool subject(Owner& who,bool foot){
    int32_t menu=1;
    Entity r{};
    if(api->is_menu_open(api->ctx,&menu)!=VISE_OK || menu ||
       !invoke(DLC::GET_IS_LOADING_SCREEN_ACTIVE,r,1)||U(r.lo) ||
       !invoke(STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS,r,1)||U(r.lo) ||
       !invoke(ANIMSCENE::_IS_CUTSCENE_PLAYING,r,1)||U(r.lo) ||
       !invoke(CAMERA::IS_SCREEN_FADED_IN,r,1)||!U(r.lo) ||
       !invoke(PLAYER::PLAYER_PED_ID,who.ped,2)||!who.ped.valid() ||
       !invoke(PED::IS_PED_DEAD_OR_DYING,r,1,who.ped.lo,who.ped.hi,0)||U(r.lo))return false;
    if(foot)return invoke(PED::IS_PED_ON_FOOT,r,1,who.ped.lo,who.ped.hi) && U(r.lo);
    return invoke(PED::GET_VEHICLE_PED_IS_USING,who.car,2,who.ped.lo,who.ped.hi,0) && who.car.valid();
}
int radioIndex(){
    Entity r{};
    return invoke(AUDIO::GET_PLAYER_RADIO_STATION_INDEX,r,1)?int(U(r.lo)):-1;
}
// Unlike a simple visibility check, unknown must never authorize opening.
hud::Status screen(){
    const uintptr_t blocks[]={0x09848c01,0x0abbe2e0,0x0abbe2e1,0x07446278};
    for(auto offset:blocks){
        uint8_t flag;
        if(!hud::read(base+offset,flag)||flag)return hud::Status::Unknown;
    }
    uintptr_t manager,items;
    uint16_t count;
    if(!hud::read(base+hud::manager,manager)||!hud::read(manager+0x20,items)||
       !hud::read(manager+0x28,count)||!count||count>4096)return hud::Status::Unknown;
    hud::Table table{base,items,count};
    // Pause/shop rows are optional in the game's HUD table.
    if(table.query(hud::pause)==hud::Status::Visible || table.query(hud::shop)==hud::Status::Visible)
        return hud::Status::Unknown;
    return table.query(hud::quick);
}
bool down(int key){return GetAsyncKeyState(key)<0;}
bool modifier(){
    return down(VK_CONTROL)||down(VK_MENU)||down(VK_LWIN)||down(VK_RWIN)||
           down(VK_TAB)||down(VK_ESCAPE)||down(VK_F10)||down(VK_F4);
}
// The game thread owns gameplay state. The foreground window thread only supplies
// mouse edges and wheel deltas. Do not call game APIs from a window callback.
radio::Mouse input{};
SRWLOCK lock=SRWLOCK_INIT;
struct Guard {
    Guard(){AcquireSRWLockExclusive(&lock);}
    ~Guard(){ReleaseSRWLockExclusive(&lock);}
};
HWND window{};
HHOOK hook{};
LRESULT CALLBACK messages(int code,WPARAM removed,LPARAM param){
    if(code==HC_ACTION && removed==PM_REMOVE){
        auto& msg=*reinterpret_cast<MSG*>(param);
        if(msg.message>=WM_LBUTTONDOWN && msg.message<=WM_MOUSEWHEEL){
            Guard guard;
            if(window && msg.hwnd==window && GetForegroundWindow()==window && down('1') && !modifier()){
                if(msg.message==WM_MOUSEWHEEL){
                    input.wheel(GET_WHEEL_DELTA_WPARAM(msg.wParam));
                    msg.message=WM_NULL;msg.wParam=0;msg.lParam=0;
                }else if(msg.message==WM_LBUTTONUP || msg.message==WM_RBUTTONUP){
                    input.release(msg.message==WM_LBUTTONUP?1:2,msg.time);
                }else if(msg.message==WM_LBUTTONDOWN || msg.message==WM_LBUTTONDBLCLK){
                    input.press(1,msg.time);
                }else if(msg.message==WM_RBUTTONDOWN || msg.message==WM_RBUTTONDBLCLK){
                    input.press(2,msg.time);
                }
            }
        }
    }
    return CallNextHookEx(nullptr,code,removed,param);
}
void detach(){
    {Guard guard;window=nullptr;input={};}
    if(hook){UnhookWindowsHookEx(hook);hook=nullptr;}
}
void attach(HWND target,unsigned buttons){
    {Guard guard;input.arm(buttons);window=target;}
    if(!target)return; // simulation
    DWORD pid=0;
    DWORD tid=GetWindowThreadProcessId(target,&pid);
    if(tid && pid==GetCurrentProcessId())hook=SetWindowsHookExW(WH_GETMESSAGE,messages,nullptr,tid);
    if(!hook)note("[RadioInput] wheel unavailable; button polling only",VISE_LOG_WARN);
}
struct Frame { bool focused,one,shift,blocked; unsigned mouse; U now; HWND target=nullptr; };
enum class Phase { Idle, Opening, Ready };
struct Session {
    Phase phase=Phase::Idle;
    bool was=true,rest=false;
    unsigned owned=0,moves=0;
    U began=0;
    int previous=-1;
    HWND target=nullptr;
    Owner owner{};
    void observe(){
        int current=radioIndex();
        if(current!=previous){
            char line[108];
            int n=snprintf(line,sizeof line,"[RadioInput] station index %d -> %d after %u direction(s)",previous,current,moves);
            api->log(api->ctx,VISE_LOG_INFO,{line,size_t(n)});
            previous=current;
        }
    }
    void finish(){
        if(phase==Phase::Ready){
            unsigned pending,dropped;
            {Guard guard;pending=input.count;dropped=input.dropped;}
            detach();
            char line[128];
            int n=snprintf(line,sizeof line,"[RadioInput] closed: native directions=%u cancelled=%u overflow=%u last station=%d",
                           moves,pending,dropped,previous);
            api->log(api->ctx,VISE_LOG_INFO,{line,size_t(n)});
        }
        phase=Phase::Idle;rest=false;target=nullptr;
    }
    void cancel(){finish();owned=0;was=true;}
    void suppress(unsigned mask){
        Entity result{};
        if(mask&1)for(U id:fire)invoke(PAD::DISABLE_CONTROL_ACTION,result,0,0,id,1);
        if(mask&2)for(U id:aim)invoke(PAD::DISABLE_CONTROL_ACTION,result,0,0,id,1);
    }
    void step(Frame f){
        if(!f.focused){cancel();return;}
        bool start=f.one && !was;
        was=f.one;owned&=f.mouse;
        if(phase!=Phase::Idle && (!f.one || f.blocked || f.target!=target)){
            finish();start=false;
        }
        if(phase==Phase::Idle && !owned && !start)return;
        Owner now{};
        if(phase==Phase::Idle && start && !owned){
            if(f.blocked || f.shift || (f.mouse&1))return;
            auto initial=screen();
            if(initial!=hud::Status::Hidden){
                if(initial==hud::Status::Unknown)note("[RadioInput] HUD unavailable or input blocked",VISE_LOG_WARN);
                return;
            }
            if(f.mouse&2){
                if(subject(now,true)){
                    if(sendAction(lampAction))note("[RadioInput] weapon special submitted");
                    else note("[RadioInput] weapon special rejected",VISE_LOG_WARN);
                }
                return;
            }
            if(!subject(now,false))return;
            owner=now;target=f.target;phase=Phase::Opening;began=f.now;moves=0;
        }else if(!subject(now,false) || !(now==owner)){
            cancel();return;
        }
        if(owned)suppress(owned);
        if(phase==Phase::Idle)return;
        auto state=screen();
        if(state==hud::Status::Unknown){finish();return;}
        bool visible=state==hud::Status::Visible;
        if(phase==Phase::Ready && !visible){finish();return;}
        if(phase==Phase::Opening && !visible && f.now-began>=1800){
            note("[RadioInput] menu HUD not observed within 1800 ms; release 1",VISE_LOG_WARN);
            finish();return;
        }
        if(!sendAction(openMenuAction)){
            note("[RadioInput] vehicle menu action rejected; release 1",VISE_LOG_WARN);
            finish();return;
        }
        if(!visible)return;
        if(phase==Phase::Opening){
            phase=Phase::Ready;attach(target,f.mouse);
            previous=radioIndex();
            note("[RadioInput] vehicle quick-select visible");
            return;
        }
        Move move=Move::None;
        unsigned fresh=0;
        {
            Guard guard;
            fresh=f.mouse&~input.held;
            input.poll(f.mouse,f.now);
            if(!rest)move=input.take();
        }
        if(fresh){owned|=fresh;suppress(fresh);}
        observe();
        rest=false;
        if(move==Move::None)return;
        unsigned side=move==Move::Left?1:move==Move::Right?2:0;
        if(side && !(owned&side)){owned|=side&f.mouse;suppress(side);}
        if(!sendAction(direction[unsigned(move)])){
            note("[RadioInput] direction rejected; no duplicate fallback",VISE_LOG_WARN);
            finish();return;
        }
        ++moves;rest=true; // game must see a neutral frame between two steps
        if(moves<=24){
            const char* names[]={"","left","right","up","down"};
            char line[104];
            int n=snprintf(line,sizeof line,"[RadioInput] %s submitted, station before=%d",names[unsigned(move)],previous);
            api->log(api->ctx,VISE_LOG_INFO,{line,size_t(n)});
        }
    }
} session;
void VISE_CALL tick(void*,double){
    bool one=down('1');
    if(!one && !session.was && !session.owned && session.phase==Phase::Idle)return;
    HWND fg=GetForegroundWindow();DWORD pid=0;
    if(fg)GetWindowThreadProcessId(fg,&pid);
    if(pid!=GetCurrentProcessId()){session.cancel();return;}
    session.step({true,one,down(VK_SHIFT),modifier(),
                  unsigned(down(VK_LBUTTON))+2u*unsigned(down(VK_RBUTTON)),GetTickCount(),fg});
}
bool bindings(FILE* file){
    if(!file)return false;
    const char* expected[]={"ENABLED=1","KEYBOARDDRIVING=1","LB=TAB","RT=MOUSE1","LT=MOUSE2","VEHICLEAIM=MOUSE2","DPADLEFT=LEFT","A=SHIFT,ENTER"};
    unsigned flags=0;
    char line[512];
    while(fgets(line,sizeof line,file)){
        line[strcspn(line,"#;\r\n")]=0;
        size_t n=0;
        for(unsigned char c:line){
            if(!c)break;
            if(!isspace(c))line[n++]=char(toupper(c));
        }
        line[n]=0;
        const char* eq=strchr(line,'=');
        if(eq){
            const char* buttons[]={"RT","LT","A","B","X","Y","LB","RB","LS","RS","MENU","VIEW",
                "DPADUP","DPADDOWN","DPADLEFT","DPADRIGHT","LOOKUP","LOOKDOWN","LOOKLEFT","LOOKRIGHT",
                "MOVEUP","MOVEDOWN","MOVELEFT","MOVERIGHT","FOCUS","VEHICLEAIM","HORN","HANDBRAKE",
                "HEADLIGHTS","QUICKTHROW","SWITCHSHOULDER","DIVE","RIGHTSTICKMOUSE","SPRINT","WALK"};
            for(auto key:buttons)if(size_t(eq-line)==strlen(key) && !strncmp(line,key,strlen(key))){
                for(const char* p=eq+1;*p;){
                    size_t len=strcspn(p,",");
                    if((len==1 && *p=='1')||(len==4 && !strncmp(p,"0X31",4)))return false;
                    p+=len;if(*p)++p;
                }
            }
        }
        for(unsigned i=0;i<8;++i){
            auto len=size_t(strchr(expected[i],'=')-expected[i])+1;
            if(!strncmp(line,expected[i],len)){
                if(strcmp(line,expected[i]))return false;
                flags|=1u<<i;
            }
        }
    }
    return flags==255;
}
bool currentBindings(){
    wchar_t path[MAX_PATH]{};
    DWORD n=GetModuleFileNameW(nullptr,path,MAX_PATH);
    if(!n||n>=MAX_PATH)return false;
    wchar_t* end=wcsrchr(path,L'\\');
    if(!end||end-path+16>=MAX_PATH)return false;
    wcscpy(end+1,L"bindings.ini");
    FILE* f=_wfopen(path,L"rb");
    bool ok=bindings(f);
    if(f)fclose(f);
    return ok;
}
bool supported(const vise_target_image_info_v1& t){
    return t.base_address && t.image_size==184995840 && t.coff_timestamp==0x6af783d4 &&
           t.build.len==7 && t.build.data && !memcmp(t.build.data,"1.0.2.1",7);
}
}
VISE_PLUGIN_ENTRY(const vise_host_api_v1* host,vise_plugin_info_v1* info){
    if(!vise_host_compatible(host))return VISE_ERR_ABI_MISMATCH;
    if(!info||!host->log||!host->register_tick||!host->unregister_tick||
       !host->target_image||!host->invoke_native||!host->is_menu_open)return VISE_ERR_NOT_SUPPORTED;
    *info={sizeof *info,VISE_ABI_MAJOR,VISE_ABI_MINOR,str("RadioInput"),str("0.2.0"),str("Local")};
    api=host;
    vise_target_image_info_v1 target{};
    target.size=sizeof target;
    if(host->target_image(host->ctx,&target)!=VISE_OK || !supported(target)){
        note("[RadioInput] disabled: requires matched 1.0.2.1 image",VISE_LOG_WARN);
        return VISE_ERR_NOT_SUPPORTED;
    }
    if(!currentBindings()){
        note("[RadioInput] disabled: check binding profile (keyboard driving, Tab, Mouse1/2, Left, Shift)",VISE_LOG_WARN);
        return VISE_ERR_NOT_SUPPORTED;
    }
    if(GetModuleHandleW(L"RadioWheel.dll")){
        note("[RadioInput] legacy RadioWheel.dll active; refusing double input",VISE_LOG_WARN);
        return VISE_ERR_NOT_SUPPORTED;
    }
    base=target.base_address;
    session=Session{};
    auto status=host->register_tick(host->ctx,tick,nullptr,&ticket);
    if(status==VISE_OK)note("[RadioInput] 0.2.0 ready: 1 + mouse / wheel; aim + 1; native controls");
    else note("[RadioInput] failed to register tick",VISE_LOG_ERROR);
    return status;
}
VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1* host){
    if(vise_handle_valid(ticket))host->unregister_tick(host->ctx,ticket);
    ticket={};session.cancel();session=Session{};base=0;api=nullptr;
}
