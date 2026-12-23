#undef NDEBUG
#include "../src/credit.hpp"
#include <assert.h>
using namespace assassin;
struct Wallet {
    Purse p;
    Transfer response;
    U calls,notices,total;
    bool read(Frame,Purse& out){out=p;return true;}
    Transfer credit(Frame,const Purse& previous,U dollars){
        assert(previous.same(p) && previous.cash==p.cash);
        ++calls;
        if(response==Transfer::accepted)total+=dollars;
        return response;
    }
    void notify(){++notices;}
};
static Contract make(){
    Contract c{};
    c.serial=45;c.sent=1;c.count=2;
    c.target[0]={models[0][0],500,jason,Result::owed};
    c.target[1]={models[0][1],2000,lucia,Result::owed};
    return c;
}
int main(){
    Frame f{jason,{99,1},{},10000,true,false,true,0};
    Wallet wallet{{111,222,20000},Transfer::accepted,0,0,0};
    Payment pay{};
    Contract c=make(),disk{};
    bool working=true;
    auto save=[&](){if(working)disk=c;return working;};
    auto run=[&](L ms){return pay.poll(c,f,ms,wallet,save);};
    assert(run(1)==Progress::deferred && !wallet.calls);
    wallet.p.cash=19501;
    assert(run(2)==Progress::deferred && !wallet.calls);
    wallet.p.cash=19500;working=false;
    assert(run(3)==Progress::diskFailure && !wallet.calls && c.target[0].result==Result::owed);
    working=true;
    assert(run(4)==Progress::submitted && wallet.total==500 && disk.target[0].result==Result::submitted);
    Payment reboot{};
    Contract copy=disk;
    assert(reboot.poll(copy,f,6,wallet,save)==Progress::idle && wallet.calls==1);
    assert(run(7)==Progress::wait && !wallet.notices);
    wallet.p.cash=20000;
    assert(run(8)==Progress::confirmed && wallet.notices==1 && disk.target[0].result==Result::paid);
    assert(run(9)==Progress::idle && wallet.calls==1);
    f.hero=lucia;f.ped={101,1};wallet.p={33,55,0};
    assert(run(10)==Progress::submitted && wallet.total==2500 && wallet.calls==2);
    wallet.p.cash=2000;
    assert(run(11)==Progress::confirmed && wallet.notices==2);
    assert(!c.outstanding());
    for(int fault=0;fault<6;++fault){
        c=make();wallet.p={33,55,0};wallet.response=fault==5?Transfer::uncertain:Transfer::accepted;
        f.hero=lucia;f.ped={101,1};f.free=true;
        U old=wallet.calls;
        Progress start=run(20);
        if(fault<5){
            assert(start==Progress::submitted);
            if(fault==0)f.hero=jason;
            if(fault==1)f.ped={102,1};
            if(fault==2)wallet.p.query=77;
            if(fault==3)wallet.p.cash=1000;
            assert(run(fault==4?4021:25)==Progress::unknown);
        }else assert(start==Progress::unknown);
        assert(run(4100)==Progress::idle && wallet.calls==old+1);
    }
    puts("PASS wallet capacity, save-before-pay, delayed receipt, hero switch, no replay, unconfirmed and partial credit");
}
