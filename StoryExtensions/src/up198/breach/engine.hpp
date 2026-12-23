// SPDX-License-Identifier: GPL-3.0-or-later
// Door fields and slot API adapted from viper-mods/mod-open-all-doors 0.2.0.
// Mission predicates use StreetLaw 0.1.0 and the local 1.0.2.1 mission flag.
#pragma once
#include <cstdint>
#include <cstring>
#include <cmath>
#include <cstdio>
#include <initializer_list>
#include <vise.h>
#include <vise_natives.hpp>
namespace breach {
namespace N = vise::natives;
using U=uint32_t;
using Q=uint64_t;
using Addr=uintptr_t;
struct Handle { Q a{},b{}; bool operator==(const Handle&) const=default; explicit operator bool()const{return a!=0;} };
struct Pos {
    float x{},y{},z{};
    bool valid() const {return std::isfinite(x)&&std::isfinite(y)&&std::isfinite(z);}
    float dist2(Pos o)const{return (x-o.x)*(x-o.x)+(y-o.y)*(y-o.y)+(z-o.z)*(z-o.z);}
};
inline U bits(float f){U u;memcpy(&u,&f,4);return u;}
inline Q pair(float x,float y){return bits(x)|(Q(bits(y))<<32);}
struct Result{
    Q lo{},hi{};
    Pos pos()const{Pos p;memcpy(&p,this,sizeof(p));return p;}
    Handle handle()const{return {lo,hi};}
    U word()const{return U(lo);}
    bool yes()const{return word()!=0;}
};
struct Layer{U mask{},value{};bool operator==(const Layer&)const=default;};
constexpr U Locks=0x380001;
constexpr Layer prepare{Locks|0x1fc0|0x800000,1|0x400|0x800000};
constexpr Layer passage{Locks,0};
struct Request {U mask,value,clear;};
struct State {
    Q key{}; Addr object{}; U flags{}; Layer slot{}; bool script{};
    bool locked()const{return (flags&0x280000)==0x80000 || (flags&0x300001)!=0;}
};
struct Game {
    const vise_host_api_v1* api{};
    Addr base{};
    bool fault{};
    void log(const char *msg,Q door=0,U detail=0) const {
        if(!api||!api->log)return;
        char line[360];
        snprintf(line,sizeof line,"[DoorBreach] %s | door=%016llX info=%u",msg,(unsigned long long)door,detail);
        api->log(api->ctx,VISE_LOG_INFO,{line,strlen(line)});
    }
    Result call(Q hash,std::initializer_list<Q> args={},bool cleanup=false) {
        if((fault&&!cleanup)||!api)return {};
        vise_native_ctx_v1 c{};c.size=sizeof c;
        for(auto a:args)c.args[c.arg_count++]=a;
        auto status=api->invoke_native(api->ctx,hash,&c);
        if(status!=VISE_OK){if(!fault)log("原生调用失败，已停用。下列编号为接口",hash,status);fault=true;return {};}
        return {c.returns[0],c.returns[1]};
    }
    static bool sane(Addr x){return x>=65536 && x<0x0000800000000000ULL;}
    template<class T>static bool read(Addr a,T& out){
        if(!sane(a))return false;
        __try { memcpy(&out,(const void*)a,sizeof(T));return true; }
        __except(1){return false;}
    }
    bool match(U rva,const char* bytes,size_t size)const{
        __try{return memcmp((const void*)(base+rva),bytes,size)==0;}__except(1){return false;}
    }
    bool bind(){
        vise_target_image_info_v1 ti{};ti.size=sizeof ti;
        if(api->target_image(api->ctx,&ti)!=VISE_OK||!ti.base_address)return false;
        base=ti.base_address;
        bool ok=ti.coff_timestamp==1794606036 && ti.image_size==184995840 &&
          ti.build.data&&ti.build.len==7&&!memcmp(ti.build.data,"1.0.2.1",7) &&
          match(0x686700,"\x41\x57\x41\x56\x41\x54\x56\x57\x53\x48\x83\xec",12) &&
          match(0x1360120,"\x41\x57\x41\x56\x41\x55\x41\x54\x56\x57\x55\x53",12) &&
          match(0x1219100,"\x56\x57\x53\x48\x83\xec\x30\x48\x89\xce\x0f\xb7",12) &&
          match(0x135f2e0,"\x44\x8b\x0d\xb1\x35\x8c\x06\x45\x85\xc9\x74\x2e",12) &&
          match(0x135f2e0+19,"\x4c\x8b\x15\x96\x35\x8c\x06",7) &&
          match(0x29d5eb0,"\x0f\xb7\x05\xa9\x19\x42\x07\x48\x85\xc0\x74\x27\x48\x8b\x0d\x95\x19\x42\x07",19) &&
          match(0x3e95de0,"\x38\x0d\x52\xb0\xfa\x05\x74\x06\x88\x0d\x4a\xb0\xfa\x05\xc3",15);
        if(!ok){log("版本或门系统签名不符，停用");fault=true;base=0;return false;}
        log("1.0.2.1 核验通过，原生破门试装版已就绪");
        return true;
    }
    bool freeRoam()const{
        uint8_t flag;uint16_t count;Addr table;
        if(!read(base+0x9e40e38,flag)||flag ||!read(base+0x9df7860,count)||!count||count>4096||
           !read(base+0x9df7858,table)||!sane(table))return false;
        bool live=false;
        for(U i=0;i<count;++i){
            Addr t;U id,hash;uint8_t state;
            if(!read(table+i*8,t))return false;
            if(!sane(t))continue;
            if(!read(t+840,id)||!read(t+836,state))return false;
            if(!id||state<1||state>3)continue;
            if(!read(t+0x2b8,hash)||hash==0xb63fe7d7)return false;
            live=true;
        }
        return live;
    }
    // _GET_DOOR_FROM_ENTITY returns a 64-bit door ID, whereas _BREACH_DOOR
    // takes the 32-bit script key. Read the game's index; never truncate an ID.
    U scriptKey(Q id){
        Addr buckets; U count;
        if(!id||!read(base+0x7c22890,buckets)||!sane(buckets)||!read(base+0x7c22898,count)
           ||!count||count>262144)return 0;
        U nodes=0;
        for(U i=0;i<count;++i){
            Addr p;if(!read(buckets+8*i,p))return 0;
            for(int depth=0;p&&depth<96;++depth){
                struct Mapping{U key,pad;Q id;Addr next;} item;
                if(!sane(p)||++nodes>262144||!read(p,item)||item.next==p)return 0;
                if(item.id==id&&item.key&&item.key%count==i &&
                   call(N::OBJECT::_GET_DOOR_FROM_HASH,{item.key}).lo==id)return item.key;
                p=item.next;
            }
        }
        return 0;
    }
    Addr find(Q id)const{
        if(!id||!base)return 0;
        __try{return reinterpret_cast<Addr(*)(Q)>(base+0x686700)(id);}
        __except(1){return 0;}
    }
    State inspect(Q id)const{
        State s;Addr p=find(id);U owners[3];
        if(!sane(p)||!read(p+0x10,s.key)||s.key!=id||!read(p+0x34,s.flags)||
           !read(p+0xa0,s.slot)||!read(p+0xd4,owners))return {};
        s.slot.value&=s.slot.mask;
        s.object=p;s.script=owners[0]||owners[1]||owners[2];return s;
    }
    bool replace(Q id,Addr expected,Layer from,Layer to){
        State s=inspect(id);
        if(!expected||s.object!=expected||s.slot!=from||(to.mask&&s.script))return false;
        __try{
            if(to.mask){
                Request req{to.mask,to.value,from.mask&~to.mask};
                reinterpret_cast<Addr(*)(Addr,uint16_t,const Request*,uint8_t)>(base+0x1360120)(expected,12,&req,0);
            }else reinterpret_cast<void(*)(Addr,uint16_t)>(base+0x1219100)(expected,12);
        }__except(1){fault=true;return false;}
        auto after=inspect(id);
        return after.object==expected&&after.slot==to;
    }
};
}

