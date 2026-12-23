#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <ctype.h>
#include <wchar.h>
#include <vise.h>
#include "drive.hpp"
#include "layout.hpp"

using namespace drive;
using KeyHandler=void(*)(DWORD,WORD,BYTE,BOOL,BOOL,BOOL,BOOL);
#ifndef TEST_HOST
#define VH __declspec(dllimport)
#else
#define VH
#endif
extern "C" {
VH void scriptRegister(HMODULE,void(*)());
VH void scriptUnregister(HMODULE);
VH void unloadHandlerRegister(HMODULE,void(*)());
VH void scriptWait(DWORD);
VH void keyboardHandlerRegister(KeyHandler);
VH void keyboardHandlerUnregister(KeyHandler);
VH void nativeInit(uint64_t);
VH void nativePush64(uint64_t);
VH uint64_t* nativeCall();
VH BOOL nativeExists(uint64_t);
VH void showNotification(const char*);
VH int createTextureFromPixels(const void*,int,int);
VH void releaseTexture(int);
VH void drawImage(int,float,float,float,float,float);
VH float getTextWidth(const char*,float);
VH void logLine(const char*);
VH uint32_t getGameVersion();
VH void* getGameImage(size_t*);
VH int hookInstall(HMODULE,void*,void*,void**,const void*,int);
}

