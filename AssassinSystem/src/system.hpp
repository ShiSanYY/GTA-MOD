#pragma once
#include <stdint.h>
#include <math.h>

namespace assassin {
using U = uint32_t;
using L = uint64_t;
using Time = int64_t;
constexpr Time hour=3600, day=24*hour;
enum Hero : U { none=0, jason=0x072B3FF4, lucia=0xD058819F };
inline bool valid(Hero h){return h==jason || h==lucia;}
struct Point {float x,y,z,w;};
inline float horizontal2(Point a,Point b){
    float x=a.x-b.x,y=a.y-b.y;
    return x*x+y*y;
}
inline bool offscreen(Point here,Point spot,bool visible,bool occupied){
    const float d=horizontal2(here,spot);
    return !visible && !occupied && d>300*300 && d<=500*500 && fabsf(spot.z-here.z)<65;
}
struct Random {
    L state;
    U sample(){
        state=state*6364136223846793005ULL+1442695040888963407ULL;
        return U(state>>32);
    }
    U pick(U n){
        U x;
        do {x=sample();} while (x<(-n)%n);
        return x%n;
    }
};
enum class Setting : U {beach,park,plaza};
struct Site {U id; Point pos; Setting setting;};
// Candidate XY anchors only. Never interpret zero altitude as a verified ground.
constexpr Site sites[]={
    {3352,{2023.9f,337.8f,0,0},Setting::beach},
    {5223,{-5909.9f,-6169.3f,0,0},Setting::beach},
    {1606,{-6912.5f,224.2f,0,0},Setting::park},
    {3129,{-1214.6f,36.1f,0,0},Setting::park},
    {630,{-352.3f,-1302.5f,0,0},Setting::park},
    {524,{-474.7f,-167.7f,0,0},Setting::plaza},
    {2961,{-1190.2f,989.5f,0,0},Setting::plaza}
};
constexpr U siteCount=sizeof sites/sizeof sites[0];
constexpr L models[][2]={
    {0x713815a915db4a0aULL,0x21b70666a2511c22ULL}, // local swim
    {0x7a6604249727b63fULL,0xf6d07de836d2458bULL}, // tourist casual
    {0x37e46824de0001a9ULL,0x05fe32fb3876d61dULL}  // corporate formal
};
enum class Result:U {alive,accident,owed,submitted,paid};
struct Target { L model; U dollars; Hero who; Result result; };
struct Message {
    U id, count, location;
    const char *group,*sender,*body;
    Point position;
};
struct Contract {
    U serial,count,site,sent;
    Time next;
    Target target[2];
    bool open() const {
        for(U i=0;i<count;++i) if(target[i].result==Result::alive) return true;
        return false;
    }
    bool outstanding() const {
        for(U i=0;i<count;++i)
            if(target[i].result==Result::owed||target[i].result==Result::submitted) return true;
        return false;
    }
    bool offer(Time now, Random& rng){
        if(open() || outstanding() || now<next) return false;
        const U old=site;
        site=rng.pick(siteCount-(serial!=0));
        if(serial && site>=old) ++site;
        ++serial;
        sent=0; count=1+rng.pick(2);
        U first=rng.pick(2);
        for(U i=0;i<count;++i)
            target[i]={models[U(sites[site].setting)][first^i],500+rng.pick(1501),none,Result::alive};
        return true;
    }
    Message message() const {
        return {serial,count,sites[site].id,"无名","无名",
                count==1?"一个目标。":"两个目标。",sites[site].pos};
    }
    bool confirmMessage(U id){
        if(sent || !open() || id!=serial) return false;
        sent=1; return true;
    }
    bool died(U id,U i,Hero source,Time now,Random& rng){
        if(!sent || serial!=id || i>=count || target[i].result!=Result::alive) return false;
        Target& t=target[i];
        t.who=valid(source)?source:none;
        t.result=t.who==none?Result::accident:Result::owed;
        if(!open()) next=now+hour*(1+rng.pick(5));
        return true;
    }
    // Store submitted before dispatch. Unknown outcomes must never be retried blindly.
    U submit(U id,U i,Hero recipient){
        if(id!=serial || i>=count) return 0;
        Target& t=target[i];
        if(t.result!=Result::owed || t.who!=recipient) return 0;
        t.result=Result::submitted;
        return t.dollars;
    }
    bool receipt(U id,U i,Hero recipient,U credited){
        if(id!=serial || i>=count) return false;
        Target& t=target[i];
        if(t.result!=Result::submitted || t.who!=recipient || credited!=t.dollars) return false;
        t.result=Result::paid;
        return true;
    }
};
struct Hunt {
    Time nextRoll,blockedUntil,last;
    Hero victim;
    U count,alive,silenced,formal,drive; // silenced is observed, never a spawn requirement
    U spawned,engaged;
    void end(){victim=none;count=alive=silenced=formal=drive=engaged=0;spawned=false;}
    void killed(U i){
        if(i<count){alive&=~(1u<<i);engaged&=alive;}
        if(!alive) end();
    }
    void start(Time now){
        if(!spawned && count){spawned=true; blockedUntil=now+day;nextRoll=blockedUntil;}
    }
    // A pause, mission, sleep or a big clock jump cannot queue missed rolls.
    bool poll(Time now,Hero hero,bool free,Random& rng,U percent=5){
        const bool gap=!last || now<last || now-last>120;
        last=now;
        if(!nextRoll) nextRoll=now+hour;
        if(!free || !valid(hero) || gap || count || now<blockedUntil){
            if(nextRoll<=now) nextRoll=now+hour;
            return false;
        }
        if(now<nextRoll) return false;
        nextRoll=now+hour;
        if(rng.pick(100)>=percent) return false;
        victim=hero;count=1+rng.pick(5);alive=(1u<<count)-1;
        drive=rng.pick(2);
        for(U i=0;i<count;++i){
            if(rng.pick(2)) formal|=1u<<i;
        }
        return true;
    }
};
struct State {Random rng;Contract job;Hunt hunt;};
}
