#pragma once
#include "bridge.hpp"
#include <stddef.h>
#include <wchar.h>
namespace assassin {
// One file per verified save identity. No game handles or pointers on disk.
struct Snapshot {
    U magic,version;
    L identity;
    State state;
    U check;
};
inline U checksum(const Snapshot& save){
    U x=2166136261u;
    auto raw=reinterpret_cast<const unsigned char*>(&save);
    for(size_t i=0;i<offsetof(Snapshot,check);++i) x=(x^raw[i])*16777619u;
    return x;
}
inline bool sane(const State& s){
    auto& c=s.job;auto& h=s.hunt;
    if(c.site>=siteCount || c.count>2 || c.sent>1 || c.next<0 || (c.count && !c.serial))return false;
    for(U i=0;i<c.count;++i){
        auto& t=c.target[i];
        auto& m=models[U(sites[c.site].setting)];
        if((t.model!=m[0] && t.model!=m[1]) || t.dollars<500 || t.dollars>2000 ||
          U(t.result)>U(Result::paid) || (t.result>=Result::owed?!valid(t.who):t.who!=none))return false;
    }
    if(h.count>5 || h.drive>1 || h.spawned>1 || h.last<0 || h.nextRoll<0 || h.blockedUntil<0)return false;
    U mask=(1u<<h.count)-1;
    return ((h.alive|h.silenced|h.formal)&~mask)==0 && (h.engaged&~h.alive)==0 &&
       (h.count?(valid(h.victim)&&h.alive):(h.victim==none && !h.spawned));
}
inline bool store(const wchar_t* file,L identity,const State& s){
    if(!identity || !sane(s)) return false;
    Snapshot save{0x31415341,1,identity,s,0};
    save.check=checksum(save);
    wchar_t tmp[MAX_PATH];
    if(swprintf(tmp,MAX_PATH,L"%ls.new",file)<0)return false;
    HANDLE out=CreateFileW(tmp,GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(out==INVALID_HANDLE_VALUE)return false;
    DWORD n=0;
    bool ok=WriteFile(out,&save,sizeof save,&n,nullptr)&&n==sizeof save&&FlushFileBuffers(out);
    CloseHandle(out);
    return ok && MoveFileExW(tmp,file,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH);
}
inline bool restore(const wchar_t* file,L identity,State& s){
    Snapshot save{};
    HANDLE in=CreateFileW(file,GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(in==INVALID_HANDLE_VALUE) return false;
    DWORD n=0;
    bool ok=GetFileSize(in,nullptr)==sizeof save && ReadFile(in,&save,sizeof save,&n,nullptr);
    CloseHandle(in);
    if(!ok || n!=sizeof save || !identity || save.identity!=identity || save.magic!=0x31415341
       || save.version!=1 || save.check!=checksum(save) || !sane(save.state)) return false;
    s=save.state;return true;
}
}
