// Optional observation on the game script thread. Never drive behavior from
// these readings. A missing key differs from a present false/zero value.
namespace observe {
using Component=void*(*)(U);
using Board=void*(*)(void*);
using TryBool=unsigned char(*)(void*,L,unsigned char*);
using TryFloat=unsigned char(*)(void*,L,float*);
Component component=nullptr;
Board board=nullptr;
TryBool readBool=nullptr;
TryFloat readFloat=nullptr;
constexpr L animation=1ull<<32,script=2ull<<32;
bool available=false;
bool bind(){
    if(!life::bound)return false;
    size_t size=0;
    auto base=static_cast<unsigned char*>(getGameImage(&size));
    if(!base || size!=0xB06D000)return false;
    __try {
#define SIG(name,addr,...) {constexpr unsigned char bytes[]={__VA_ARGS__}; if(memcmp(base+addr,bytes,sizeof bytes))return false;}
#include "observe.inc"
#undef SIG
    } __except(EXCEPTION_EXECUTE_HANDLER){return false;}
#ifdef IV_SIM
    HMODULE host=GetModuleHandleW(L"ViceHook.dll");
#define OBS(name,Type) name=reinterpret_cast<Type>(reinterpret_cast<void*>(GetProcAddress(host,"obs_" #name)))
    OBS(component,Component);OBS(board,Board);OBS(readBool,TryBool);OBS(readFloat,TryFloat);
#undef OBS
#else
#define SIG(name,addr,...) [[maybe_unused]] constexpr U name##Addr=addr;
#include "observe.inc"
#undef SIG
    component=reinterpret_cast<Component>(base+componentAddr);
    board=reinterpret_cast<Board>(base+boardAddr);
    readBool=reinterpret_cast<TryBool>(base+readBoolAddr);
    readFloat=reinterpret_cast<TryFloat>(base+readFloatAddr);
#endif
    return component && board && readBool && readFloat;
}
struct Inputs {
    char code='?',anim='?',shortPulse='?',longPulse='?',injured='?',useGeneric='?';
    float timer=0;
    bool hasTimer=false;
};
char flag(void* b,L id){
    unsigned char v=0;
    return readBool(b,id,&v)?(v?'1':'0'):'?';
}
bool sample(Ped p,Inputs& v){
    __try {
        auto e=life::resolve(&p);
        if(!e)return false;
        auto c=component(*reinterpret_cast<U*>(e+0x9c));
        if(!c)return false;
        auto b=board(c);
        // Only interpret other keys if the known script flag matches.
        if(!b || flag(b,script|painKey)!='1')return false;
        v.code=flag(b,0xC1663F52);
        v.anim=flag(b,animation|0xC1663F52);
        v.shortPulse=flag(b,animation|0x40F3E477);
        v.longPulse=flag(b,animation|0xDF6DBF31);
        v.useGeneric=flag(b,0xD352CB28); // UseGenericInjured (Code), separate from SCRIPT
        v.injured=flag(b,animation|0xB57F6FBA);
        v.hasTimer=readFloat(b,animation|0x445B063D,&v.timer) && isfinite(v.timer);
        return true;
    } __except(EXCEPTION_EXECUTE_HANDLER){
        available=false;trace("optional fidget reads unavailable");return false;
    }
}
struct Watch {
    Inputs last{};
    U lastLog=0,windows=0,injuryWindows=0;
    bool seen=false,missing=false;
    void poll(Actor a,Motion m,U now,const Clip* hit,const Probe& base){
        if(!available)return;
        Inputs v;
        if(!sample(a.ped,v)){
            if(!missing)trace("%s fidget inputs unknown",a.label());
            missing=true;return;
        }
        bool pulse=v.shortPulse=='1' && (!seen || missing || last.shortPulse!='1');
        if(pulse)++windows;
        if(v.injured=='1' && (!seen || missing || last.injured!='1'))++injuryWindows;
        if(!seen || missing || now-lastLog>=2000 || last.code!=v.code || last.anim!=v.anim ||
           last.useGeneric!=v.useGeneric || last.longPulse!=v.longPulse ||
           last.shortPulse!=v.shortPulse || last.injured!=v.injured || last.hasTimer!=v.hasTimer){
            char time[24]="?";
            if(v.hasTimer)snprintf(time,sizeof time,"%.3f",v.timer);
            // Eligibility is not proof of entry. An outgoing clip can still
            // blend while a block flag is set or a different gait is active.
            const char* state=v.code=='1'||v.anim=='1'?"blocked":
                v.shortPulse=='0'?"waiting":v.shortPulse=='1'?"pulse":"unknown";
            trace("%s fidget gait=%u BlockFidgets(code/anim)=%c/%c PainTimer=%s short=%c long=%c injured=%c input=%s pulses=%u observed=%s UseGenericInjured=%c injuredSignals=%u",
                  a.label(),U(m),v.code,v.anim,time,v.shortPulse,v.longPulse,v.injured,state,windows,hit?hit->part:"unknown",v.useGeneric,injuryWindows);
            if(pulse || (v.injured=='1' && (!seen || missing || last.injured!='1')))
                trace("%s signal gait=%u base=%08X request=%.3f result=%.3f short=%c injured=%c timer=%s matched=%s",
                      a.label(),U(m),base.type,base.request,base.result,v.shortPulse,v.injured,time,
                      hit?hit->part:"unknown");
            lastLog=now;
        }
        last=v;seen=true;missing=false;
    }
};
}