namespace {
using Dispatch=void(*)(Byte*,Byte*);
using Resolve=Byte*(*)(uint32_t);
using Release=void(*)(Byte*,Byte*,Byte*);
HMODULE module;
// The VISE host owns its registrations and removes them on plugin shutdown.
const vise_host_api_v1* viseHost;
bool usingVise() { return viseHost || GetModuleHandleW(L"vise_core.dll"); }
Byte* base;
void* original;
Resolve driverFor, settingsFor;
Release nativeStop;
SRWLOCK guard=SRWLOCK_INIT;
Session session;
Byte hudGear=0; // Copied under guard, never read the driving task from the UI thread.
uint64_t lastLocalTick;
volatile LONG listening, presses, involved, notice;
volatile LONG manual, yielding;
constexpr uint64_t disableAction=0xF863094301664992ULL;
struct Buttons { bool left=false,right=false,x=false,move=false,radio=false,wheel=false; };
struct Controls {
    Buttons last{};
    uint64_t xSince=0;
    int shift=0;
    void reset(Buttons b,uint64_t now){last=b;xSince=now;shift=0;}
    bool sample(Buttons b,uint64_t now,bool driving){
        if(!b.x || !last.x) xSince=now;
        const bool cancel=(b.move&&!last.move)||(b.x&&now-xSince>=600);
        if(driving && !cancel && !b.radio && !b.wheel && b.left!=b.right){
            if(b.left&&!last.left) --shift;
            if(b.right&&!last.right) ++shift;
        }
        last=b;
        return cancel;
    }
} controls;
#ifdef TEST_HOST
Buttons simulated;
Buttons buttons(){return simulated;}
#else
Buttons buttons(){
    DWORD pid=0;
    GetWindowThreadProcessId(GetForegroundWindow(),&pid);
    if(pid!=GetCurrentProcessId()) return {};
    auto down=[](int vk){return GetAsyncKeyState(vk)<0;};
    const bool left=down(VK_LBUTTON),right=down(VK_RBUTTON);
    const bool click=left!=right;
    return {left,right,down('X'),down('W')||down('A')||down('S')||down('D'),
            click && (down('1')||down(VK_LEFT)),click && down(VK_TAB)};
}
#endif
bool registered;

template<typename T> T read(const Byte* p) {
    T out;
    memcpy(&out,p,sizeof out);
    return out;
}
void post(Event e) {
    if(e!=Event::none) InterlockedExchange(&notice,static_cast<LONG>(e));
}
void inform(Event e) {
    if(e==Event::none) return;
    const char* s="";
    switch(e) {
    case Event::started: s="原生自动驾驶已开启 · 速度 3";break;
    case Event::stopped: s="已关闭自动驾驶";break;
    case Event::cancelled: s="已取消启动";break;
    case Event::ended: s="游戏已结束自动驾驶";break;
    case Event::changed: s="驾驶状态已改变，已结束接管";break;
    case Event::busy: s="游戏或任务正在控制自动驾驶";break;
    case Event::expired: s="未收到驾驶更新，请在正常行驶时重试";break;
    case Event::unsupported: s=usingVise()?"自动驾驶插件未启用，请查看 vise.log":"自动驾驶插件未启用，请查看 ViceHook.log";break;
    case Event::refused: s="当前无法自动驾驶，请检查导航路线和车辆状态";break;
    default: return;
    }
    char line[256];
    snprintf(line,sizeof line,"[NativeAutoDrive] %s",s);
    logLine(line);
    if(e==Event::unsupported || e==Event::refused || e==Event::expired || e==Event::busy)
        showNotification(s);
}
void key(DWORD code,WORD,BYTE,BOOL,BOOL alt,BOOL previous,BOOL up) {
    if(alt || previous || up || !InterlockedCompareExchange(&listening,0,0)) return;
    if(code==VK_HOME) InterlockedIncrement(&presses);
    else if((code=='W'||code=='A'||code=='S'||code=='D') && InterlockedCompareExchange(&involved,0,0))
        InterlockedExchange(&manual,1);
}
bool query(uint64_t id) {
    nativeInit(id);
    auto result=nativeCall();
    return result && static_cast<uint32_t>(*result)!=0;
}

namespace hud {
#include "../build/hud.hpp"
// The source artwork is twice the rendered size for antialiased edges.
static_assert(sizeof gear1==556*232*4+1 && sizeof ring0==116*116*4+1);
struct Layer {
    int id=-1;
    void paint(const char* pixels,float x,float y,int w,int h,float dx) {
        if(id==-1) {
            id=createTextureFromPixels(pixels,2*w,2*h);
            if(id<0) {
                id=-2;
                logLine("[NativeAutoDrive] HUD texture unavailable.");
            }
        }
        if(id>=0) drawImage(id,x,y,w*dx,h/1440.f,1.f);
    }
    void clear() {
        if(id>=0) releaseTexture(id);
        id=-1;
    }
};
Layer speed[3],hold[13];
// Script thread publishes one consistent gear/ring pair. Only the HUD thread
// touches canvases and only within the lifetime of its borrowed draw table.
volatile LONG visiblePair, drawResult;
bool direct;
struct Canvas {
    uint32_t id=0;
    const char* current=nullptr;
    void reset(const vise_draw_api_v1& d) {
        if(id) d.destroy_canvas(d.ctx,id);
        id=0;
        current=nullptr;
    }
    bool prepare(const vise_draw_api_v1& d,const char* pixels,uint32_t w,uint32_t h) {
        if(!id) id=d.create_canvas(d.ctx,w,h);
        if(!id) return false;
        if(current==pixels) return true;
        if(!d.update_canvas(d.ctx,id,reinterpret_cast<const uint8_t*>(pixels),w*h*4,w*4)){
            reset(d);
            return false;
        }
        current=pixels;
        return true;
    }
};
Canvas panel,ring;
void hide(){InterlockedExchange(&visiblePair,0);}
void VISE_CALL render(void*,const vise_draw_api_v1* api) {
    LONG pair=InterlockedCompareExchange(&visiblePair,0,0);
    if(!api || api->size<offsetof(vise_draw_api_v1,destroy_canvas)+sizeof(api->destroy_canvas)
       || !api->create_canvas || !api->update_canvas || !api->draw_canvas || !api->destroy_canvas){
        InterlockedExchange(&drawResult,-2);
        return;
    }
    const auto& d=*api;
    if(!pair) {panel.reset(d);ring.reset(d);return;}
    if(!(d.viewport_width>0 && d.viewport_height>0)) return;
    float scale=d.viewport_height/1440.f;
    float x=d.viewport_width*(43.f/2560.f);
    bool ok=panel.prepare(d,gears[(pair>>8)-1],556,232)
        && ring.prepare(d,rings[pair&255],116,116)
        && d.draw_canvas(d.ctx,panel.id,x,38*scale,278*scale,116*scale,1,1,1,1)
        && d.draw_canvas(d.ctx,ring.id,x+220*scale,96*scale,58*scale,58*scale,1,1,1,1);
    InterlockedExchange(&drawResult,ok?1:-1);
}
void connect(const vise_host_api_v1* host){
    if(!host) return;
    vise_handle_t h{};
    if(host->size>=offsetof(vise_host_api_v1,register_hud)+sizeof(host->register_hud)
       && host->register_hud && host->register_hud(host->ctx,render,nullptr,&h)==VISE_OK
       && vise_handle_valid(h)){
        direct=true;
        logLine("[NativeAutoDrive] VISE register_hud OK");
    } else logLine("[NativeAutoDrive] VISE HUD unavailable, using ViceHook images.");
}
void clear(){
    hide();
    for(auto& item:speed) item.clear();
    for(auto& item:hold) item.clear();
}
}
void driveHints(Byte gear,unsigned heldMs) {
    if(gear<1 || gear>3) {hud::hide();return;}
    const unsigned step=heldMs>=600 ? 12 : (heldMs+25)/50;
    if(hud::direct){
        static LONG last=0;
        LONG result=InterlockedCompareExchange(&hud::drawResult,0,0);
        if(last!=result) {
            logLine(result>0?"[NativeAutoDrive] VISE HUD canvas OK":
                    "[NativeAutoDrive] VISE HUD canvas unavailable, using ViceHook images.");
            last=result;
        }
        if(result>=0){
            InterlockedExchange(&hud::visiblePair,(gear<<8)|step);
            return;
        }
        hud::hide();
        hud::direct=false;
    }
    // Reference frame 2560x1440, minimap starts at x=43 and ends 38px
    // above the bottom. Measure one full-width em to keep keycaps square.
    constexpr float x=43.f/2560.f,y=38.f/1440.f;
    float dx=getTextWidth("档",.025f)/36.f;
    if(!(dx>0 && dx<.001f)) dx=1.f/2560.f;
    if(dx>.98f/2560 && dx<1.02f/2560) dx=1.f/2560.f;
    hud::speed[gear-1].paint(hud::gears[gear-1],x,y,278,116,dx);
    hud::hold[step].paint(hud::rings[step],x+220*dx,y+58.f/1440,58,58,dx);
}

// Called inside the game's player-driving task. Do not invoke script natives,
// wait on the script fiber, draw, or keep dereferenceable entity references here.
void update(Byte* state,Byte* task) {
    const auto tick=[&]{ reinterpret_cast<Dispatch>(original)(state,task); };
    if(!InterlockedCompareExchange(&involved,0,0) || InterlockedCompareExchange(&yielding,0,0)
       || !task || state!=task+0x2c4) {
        tick(); return;
    }
    auto vehicle=read<Byte*>(task+0x10);
    auto local=read<Byte*>(base+layout::localPlayer);
    if(!vehicle || !local) { tick(); return; }
    auto carId=read<uint32_t>(vehicle+0x9c);
    if(driverFor(carId)!=local) { tick(); return; }
    auto playerId=read<uint32_t>(local+0x9c);
    auto settings=settingsFor(playerId);
    if(!settings || !TryAcquireSRWLockExclusive(&guard)) { tick(); return; }
    lastLocalTick=GetTickCount64();
    if(InterlockedExchange(&manual,0) && (session.mode==Mode::driving || session.mode==Mode::start))
        post(session.press(lastLocalTick,true,false));
    auto stop=[&]{ nativeStop(state,task,vehicle); };
    auto event=session.step(lastLocalTick,reinterpret_cast<uintptr_t>(task),carId,playerId,
                            state[0x10],state[0x11],settings[5],tick,stop);
    // Only our own request may duplicate the native prompt group. These two
    // display bits are rebuilt by the game on every player task update.
    if((session.mode==Mode::start || session.mode==Mode::driving) &&
       !InterlockedCompareExchange(&yielding,0,0))
        state[0x1c]&=Byte(~0x0c);
    if(session.mode==Mode::driving && controls.shift && state[0x11]<=2) {
        int n=state[0x11]+controls.shift;
        state[0x11]=Byte(n<0?0:n>2?2:n);
    }
    hudGear=session.mode==Mode::driving && state[0x11]<=2 ? Byte(state[0x11]+1) : 0;
    controls.shift=0;
    InterlockedExchange(&involved,session.mode!=Mode::idle);
    post(event);
    ReleaseSRWLockExclusive(&guard);
}

void frame() {
    inform(static_cast<Event>(InterlockedExchange(&notice,0)));
    bool home=(InterlockedExchange(&presses,0)&1)!=0;
    if(!home && !InterlockedCompareExchange(&involved,0,0) && !InterlockedCompareExchange(&yielding,0,0)) {hud::hide();return;}
    // Relinquish ownership without calling nativeStop or consuming any controls.
    // A busy dispatcher can finish its current tick, then we retry next frame.
    if(query(layout::cinematic) || InterlockedCompareExchange(&yielding,0,0)){
        hud::hide();
        InterlockedExchange(&yielding,1);
        if(!TryAcquireSRWLockExclusive(&guard)) return;
        session.clear(Event::none);
        controls={};
        hudGear=0;
        InterlockedExchange(&manual,0);
        InterlockedExchange(&presses,0);
        InterlockedExchange(&involved,0);
        InterlockedExchange(&yielding,0);
        ReleaseSRWLockExclusive(&guard);
        return;
    }
    // The two queries use the vehicle controlled by the current local player.
    static uint64_t lastCheck;
    bool poll=home || GetTickCount64()-lastCheck>=500;
    if(poll) lastCheck=GetTickCount64();
    bool active=poll && query(layout::active);
    bool allowed=home && !active && query(layout::visible) && query(layout::canDrive);
    const Buttons input=buttons();
    if(!TryAcquireSRWLockExclusive(&guard)) {
        if(home) InterlockedIncrement(&presses);
        return;
    }
    auto now=GetTickCount64();
    Event e=session.expire(now);
    if(session.mode==Mode::driving && poll && now-lastLocalTick>1000 && !active)
        e=session.clear(Event::ended);
    if(home) {
        if(session.mode==Mode::driving && !active) session.clear(Event::ended);
        if(session.mode==Mode::idle) {
            controls.reset(input,now);
            InterlockedExchange(&manual,0);
        }
        e=session.press(now,active,allowed);
    }
    if(session.mode==Mode::driving || session.mode==Mode::start){
        if(controls.sample(input,now,session.mode==Mode::driving) || InterlockedExchange(&manual,0))
            e=session.press(now,true,false);
    }
    bool driving=session.mode==Mode::driving;
    const Byte gear=hudGear;
    const unsigned heldMs=driving && input.x ? unsigned(now-controls.xSince) : 0;
    InterlockedExchange(&involved,session.mode!=Mode::idle);
    ReleaseSRWLockExclusive(&guard);
    if(driving){
        driveHints(gear,heldMs);
        // Keep mouse clicks out of vehicle attack, aim, throttle and brake while driving.
        const uint32_t actions[]={0xF4330038,0xD7CAFCEF,0x5B9FD4E2,0x6E1F639B};
        for(auto action:actions){
            nativeInit(disableAction);
            nativePush64(0);nativePush64(action);nativePush64(1);nativeCall();
        }
    } else hud::hide();
    inform(e);
}
void cleanup() {
    InterlockedExchange(&listening,0);
    InterlockedExchange(&involved,0);
    hud::clear();
}
// Kerosene may save its hotkeys again on exit. Never race another Home handler.
bool conflicting(const char* line) {
    char entry[512]{};
    size_t n=0;
    for(;*line && *line!='#' && *line!=';' && n+1<sizeof entry;line++) {
        auto c=static_cast<unsigned char>(*line);
        if(!isspace(c)) entry[n++]=static_cast<char>(tolower(c));
    }
    const char* value=strchr(entry,'=');
    if(!value) return false;
    return !strcmp(value+1,"home") ||
        (!strncmp(entry,"keybind.",8) && !strncmp(value+1,"home|",5));
}
bool homeAvailable() {
    wchar_t path[1024];
    DWORD n=GetModuleFileNameW(module,path,1024);
    if(!n || n>=1024) return false;
    auto slash=wcsrchr(path,L'\\');
    if(!slash || (slash-path)>970) return false;
    wcscpy(slash+1,L"Kerosene\\settings.ini");
    if(GetFileAttributesW(path)==INVALID_FILE_ATTRIBUTES) {
        DWORD error=GetLastError();
        return error==ERROR_PATH_NOT_FOUND || error==ERROR_FILE_NOT_FOUND;
    }
    FILE* file=_wfopen(path,L"rb");
    if(!file) return false;
    char line[512];
    bool ok=true;
    while(fgets(line,sizeof line,file)) {
        if(conflicting(line)) { ok=false; break; }
    }
    ok=ok && !ferror(file);
    fclose(file);
    return ok;
}
// VISE 0.9.5 exports the legacy hookInstall symbol as a no-op.
// Route through the official plugin API, retaining the same build checks.
bool registerDrive() {
    const auto& entry=layout::checks[0];
    if(!usingVise()) {
        return hookInstall(module,base+layout::update,reinterpret_cast<void*>(update),
                           &original,entry.bytes,sizeof entry.bytes)>0 && original;
    }
    const auto* host=viseHost;
    if(!host) {
        logLine("[NativeAutoDrive] VISE entry not initialized.");
        return false;
    }
    int32_t present=0;
    if(host->query_capability(host->ctx,{"hooks",5},&present)!=VISE_OK || !present) {
        logLine("[NativeAutoDrive] VISE hooks capability unavailable.");
        return false;
    }
    vise_hook_desc_v1 desc{};
    desc.size=sizeof desc;
    desc.target_rva=layout::update;
    desc.detour=reinterpret_cast<void*>(update);
    desc.original=&original;
    desc.expected=entry.bytes;
    desc.expected_len=sizeof entry.bytes;
    vise_handle_t handle{};
    auto status=host->register_hook(host->ctx,&desc,&handle);
    // The host can be temporarily busy. Only retry that specific result.
    for(int retry=0;status==VISE_ERR_UNAVAILABLE && retry<3;++retry) {
        scriptWait(0);
        if(host!=viseHost) return false;
        status=host->register_hook(host->ctx,&desc,&handle);
    }
    if(status!=VISE_OK || !vise_handle_valid(handle) || !original) {
        char msg[160];
        snprintf(msg,sizeof msg,"[NativeAutoDrive] VISE register_hook: %s, valid=%d, original=%d",
                 vise_status_name(status),vise_handle_valid(handle),original!=nullptr);
        logLine(msg);
        return false;
    }
    logLine("[NativeAutoDrive] VISE register_hook OK");
    return true;
}

bool install() {
    if(!homeAvailable()) {
        logLine("[NativeAutoDrive] Home conflict or unreadable Kerosene settings. Disabled.");
        return false;
    }
    size_t bytes=0;
    base=static_cast<Byte*>(getGameImage(&bytes));
    if(!layout::matches(base,bytes,getGameVersion())) {
        logLine("[NativeAutoDrive] Build or player-drive signature mismatch. Disabled.");
        return false;
    }
    if(!nativeExists(layout::cinematic) || !nativeExists(disableAction) || !nativeExists(layout::canDrive) || !nativeExists(layout::active) || !nativeExists(layout::visible)) {
        logLine("[NativeAutoDrive] Required native absent. Disabled."); return false;
    }
    driverFor=reinterpret_cast<Resolve>(base+layout::resolveDriver);
    settingsFor=reinterpret_cast<Resolve>(base+layout::scriptSettings);
    nativeStop=reinterpret_cast<Release>(base+layout::release);
    if(!registerDrive()) {
        logLine("[NativeAutoDrive] Drive dispatcher unavailable. Disabled."); return false;
    }
    hud::connect(viseHost);
    keyboardHandlerRegister(key);
    registered=true;
    InterlockedExchange(&listening,1);
    logLine("[NativeAutoDrive] 0.2.6 | Home | Mouse1 - / Mouse2 + | WASD / hold X exit | Tab and radio passthrough");
    return true;
}
void run() {
    bool ok=install();
    if(!ok) inform(Event::unsupported);
    for(;;) {
        if(ok) frame();
        scriptWait(ok?0:5000);
    }
}
}
VISE_PLUGIN_ENTRY(const vise_host_api_v1* host,vise_plugin_info_v1* info) {
    if(!info) return VISE_ERR_INVALID_ARG;
    if(!vise_host_compatible(host)) return VISE_ERR_ABI_MISMATCH;
    if(!host->query_capability || !host->register_hook) return VISE_ERR_NOT_SUPPORTED;
    *info={sizeof(*info),VISE_ABI_MAJOR,VISE_ABI_MINOR,{"NativeAutoDrive",15},{"0.2.6",5},{"Local",5}};
    viseHost=host;
    return VISE_OK;
}

VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1*) {
    hud::hide();
    InterlockedExchange(&listening,0);
    InterlockedExchange(&involved,0);
    viseHost=nullptr;
}

extern "C" BOOL WINAPI DllMain(HINSTANCE self,DWORD reason,LPVOID) {
    if(reason==DLL_PROCESS_ATTACH) {
        module=self;
        unloadHandlerRegister(self,cleanup);
        scriptRegister(self,run);
    } else if(reason==DLL_PROCESS_DETACH) {
        if(registered) keyboardHandlerUnregister(key);
        scriptUnregister(self);
    }
    return TRUE;
}
