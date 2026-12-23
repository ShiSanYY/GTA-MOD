#pragma once
#include "bridge.hpp"
namespace assassin {
namespace phone {
constexpr U version=14150,slots=5280+siteCount*2;
constexpr U group=0x6975B07Cu,sender=0x5554F546u;
constexpr U title=0xEA490927u,displayName=0x425768A7u;
inline U key(const char* name){
    U h=0;
    for(;*name;++name){h=(h+U(*name))*1025u;h^=h>>6;}
    h*=9;h^=h>>11;return h*32769;
}
inline U card(U site,U count){
    if(site>=siteCount || count<1 || count>2)return 0;
    char name[64];
    snprintf(name,sizeof name,"assassinsystem_job_%u_%u",sites[site].id,count);
    return key(name);
}
inline U place(U site){
    if(site>=siteCount)return 0;
    char name[64];
    snprintf(name,sizeof name,"assassinsystem_place_%u",sites[site].id);
    return key(name);
}
struct Span { L data; U count,padding; };
inline bool span(Span list,U expected){return list.data && list.count==expected;}
// These are catalog lookups only. No script-owned pointer is followed, no message is sent.
struct Catalog {
    U members,definitions,coordinates,locations,strings;
    bool thread;
    bool complete()const{
        return thread && members==3 && definitions==2*siteCount && coordinates==definitions
            && locations==definitions && strings==2+3*siteCount;
    }
};
inline Catalog probe(){
    Catalog result{};
    L found=0;
    L address=THREAD_LOOKUP.operator()<L>(group,&found);
    result.thread=address && U(found);
    if(!result.thread)return result;
    Span members=MEMBER_LOOKUP.operator()<Span>(group);
    if(members.data)result.members=members.count;
    result.strings+=DOES_TEXT_LABEL_EXIST(title)!=0;
    result.strings+=DOES_TEXT_LABEL_EXIST(displayName)!=0;
    for(U i=0;i<siteCount;++i){
        result.strings+=DOES_TEXT_LABEL_EXIST(place(i))!=0;
        for(U n=1;n<=2;++n){
            U id=card(i,n);found=0;
            address=GET_TEXT_MESSAGE_DATA.operator()<L>(id,&found);
            if(!address || !U(found))continue;
            ++result.definitions;
            result.coordinates+=span(MESSAGE_COORDS.operator()<Span>(id),1);
            result.locations+=span(MESSAGE_LABELS.operator()<Span>(id),1);
            result.strings+=DOES_TEXT_LABEL_EXIST(id)!=0;
        }
    }
    return result;
}
inline void diagnose(U size,U revision){
    if(revision==4150 && size==5280){
        // Known, pre-existing group and card. Validate the read API without opening the phone.
        constexpr U oldThread=0xD5DC2E21u,oldCard=0x4B880E9Bu;
        L found=0;
        bool thread=THREAD_LOOKUP.operator()<L>(oldThread,&found) && U(found);
        found=0;
        bool definition=GET_TEXT_MESSAGE_DATA.operator()<L>(oldCard,&found) && U(found);
        Span people=thread?MEMBER_LOOKUP.operator()<Span>(oldThread):Span{};
        Span coords=definition?MESSAGE_COORDS.operator()<Span>(oldCard):Span{};
        Span places=definition?MESSAGE_LABELS.operator()<Span>(oldCard):Span{};
        char b[192];
        snprintf(b,sizeof b,"[Assassin] stock card thread=%u members=%u definition=%u coords=%u labels=%u text=%u. No delivery attempted.",
            U(thread),people.data?people.count:0,U(definition),coords.data?coords.count:0,
            places.data?places.count:0,U(DOES_TEXT_LABEL_EXIST(oldCard)!=0));
        logLine(b);
        return;
    }
    if(revision!=version || size!=slots){
        logLine("[Assassin] custom phone catalog not detected. No delivery attempted.");
        return;
    }
    Catalog c=probe();
    char line[210];
    snprintf(line,sizeof line,"[Assassin] phone catalog %s thread=%u members=%u messages=%u coords=%u labels=%u strings=%u. No delivery attempted.",
        c.complete()?"resolved":"incomplete",U(c.thread),c.members,c.definitions,c.coordinates,c.locations,c.strings);
    logLine(line);
}
}
}
