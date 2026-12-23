// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "sleep_keys.h"
// shared 99B7B4, 50E7E0, 50E8C2 and 4F5E50 (Xbox 1.0.2.1).
// The game's player interaction group owns presentation and key mapping.
enum SleepAction { PERIOD, SNOOZE, GO_BACK, SLEEP_ACTIONS };
static const uint32_t verbs[]={0x10e20ab0u,0x4c059837u,0x7576ae41u};
static const uint32_t labels[]={0xebaad40au,0x6c32beeau,0x847afb8au};
static const unsigned wakeHours[]={6,12,18,0};
static const uint32_t wakeLabels[]={0xb0a67b9fu,0x502acf06u,0x0ab01db2u,0x22b4cdf1u};
static bool car_bindings_ok(void){
    for(int i=CAR_MODEL;i<COUNT_IDS;i++){
        const struct Binding *b=bindings+i;
        if(memcmp(game+b->addr+b->offset,&b->hash,8))return false;
    }
    return !memcmp(game+0x3758bee,"\x48\x8b\x4c\x07\x28",5)
        && !memcmp(game+0x14bfee6,"\x48\x8b\x01\x44\x8b\x40\x1c",7)
        && !memcmp(game+0x14bff3c,"\x49\xb8\xd9\xb0\xed\x10\xd4\xd3\x9e\xfb",10);
}
static unsigned next_period(unsigned hour){
    if(hour>=15 && hour<18)return 3;
    if(hour>=9 && hour<15)return 2;
    if(hour>=3 && hour<9)return 1;
    return 0;
}
static unsigned sleep_hours(unsigned slot,unsigned hour){
    unsigned n=(wakeHours[slot]+24-hour)%24;
    return n?n:1;
}
static unsigned change_period(unsigned slot,unsigned hour,bool shorter){
    unsigned selected=slot,best=25,current=sleep_hours(slot,hour);
    for(unsigned i=0;i<4;i++){
        if(i==slot)continue;
        unsigned d=sleep_hours(i,hour);
        unsigned distance=(shorter?current+24-d:d+24-current)%24;
        if(distance && distance<best){selected=i;best=distance;}
    }
    return selected;
}
// The formatter (3758BB0/14BFEE0) reads a transient array of boxed
// HashString and int. No VM pointers persist across script callbacks.
typedef struct {uint64_t pad[2],name;uint32_t reserved,kind;} SleepType;
typedef struct {const SleepType *type;uint64_t value;} SleepBox;
typedef struct {uint64_t header,count,stride,pad[2];const SleepBox *items[2];} SleepArgs;
_Static_assert(offsetof(SleepType,kind)==0x1c && offsetof(SleepType,name)==0x10 &&
    offsetof(SleepBox,value)==8 && offsetof(SleepArgs,items)==0x28 &&
    offsetof(SleepArgs,count)==8 && offsetof(SleepArgs,stride)==16,"Sleep script ABI changed");
