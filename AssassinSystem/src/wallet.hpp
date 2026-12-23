#pragma once
#include "credit.hpp"

// Xbox 1.0.2.1 character transaction ABI and signature data adapted from Kerosene
// 0.10.1 src/wallet.cpp (MIT, NOTICE-Kerosene.txt). Never set the cash field directly.
namespace assassin {
struct StoryWallet {
    unsigned char* base;
    bool fault;
#define ENTRY(name,offset,...) static constexpr U name=offset;
#include "wallet.inc"
#undef ENTRY
    bool bind(){
        size_t bytes=0;
        base=static_cast<unsigned char*>(getGameImage(&bytes));
        if(!base || fault || bytes<0x0B06D000 || getGameVersion()!=1794606036)return false;
        __try {
#define ENTRY(name,offset,...) {constexpr unsigned char sig[]={__VA_ARGS__}; if(memcmp(base+offset,sig,sizeof sig))return false;}
#include "wallet.inc"
#undef ENTRY
            return true;
        } __except(EXCEPTION_EXECUTE_HANDLER){fault=true;return false;}
    }
    bool read(const Frame& f,Purse& p){
        if(fault || !base || !f.free || !valid(f.hero) || !exists(f.ped) ||
           PLAYER_PED_ID.operator()<Entity>()!=f.ped || GET_PLAYER_CHARACTER_HASH(GET_PLAYER_INDEX())!=f.hero)
            return false;
        alignas(16) Entity ped=f.ped;
        __try {
            auto entity=reinterpret_cast<L(*)(const Entity*)>(base+PedEntity)(&ped);
            if(!entity || entity!=*reinterpret_cast<L*>(base+0xAB56E38))return false;
            U handle=*reinterpret_cast<const U*>(entity+0x9c);
            if(!handle)return false;
            L inv=reinterpret_cast<L(*)(U)>(base+EntityFromHandle)(handle);
            if(!inv)return false;
            L query=*reinterpret_cast<L*>(inv+0x198);
            U id=*reinterpret_cast<U*>(inv+12);
            L storage=*reinterpret_cast<L*>(inv+16);
            if(!query || !storage || !reinterpret_cast<U(*)(U,L)>(base+Ready)(id,storage))return false;
            Time bal=reinterpret_cast<Time(*)(L)>(base+InventoryCash)(inv);
            if(bal<0 || bal>20000 || bal!=reinterpret_cast<Time(*)()>(base+Cash)())return false;
            p={inv,query,bal};
            return true;
        } __except(EXCEPTION_EXECUTE_HANDLER){fault=true;return false;}
    }
    Transfer credit(const Frame& f,const Purse& old,U amount){
        Purse p{};
        if(amount<500 || amount>2000 || !read(f,p) || !p.same(old) || p.cash!=old.cash ||
           p.cash+amount>20000)return Transfer::refused;
        __try {
            const U empty=*reinterpret_cast<U*>(base+0x0AB3CD80);
            U ticket=empty;
            const unsigned char flags=0;
            using Post=void(*)(L,U*,U,Time,U,const unsigned char*);
            reinterpret_cast<Post>(base+Pay)(p.query,&ticket,0x7C407083,amount,0xBC9403C8,&flags);
            return ticket!=empty?Transfer::accepted:Transfer::refused;
        } __except(EXCEPTION_EXECUTE_HANDLER){fault=true;return Transfer::uncertain;}
    }
    void notify(){
        if(fault || !base)return;
        __try {
            using Amount=Time(*)();
            using Report=void(*)(Time,Time,Time,Time);
            reinterpret_cast<Report>(base+Hud)(reinterpret_cast<Amount>(base+Total)(),
                reinterpret_cast<Amount>(base+Cash)(),reinterpret_cast<Amount>(base+Stash)(),
                reinterpret_cast<Amount>(base+Bank)());
        } __except(EXCEPTION_EXECUTE_HANDLER){fault=true;}
    }
};
}
