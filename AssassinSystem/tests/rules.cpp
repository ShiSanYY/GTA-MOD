#undef NDEBUG
#include "../src/storage.hpp"
#include <assert.h>
using namespace assassin;
int main(){
    State s{{154790},{},{}};
    Contract& c=s.job;
    Time now=day*300;
    U minPay=2001,maxPay=0,delay=0,pairs=0;
    for(U run=0;run<30000;++run){
        assert(c.offer(now,s.rng));
        Message m=c.message();
        assert(!strcmp(m.sender,"无名") && m.count>=1 && m.count<=2);
        assert(!c.died(m.id,0,jason,now,s.rng));
        assert(c.confirmMessage(m.id) && !c.confirmMessage(m.id));
        assert(!c.offer(now+365*day,s.rng));
        pairs+=c.count==2;
        for(U i=0;i<c.count;++i){
            Hero who=i==0?jason:lucia;
            if(run%5==0)who=none;
            assert(!c.died(m.id-1,i,who,now,s.rng));
            assert(c.died(m.id,i,who,now,s.rng));
            assert(!c.died(m.id,i,who,now,s.rng));
            assert(c.open()==(i+1<c.count));
            assert(!c.submit(c.serial,i,who==jason?lucia:jason));
            U amount=c.submit(c.serial,i,who);
            if(who==none){assert(!amount);continue;}
            assert(amount>=500 && amount<=2000);
            if(amount<minPay)minPay=amount;
            if(amount>maxPay)maxPay=amount;
            assert(!c.submit(c.serial,i,who));
            assert(!c.receipt(c.serial,i,who,amount-1));
            assert(!c.offer(now+10*day,s.rng));
            assert(c.receipt(c.serial,i,who,amount));
            assert(!c.receipt(c.serial,i,who,amount));
        }
        assert(c.next>=now+hour && c.next<=now+5*hour && !c.offer(c.next-1,s.rng));
        delay|=1u<<((c.next-now)/hour);
        now=c.next;
    }
    assert(pairs>14000 && pairs<16000 && minPay==500 && maxPay==2000 && delay==62);
    printf("PASS 30000 contracts, %u pairs, both heroes, accidents, duplicates, $%u-$%u, all five delays\n",pairs,minPay,maxPay);
    Hunt& h=s.hunt;
    h.poll(now,jason,true,s.rng);
    L seed=s.rng.state;
    for(Time t=now;t<now+hour;++t)assert(!h.poll(t,jason,true,s.rng,100));
    assert(seed==s.rng.state);
    now+=hour;
    assert(h.poll(now,lucia,true,s.rng,100));
    assert(h.victim==lucia && !h.blockedUntil);
    h.start(now+93);h.start(now+105);
    assert(h.blockedUntil==now+93+day);
    h.end();seed=s.rng.state;
    for(Time t=now+93;t<h.blockedUntil;t+=15)assert(!h.poll(t,lucia,true,s.rng,100));
    assert(s.rng.state==seed);
    now=h.blockedUntil;
    assert(h.poll(now,jason,true,s.rng,100));
    h.start(now);h.end();
    now+=7*day;
    assert(!h.poll(now,jason,true,s.rng,100));
    assert(!h.poll(now+hour-1,jason,false,s.rng,100));
    assert(!h.poll(now+hour,jason,false,s.rng,100));
    assert(!h.poll(now+hour+1,jason,true,s.rng,100));
    assert(!offscreen({},{300,0,0,0},false,false));
    assert(!offscreen({},{330,0,0,0},true,false));
    assert(!offscreen({},{330,0,0,0},false,true));
    assert(offscreen({},{301,0,0,0},false,false));
    assert(!offscreen({},{320,0,NAN,0},false,false));
    U hits=0,sizes=0;
    for(U i=0;i<100000;++i){
        Hunt trial{};
        trial.last=now-1;trial.nextRoll=now;
        if(trial.poll(now,lucia,true,s.rng)){
            ++hits;sizes|=1u<<trial.count;
            assert(trial.count>=1 && trial.count<=5);
        }
    }
    assert(hits>4650 && hits<5350 && sizes==62);
    printf("PASS %u/100000 eligible rolls, 1-5 actors, 24h rolling lock, jump, mission, distance, view\n",hits);
    assert(c.offer(now+day,s.rng));c.confirmMessage(c.serial);
    assert(c.died(c.serial,0,jason,now+day,s.rng));
    const U amount=c.submit(c.serial,0,jason);
    wchar_t scratch[MAX_PATH];
    swprintf(scratch,MAX_PATH,L"build/test-%lu.bin",GetCurrentProcessId());
    assert(store(scratch,77,s));
    State other{};
    assert(!restore(scratch,78,other) && restore(scratch,77,other));
    assert(!other.job.submit(c.serial,0,jason));
    assert(other.job.receipt(c.serial,0,jason,amount));
    FILE* file=_wfopen(scratch,L"r+b");assert(file);
    fseek(file,24,SEEK_SET);int ch=fgetc(file);fseek(file,24,SEEK_SET);fputc(ch^1,file);fclose(file);
    assert(!restore(scratch,77,other));DeleteFileW(scratch);
    puts("PASS snapshot roundtrip, wrong identity, interrupted credit, corruption");
}