typedef struct {
    uint32_t group,option[SLEEP_ACTIONS],controls;
    PageKeys keys;
    bool changing,navIssued;
    unsigned held,queued;
    uint32_t queuedAt;
    unsigned hour,slot,sample,stable;
    uint32_t opened,lastReady;
    bool observed,confirmHeld;
} SleepMenu;
static bool set_sleep_label(SleepMenu *m,enum SleepAction action){
    static const SleepType hash={.name=0xfb9ed3d410edb0d9ULL},integer={.kind=0x8000000bu};
    SleepBox period={&hash,wakeLabels[m->slot]},duration={&integer,sleep_hours(m->slot,m->hour)};
    SleepArgs args={.stride=8,.count=action==SNOOZE?2:0,.items={&period,&duration}};
    uintptr_t text=CALL(SLEEP_LABEL,0,labels[action],(uintptr_t)&args).a;
    if(!text || VAL(LABEL_EMPTY,text)){
        char line[90];
        snprintf(line,sizeof line,"Car sleep: label[%u] hash=%08x %s.",(unsigned)action,labels[action],text?"empty":"missing");
        event(line);return false;
    }
    CALL(CHOICE_TEXT,m->option[action],text);
    if(action==SNOOZE){
        char line[108];
        snprintf(line,sizeof line,"Car sleep: group=%u wake=%02u:00 duration=%u.",m->group,
                 wakeHours[m->slot],(unsigned)duration.value);
        event(line);
    }
    return true;
}
static bool sleep_owned(const SleepMenu *m){
    if(!m->group || !VAL(GROUP_VALID,m->group))return false;
    for(unsigned i=0;i<SLEEP_ACTIONS;i++)
        if(m->option[i] && (uint32_t)VAL(CHOICE_BY_NAME,m->group,verbs[i])!=m->option[i])return false;
    return true;
}
static void close_sleep_menu(SleepMenu *m){
    end_page_keys();
    if(sleep_owned(m))CALL(GROUP_FREE,m->group);
    if(m->controls && VAL(CONTROLS_EXIST,m->controls) && !VAL(RELEASE_CONTROLS,m->controls))
        event("Car sleep: could not release sleep controls.");
    m->controls=0;m->group=0;
}
static bool open_sleep_menu(SleepMenu *m,Entity ped,uint32_t now){
    m->hour=U32(0xab5cdd0);
    if(m->hour>=24)return false;
    m->slot=next_period(m->hour);
    m->sample=UINT_MAX;m->opened=m->lastReady=now;
    // shared 99B7B4 creates the player group before entering case 1.
    m->group=VAL(SLEEP_GROUP,0xaf7c55a7u,0,0,REF(ped),0,0,1,0,0,0,0);
    if(!sleep_owned(m)){event("Car sleep: interaction group unavailable.");return false;}
    // droneRace 009204. Request only the stationary interaction group.
    // Omit the separate temporary notification bar context 9FC5163A.
    CALL(GROUP_FLAG,m->group,0xe84184d0u);
    // shared 99B7B4 -> 4F53F8 -> 2DE9EA. Use the native menu input map.
    // Only the low byte is the validity sentinel. Keep the full token.
    uint32_t controls=VAL(SLEEP_CONTROLS,0x38d81794u,2,0);
    if(!(controls&0xffu) || !VAL(CONTROLS_EXIST,controls)){
        event("Car sleep: sleep control request unavailable.");return false;
    }
    m->controls=controls;
    for(unsigned i=0;i<SLEEP_ACTIONS;i++){
        uint32_t opt=VAL(ADD_CHOICE,m->group,verbs[i]);
        if(!opt || opt==UINT32_MAX){event("Car sleep: option unavailable.");return false;}
        m->option[i]=opt;
        CALL(OPTION_FLAG,opt,0xc1f3cfa4u);
        CALL(OPTION_FLAG,opt,0x64bc5360u);
        CALL(OPTION_FLAG,opt,0x0176e28bu);
        CALL(GRANT_CHOICE,opt);
        if(!set_sleep_label(m,i)){event("Car sleep: localized text unavailable.");return false;}
    }
    if(!sleep_owned(m)){event("Car sleep: option lookup mismatch.");return false;}
    begin_page_keys(&m->keys);
    char line[135];
    snprintf(line,sizeof line,"Car sleep: controls=%08x native group=%u change=%u sleep=%u back=%u.",
        m->controls,m->group,m->option[PERIOD],m->option[SNOOZE],m->option[GO_BACK]);
    event(line);
    return true;
}
// Xbox 1.0.2.1, 20F4A70 -> 5071430. Observe the exact objects the
// game's readiness predicate tests. Never retain pointers, write fields,
// or drive input from this diagnostic. A ready prompt can still be hidden.
static bool sample_sleep_field(uintptr_t base,size_t offset,void *out,size_t size){
    SIZE_T got=0;
    return base && base<=INTPTR_MAX-offset-size &&
        ReadProcessMemory(GetCurrentProcess(),(const void*)(base+offset),out,size,&got) && got==size;
}
static void trace_sleep_action(unsigned option,uintptr_t action){
    uint32_t state[6],busy=0;
    uint64_t flags=0;
    uintptr_t prompt=0;
    if(!sample_sleep_field(action,0x70,state,sizeof state) ||
       !sample_sleep_field(action,0x1f0,&prompt,sizeof prompt))return;
    bool valid=sample_sleep_field(prompt,0xbd8,&busy,sizeof busy) &&
               sample_sleep_field(prompt,0xc0,&flags,sizeof flags);
    char line[160];
    snprintf(line,sizeof line,"Car sleep: action[%u] state70=%u state78=%u state84=%u prompt=%s bd8=%u flags=%016llx.",
        option,state[0],state[2],state[5],valid?"bound":prompt?"unreadable":"absent",busy,(unsigned long long)flags);
    event(line);
}
static bool sleep_probe_supported(void){
    return !(memcmp(game+0x9e4c30,"\x56\x48\x83\xec\x20\xe8\x36\x79\xed\xff\x48\x85\xc0",13) ||
       memcmp(game+0x20f4a77,"\xe8\xb4\x01\x8f\xfe",5) ||
       memcmp(game+0x507147f,"\x48\x8b\x87\xf0\x01\x00\x00\x48\x85\xc0",10));
}
static void trace_sleep_prompt(unsigned option,uint32_t handle){
#ifndef MED_TEST
    if(!sleep_probe_supported()){event("Car sleep: prompt diagnostic unavailable.");return;}
    uintptr_t action=((uintptr_t (*)(uint32_t))(game+0x9e4c30))(handle);
    trace_sleep_action(option,action);
#else
    (void)option;(void)handle;
#endif
}
enum { ALL_CHOICES=(1u<<SLEEP_ACTIONS)-1, PROMPT_LIMIT_MS=1600 };
enum SleepCommand { NO_COMMAND, LONGER, SHORTER, CONFIRM_SLEEP, CANCEL_SLEEP };
enum SleepEdge { UP_EDGE=1, DOWN_EDGE=2, ACCEPT_EDGE=4, CANCEL_EDGE=8 };

