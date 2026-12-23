#pragma once
#include <stdint.h>

namespace gear {
using U = uint32_t;
using L = uint64_t;
struct Entity {
    L a,b;
    explicit operator bool() const {return a||b;}
    bool operator==(Entity o) const {return a==o.a && b==o.b;}
    bool operator!=(Entity o) const {return !(*this==o);}
};
static_assert(sizeof(Entity)==16);
constexpr U Jason=0x072B3FF4, Lucia=0xD058819F;
constexpr U maleKey=0x041D76C2, femaleKey=0x0D0E13AA;
constexpr U slots[]={0x831E3BE5,0xC9843C43,0xE4B1CF68}; // back, left, right
constexpr L duffleA=0xCC8B2EC5037E818DULL, duffleB=0x419A2B6C5F4CEA18ULL;
enum class Kind { None, Bicycle, Skate, OffRoad, Half, Open, Sport, Flight };
struct Model { L hash; Kind kind; };
constexpr Model models[]={
#include "vehicles.inc"
};
inline Kind kindOf(L h){
    // The wardrobe script excludes bison4 and a second special model.
    if(h==0x6034E585C058FD02ULL || h==0x272CFEA2B47C0A26ULL) return Kind::None;
    for(auto m:models) if(m.hash==h) return m.kind;
    return Kind::None;
}
inline U helmet(Kind k, bool male, U prior){
    if(k==Kind::None) return 0;
    if(k==Kind::Skate) return male?0xBDBCCAD3:0xA2CEE74C;
    if(k==Kind::OffRoad && male) return 0xDC20DCA0;
    if(k==Kind::Half){
        // Preserve the special black biker helmet only when already selected.
        U biker=male?0x247B4D11:0xC3A45326;
        if(prior==biker) return prior;
        return male?0x28C5D58E:0xA1730F3C;
    }
    return male?0x79485834:0x431EBB22;
}

struct Actor { Entity ped; U character; bool male; Entity vehicle; L model; };
struct Session {
    Entity vehicle;
    U key, before, applied;
    bool existed, owned, yielded;
    unsigned attempts;
    template<class Host> void release(Host& h){
        if(owned && h.validVehicle(vehicle) && h.registered(key) &&
           h.has(vehicle,key) && h.read(vehicle,key)==applied){
            if(existed) h.write(vehicle,key,before);
            else h.erase(vehicle,key);
        }
        *this={};
    }
    template<class Host> void update(Host& h, Actor a){
        const Kind kind=kindOf(a.model);
        const U prop=a.male?maleKey:femaleKey;
        if(!a.vehicle || kind==Kind::None || !h.registered(prop)) return;
        if(!vehicle){ vehicle=a.vehicle; key=prop; }
        if(yielded || attempts>=3) return;
        const bool present=h.has(vehicle,key);
        const U value=present?h.read(vehicle,key):0;
        if(owned){
            if(present && value==applied) return;
            // Respect a later game or wardrobe change. Never fight another mod.
            owned=false; yielded=true;
            return;
        }
        applied=helmet(kind,a.male,value);
        if(value==applied){ yielded=true; return; }
        existed=present; before=value;
        ++attempts;
        owned=h.write(vehicle,key,applied);
        if(owned) h.selected(a,applied);
    }
};

struct Engine {
    Session sessions[2]; // match by vehicle and original script decorator, not control order
    template<class Host> void step(Host& h,Actor active,Actor partner){
        Actor next[2]={};
        if(active.ped && (active.character==Jason || active.character==Lucia)){
            const bool other=partner.ped && partner.ped!=active.ped &&
                partner.character==(active.character==Jason?Lucia:Jason);
            next[0]=active;
            if(other && (partner.vehicle!=active.vehicle || partner.male!=active.male)) next[1]=partner;
            h.bags(active);
            if(other) h.bags(partner);
        }
        // Two custom character models can have the same IS_PED_MALE result.
        for(auto& s:sessions){
            if(!s.vehicle) continue;
            bool keep=false;
            for(auto a:next){
                if(a.vehicle==s.vehicle && (a.male?maleKey:femaleKey)==s.key &&
                   kindOf(a.model)!=Kind::None) keep=true;
            }
            if(!keep) s.release(h);
        }
        for(auto a:next){
            if(!a.vehicle || kindOf(a.model)==Kind::None) continue;
            Session* slot=nullptr;
            for(auto& s:sessions){
                if(!s.vehicle) slot=&s;
                if(s.vehicle==a.vehicle && s.key==(a.male?maleKey:femaleKey)){slot=&s;break;}
            }
            if(slot) slot->update(h,a);
        }
    }
};
}
