// SPDX-License-Identifier: GPL-3.0-only
// 1.0.2.1 HUD fields checked against skuza-oss/vodka v0.9.0, mouselook.rs.
// Only read the current process. A stale pointer or an unknown layout means closed.
#pragma once
#include <windows.h>
#include <stdint.h>
namespace hud {
using Address=uintptr_t;
constexpr Address manager=0x0999abd8, standardState=0x04df8430;
constexpr uint32_t quick=0x2c790e9c, pause=0x01c46ad2, shop=0x4ce02008;
template<class T> bool read(Address addr,T& out){
    SIZE_T got=0;
    return addr>=65536 && addr<0x800000000000ULL &&
        ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<const void*>(addr),
                          &out,sizeof out,&got) && got==sizeof out;
}
struct Entry {uint32_t key,pad; Address component;};
struct Display {uint32_t flags;uint16_t hidden;uint8_t state,reserved;};
static_assert(sizeof(Entry)==16 && sizeof(Display)==8);
enum class Status {Unknown, Hidden, Visible};
struct Table {
    Address base,items;
    unsigned count;
    Status query(uint32_t key) const {
        unsigned lo=0,hi=count;
        while(lo<hi){
            unsigned mid=lo+(hi-lo)/2;
            Entry row{};
            if(!read(items+sizeof(row)*mid,row))return Status::Unknown;
            if(row.key<key){lo=mid+1;continue;}
            if(row.key>key){hi=mid;continue;}
            Address vtable,method;
            Display d;
            if(!read(row.component,vtable)||!read(vtable+0x28,method)||
               method!=base+standardState||!read(row.component+0x34,d))return Status::Unknown;
            return d.state==2 && d.hidden==0 && (d.flags&3)!=1 ? Status::Visible : Status::Hidden;
        }
        return Status::Unknown;
    }
};
inline bool open(Address base){
    const Address blocks[]={0x09848c01,0x0abbe2e0,0x0abbe2e1,0x07446278};
    for(Address offset:blocks){
        uint8_t flag;
        if(!read(base+offset,flag)||flag)return false;
    }
    Address mgr,items;
    uint16_t n;
    if(!read(base+manager,mgr)||!read(mgr+0x20,items)||!read(mgr+0x28,n)||!n||n>4096)
        return false;
    Table t{base,items,n};
    // As in the runner, pause and shop components are optional. Quick must match.
    return t.query(quick)==Status::Visible && t.query(pause)!=Status::Visible &&
           t.query(shop)!=Status::Visible;
}
}