// Keep the strict two-sample and option-identity checks for sleep.
// Period browsing has its own input path and cannot advance the clock.
static enum SleepCommand sleep_command(SleepMenu *m,uint32_t now){
    static const uint32_t inputs[]={0x911cb09eu,0x4403f97fu,0x43dbf61fu,0x308588e6u};
    unsigned edges=0;
    for(unsigned i=0;i<ARRAYSIZE(inputs);i++)
        if(VAL(MENU_EDGE,2,inputs[i]))edges|=1u<<i;
    if((edges&CANCEL_EDGE) || VAL(CHOICE_DONE,m->option[GO_BACK]))return CANCEL_SLEEP;

    bool changed=VAL(CHOICE_DONE,m->option[PERIOD])!=0;
    bool confirmed=VAL(CHOICE_DONE,m->option[SNOOZE])!=0;
    bool change=changed && !m->changing,confirm=confirmed && !m->confirmHeld;
    m->changing=changed;m->confirmHeld=confirmed;
    unsigned linked=0,enabled=0,disabled=0;
    for(unsigned i=0;i<SLEEP_ACTIONS;i++){
        if(VAL(CHOICE_DISABLED,m->option[i]))disabled|=1u<<i;
        if(VAL(CHOICE_READY,m->option[i],0))linked|=1u<<i;
        if(VAL(CHOICE_READY,m->option[i],1))enabled|=1u<<i;
    }
    unsigned sample=linked|(enabled<<3)|(disabled<<6);
    if(sample!=m->sample || edges || confirm || change){
        char line[160];
        snprintf(line,sizeof line,"Car sleep: parked group=%u ready=%x strict=%x disabled=%x edges=%x completed=%d/%d elapsed=%u.",
            m->group,linked,enabled,disabled,edges,change,confirm,now-m->opened);
        event(line);m->sample=sample;
    }
    // Direction changes are reversible. Catch a short native press even if
    // this callback missed JUST_PRESSED. Never use held input for accept.
    unsigned held=0;
    for(unsigned i=0;i<2;i++)if(VAL(MENU_PRESSED,2,inputs[i]))held|=1u<<i;
    unsigned nav=edges&(UP_EDGE|DOWN_EDGE);
    if(!nav)nav=held & ~m->held;
    m->held=held|nav; // A delayed held sample belongs to the same edge.
    if(!nav && !held && !changed)m->navIssued=false;
    if(!nav && change && !m->navIssued)nav=held?held:UP_EDGE;
    bool armed=m->stable==2 && now-m->lastReady<=250;
    bool full=linked==ALL_CHOICES && enabled==ALL_CHOICES && !disabled;
    bool directionPulse=linked==(ALL_CHOICES^(1u<<PERIOD)) && enabled==linked && !disabled;
    bool stopKeys=(edges&ACCEPT_EDGE) || confirmed || nav==(UP_EDGE|DOWN_EDGE) ||
                  (!full && !directionPulse);
    unsigned resolved=page_direction(&m->keys,nav,now,stopKeys);
    if(!stopKeys)nav=resolved;
    bool direction=!stopKeys && (nav==UP_EDGE || nav==DOWN_EDGE) &&
                   !(edges&ACCEPT_EDGE) && !confirmed && (full || directionPulse);

    // A real period press briefly removes just the period prompt. Do
    // not charge two new initialization frames for every page turn.
    if(full){
        if(m->stable<2)m->stable++;
        if(m->stable==2){
            m->lastReady=now;
            if(!m->observed){
                m->observed=true;
                event("Car sleep: all three native prompts ready twice.");
            }
        }
    }else if(!(armed && direction))m->stable=0;

    // Only a direction may cross initial HUD setup. Never buffer accept
    // or carry a selection across an interrupted or lost group.
    if(m->queued && (now-m->queuedAt>250 || (!full && !directionPulse) ||
                     confirmed || (edges&ACCEPT_EDGE)))m->queued=0;
    if(direction){
        m->navIssued=true;
        m->queued=nav;m->queuedAt=now;
    }
    if(m->queued && m->stable==2 && (full || direction)){
        unsigned key=m->queued;m->queued=0;
        if(now!=m->queuedAt){
            char line[88];
            snprintf(line,sizeof line,"Car sleep: applied opening direction after %u ms.",now-m->queuedAt);
            event(line);
        }
        return key==DOWN_EDGE?SHORTER:LONGER;
    }
    if(!armed || disabled || linked!=enabled || changed || nav ||
       (confirmed && !confirm))return NO_COMMAND;
    if(edges==ACCEPT_EDGE && linked==(ALL_CHOICES^(1u<<SNOOZE)))return CONFIRM_SLEEP;
    if(full && confirm && (!edges || edges==ACCEPT_EDGE))return CONFIRM_SLEEP;
    return NO_COMMAND;
}
