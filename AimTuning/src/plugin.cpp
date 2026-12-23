// AimTuning 0.1.5. Windows x64, VISE 0.9.5. See README.md for the exact host.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <vise.h>
#include <vise_natives.hpp>
#include <cstdio>
#include <cstring>

namespace {
using namespace vise::natives;
using Word = uint64_t;
using Id = uint32_t;
const vise_host_api_v1* api;
vise_handle_t ticket{};
template<size_t N> constexpr vise_str_view_t sv(const char (&s)[N]) {return {s,N-1};}
void logLine(const char* s, vise_log_level_t level=VISE_LOG_INFO) {
    api->log(api->ctx,level,{s,strlen(s)});
}
LONG bits(float f) {LONG b; memcpy(&b,&f,4); return b;}
float number(LONG b) {float f; memcpy(&f,&b,4); return f;}

// Three independent references to the same aligned float: mouse input, settings reload, startup.
constexpr size_t sensRva=0x5033ef8;
volatile LONG* resolve(unsigned char* base, DWORD stamp, DWORD size) {
    if(!base || stamp!=0x6b2b3b97 || size!=0x50d5000) return nullptr;
    const unsigned char read[]={0x8b,0x05,0x12,0xf3,0xd5,0x04,0xc4,0xc1,0x79,0x6e,0x46,0x30};
    const unsigned char reload[]={0x89,0x0d,0x6a,0xe0,0x01,0x04,0x8a,0x86,0x69,0x03,0x00,0x00};
    const unsigned char init[]={0xc5,0xfa,0x11,0x05,0x53,0x71,0xfa,0x03,0x44,0x88,0x0d,0x35};
    if(memcmp(base+0x2d4be0,read,sizeof read) || memcmp(base+0x1015e88,reload,sizeof reload)
        || memcmp(base+0x108cd9d,init,sizeof init)) return nullptr;
    MEMORY_BASIC_INFORMATION m{};
    if(!VirtualQuery(base+sensRva,&m,sizeof m) || m.AllocationBase!=base ||
        m.State!=MEM_COMMIT || (m.Protect!=PAGE_READWRITE && m.Protect!=PAGE_WRITECOPY)) return nullptr;
    return reinterpret_cast<volatile LONG*>(base+sensRva);
}
volatile LONG* liveSlot() {
    auto* base=reinterpret_cast<unsigned char*>(GetModuleHandleW(nullptr));
    if(!base || GetModuleHandleW(L"vodka.exe")!=HMODULE(base)) return nullptr;
    auto* pe=reinterpret_cast<IMAGE_NT_HEADERS64*>(base+reinterpret_cast<IMAGE_DOS_HEADER*>(base)->e_lfanew);
    return resolve(base,pe->FileHeader.TimeDateStamp,pe->OptionalHeader.SizeOfImage);
}

enum class Mode { Free, Normal, Scope };
constexpr int scopePercent=15, normalPercent=80;
struct Gain {
    volatile LONG* slot=nullptr;
    LONG original=0,written=0;
    Mode active=Mode::Free;
    unsigned reports=0;
    void update(Mode next) {
        if(!slot || (active==Mode::Free && next==Mode::Free)) return;
        LONG now=*slot; // aligned atomic read on Windows x64
        if(active!=Mode::Free && now!=written) active=Mode::Free; // another writer owns this value
        if(next==active) return;
        if(active==Mode::Free) original=now;
        const float value=number(original);
        if(!(value>=0.00005f && value<=0.05f)) return;
        const float factor=(next==Mode::Scope ? scopePercent : normalPercent)/100.0f;
        const LONG desired=next==Mode::Free ? original : bits(value*factor);
        if(InterlockedCompareExchange(slot,desired,now)!=now) {active=Mode::Free; return;}
        active=next;
        written=desired;
        if(api && reports<30) {
            ++reports;
            char msg[124];
            snprintf(msg,sizeof msg,"[AimTuning] %s base=%.7f live=%.7f",
                     next==Mode::Free?"restore":next==Mode::Scope?"scope":"normal",value,number(desired));
            logLine(msg);
        }
    }
} gain;
struct Result {Word lo=0,hi=0;};
template<class... Args> bool invoke(Word hash,Result& result,unsigned need,Args... args) {
    vise_native_ctx_v1 c{};
    c.size=sizeof c;
    ((c.args[c.arg_count++]=Word(args)),...);
    if(api->invoke_native(api->ctx,hash,&c)!=VISE_OK || c.return_count<need) {
        static bool warned=false;
        if(!warned) {warned=true;logLine("[AimTuning] native unavailable, returning control",VISE_LOG_WARN);}
        return false;
    }
    result={c.returns[0],c.returns[1]};
    return true;
}
Mode choose(bool available) {
    int32_t menu=0;
    if(!available || api->is_menu_open(api->ctx,&menu)!=VISE_OK || menu) return Mode::Free;
    Result aim,fp,zoom,ped,weapon,test,sniper;
    if(!invoke(CAMERA::IS_AIM_CAM_ACTIVE,aim,1) ||
       !invoke(CAMERA::IS_SCREEN_FADED_OUT,test,1) || test.lo ||
       !invoke(CAMERA::IS_CINEMATIC_CAM_RENDERING,test,1) || test.lo ||
       !invoke(STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS,test,1) || test.lo ||
       !invoke(PLAYER::PLAYER_PED_ID,ped,2) || !ped.lo ||
       !invoke(PED::IS_PED_DEAD_OR_DYING,test,1,ped.lo,ped.hi,1) || test.lo) return Mode::Free;
    bool zoomed=false;
    auto readOptics=[&](){
        if(!invoke(CAMERA::IS_FIRST_PERSON_AIM_CAM_ACTIVE,fp,1) ||
           !invoke(CAMERA::_GET_CAMERA_AIM_ZOOM_BLEND,zoom,1)) return false;
        const float blend=number(LONG(zoom.lo));
        zoomed=blend>0.01f && blend<=1.001f;
        return true;
    };
    if(!aim.lo && (!readOptics() || (!fp.lo && !zoomed &&
        (!invoke(PED::_IS_PED_AIMING,test,1,ped.lo,ped.hi) || !test.lo)))) return Mode::Free;
    if(!invoke(WEAPON::GET_SELECTED_PED_WEAPON,weapon,1,ped.lo,ped.hi) || !Id(weapon.lo) ||
       !invoke(WEAPON::_IS_WEAPON_SNIPER,sniper,1,Id(weapon.lo))) return Mode::Free;
    if(sniper.lo) {
        if(aim.lo && !readOptics()) return Mode::Free;
        if(fp.lo || zoomed) return Mode::Scope;
        // Some optics narrow the rendered view without setting the first-person flag.
        Result fov;
        if(invoke(CAMERA::GET_FINAL_RENDERED_CAM_FOV,fov,1)) {
            float degrees=number(LONG(fov.lo));
            if(degrees>0 && degrees<25) return Mode::Scope;
        }
        return Mode::Normal;
    }
    return invoke(WEAPON::IS_WEAPON_A_GUN,test,1,Id(weapon.lo)) && test.lo ? Mode::Normal : Mode::Free;
}
void VISE_CALL tick(void*,double) {
    if(GetAsyncKeyState(VK_RBUTTON)>=0){gain.update(Mode::Free);return;}
    DWORD pid=0;
    GetWindowThreadProcessId(GetForegroundWindow(),&pid);
    auto down=[](int vk){return GetAsyncKeyState(vk)<0;};
    const bool available=pid==GetCurrentProcessId() &&
        !down(VK_TAB) && !down(VK_ESCAPE) && !down(VK_F10) &&
        !down(VK_OEM_4) && !down(VK_OEM_6);
    gain.update(choose(available));
}
bool supported(const vise_target_image_info_v1& t) {
    return t.base_address && t.image_size==184995840 && t.coff_timestamp==0x6af783d4 &&
           t.build.len==7 && t.build.data && !memcmp(t.build.data,"1.0.2.1",7);
}
}
VISE_PLUGIN_ENTRY(const vise_host_api_v1* host,vise_plugin_info_v1* info) {
    if(!vise_host_compatible(host)) return VISE_ERR_ABI_MISMATCH;
    if(!info || !host->log || !host->target_image || !host->register_tick ||
       !host->unregister_tick || !host->is_menu_open || !host->invoke_native) return VISE_ERR_NOT_SUPPORTED;
    *info={sizeof *info,VISE_ABI_MAJOR,VISE_ABI_MINOR,sv("AimTuning"),sv("0.1.5"),sv("Local")};
    api=host;
    vise_target_image_info_v1 target{};
    target.size=sizeof target;
    if(host->target_image(host->ctx,&target)!=VISE_OK || !supported(target) || !(gain.slot=liveSlot())) {
        logLine("[AimTuning] unsupported VODKA or game build, disabled",VISE_LOG_WARN);
        return VISE_ERR_NOT_SUPPORTED;
    }
    auto status=host->register_tick(host->ctx,tick,nullptr,&ticket);
    if(status==VISE_OK) {
        char msg[96];
        snprintf(msg,sizeof msg,"[AimTuning] 0.1.5 ready: mouse only, scope %d%%, normal %d%%",scopePercent,normalPercent);
        logLine(msg);
    }
    return status;
}
VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1* host) {
    if(vise_handle_valid(ticket)) host->unregister_tick(host->ctx,ticket);
    gain.update(Mode::Free);
    gain={};ticket={};api=nullptr;
}
