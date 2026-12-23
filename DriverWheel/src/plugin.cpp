// SPDX-License-Identifier: GPL-3.0-only
#define WIN32_LEAN_AND_MEAN
#include "hud.hpp"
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
constexpr U nextItem=hash("INPUT_HUD_QUICK_SELECT_NEXT_ITEM");
constexpr U prevItem=hash("INPUT_HUD_QUICK_SELECT_PREV_ITEM");
static_assert(nextItem==0x1dfc62af && prevItem==0x038ac8cf);
constexpr U fire[]={hash("INPUT_VEH_ATTACK"),hash("INPUT_VEH_CAR_ATTACK"),hash("INPUT_VEH_BOAT_ATTACK")};
constexpr U aim[]={hash("INPUT_VEH_AIM"),hash("INPUT_VEH_CAR_AIM"),hash("INPUT_VEH_BOAT_AIM")};
struct Entity {
    W lo,hi;
    bool valid() const {return (lo|hi)!=0;}
    bool operator==(Entity b) const {return lo==b.lo && hi==b.hi;}
};
struct Driver {
    Entity ped,car;
    bool operator==(Driver b) const {return ped==b.ped && car==b.car;}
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
bool driver(Driver& d){
    Entity seat{},model{},v{};
    return invoke(PLAYER::PLAYER_PED_ID,d.ped,2) && d.ped.valid() &&
        invoke(PED::GET_VEHICLE_PED_IS_USING,d.car,2,d.ped.lo,d.ped.hi,0) && d.car.valid() &&
        invoke(VEHICLE::GET_PED_IN_VEHICLE_SEAT,seat,2,d.car.lo,d.car.hi,UINT32_MAX) && seat==d.ped &&
        invoke(CAMERA::IS_CINEMATIC_CAM_RENDERING,v,1) && !U(v.lo) &&
        invoke(ENTITY::GET_ENTITY_MODEL,model,1,d.car.lo,d.car.hi) && U(model.lo) &&
        invoke(VEHICLE::IS_THIS_MODEL_A_PLANE,v,1,U(model.lo)) && !U(v.lo) &&
        invoke(VEHICLE::IS_THIS_MODEL_A_HELI,v,1,U(model.lo)) && !U(v.lo);
}
struct Input {bool focused,tab,radio; unsigned mouse;};
struct Session {
    unsigned last=3,owned=0;
    Driver owner{};
    unsigned reports=0,skips=0;
    template<class Key> void poll(bool focused,Key down){
        if(!focused){sample({});return;}
        const unsigned mouse=unsigned(down(VK_LBUTTON))+2u*unsigned(down(VK_RBUTTON));
        // Only a fresh click can open a selection. Held buttons still use the ownership checks.
        const bool tab=(mouse & ~last) && down(VK_TAB);
        sample({true,tab,tab && (down('1')||down(VK_LEFT)),mouse});
    }
    void sample(Input in){
        const unsigned pressed=in.mouse & ~last;
        last=in.mouse;
        if(!in.focused){last=3;owned=0;return;}
        owned&=in.mouse;
        bool candidate=in.tab && !in.radio && (pressed==1 || pressed==2);
        if(!candidate && !owned)return;
        int32_t menu=1;
        if(api->is_menu_open(api->ctx,&menu)!=VISE_OK || menu){owned=0;return;}
        bool wheel=candidate && hud::open(base);
        if(!wheel && !owned){
            if(skips<4){++skips;note("[DriverWheel] Tab click ignored: quick-select HUD not visible");}
            return;
        }
        Driver now{};
        if(!driver(now)){
            if(wheel && skips<4){++skips;note("[DriverWheel] HUD visible: no eligible driver or native unavailable");}
            owned=0;return;
        }
        if(!(now==owner))owned=0;
        Entity result{};
        if(wheel){
            owner=now;
            owned|=pressed;
            const U action=pressed==1 ? nextItem : prevItem;
            // One frame only. No queued wheel event can reach on-foot weapon switching.
            bool ok=invoke(PAD::SET_CONTROL_VALUE_NEXT_FRAME,result,1,0,action,0x3f800000u);
            if(reports<12){
                ++reports;
                if(!ok || !U(result.lo))note("[DriverWheel] HUD action returned false or unavailable",VISE_LOG_WARN);
                else if(pressed==1)note("[DriverWheel] left -> next accepted");
                else note("[DriverWheel] right -> previous accepted");
            }
        }
        // Never take ownership of a press that began outside the wheel.
        // Continue suppressing only the matching action until that button comes up.
        if(owned&1)for(U id:fire)invoke(PAD::DISABLE_CONTROL_ACTION,result,0,0,id,1);
        if(owned&2)for(U id:aim)invoke(PAD::DISABLE_CONTROL_ACTION,result,0,0,id,1);
    }
} session;

void VISE_CALL tick(void*,double){
    DWORD pid=0;
    GetWindowThreadProcessId(GetForegroundWindow(),&pid);
    session.poll(pid==GetCurrentProcessId(),[](int vk){return GetAsyncKeyState(vk)<0;});
}
bool bindings(FILE* file){
    if(!file)return false;
    const char* expected[]={"ENABLED=1","KEYBOARDDRIVING=1","LB=TAB","RT=MOUSE1","LT=MOUSE2","VEHICLEAIM=MOUSE2"};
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
        for(unsigned i=0;i<6;++i){
            auto len=size_t(strchr(expected[i],'=')-expected[i])+1;
            if(!strncmp(line,expected[i],len)){
                if(strcmp(line,expected[i]))return false;
                flags|=1u<<i;
            }
        }
    }
    return flags==63;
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
    *info={sizeof *info,VISE_ABI_MAJOR,VISE_ABI_MINOR,str("DriverWheel"),str("0.1.1"),str("Local")};
    api=host;
    vise_target_image_info_v1 target{};
    target.size=sizeof target;
    if(host->target_image(host->ctx,&target)!=VISE_OK || !supported(target)){
        note("[DriverWheel] disabled: requires matched 1.0.2.1 image",VISE_LOG_WARN);
        return VISE_ERR_NOT_SUPPORTED;
    }
    if(!currentBindings()){
        note("[DriverWheel] disabled: expected VODKA keyboard driving, Tab, Mouse1/2",VISE_LOG_WARN);
        return VISE_ERR_NOT_SUPPORTED;
    }
    base=target.base_address;
    session=Session{};
    auto status=host->register_tick(host->ctx,tick,nullptr,&ticket);
    if(status==VISE_OK)note("[DriverWheel] 0.1.1 ready: driver Tab + left next / right previous");
    else note("[DriverWheel] failed to register tick",VISE_LOG_ERROR);
    return status;
}
VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1* host){
    if(vise_handle_valid(ticket))host->unregister_tick(host->ctx,ticket);
    ticket={};session=Session{};base=0;api=nullptr;
}
