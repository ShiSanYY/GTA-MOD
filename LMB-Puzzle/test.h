// SPDX-License-Identifier: GPL-3.0-or-later
// Synthetic inputs only. No game, windows or key events in the test binary.
#define CHECK(x) do {if(!(x)){fprintf(stderr,"failed line %d: %s\n",__LINE__,#x);return 1;}}while(0)
static void set4(unsigned char *where,uint32_t n){memcpy(where,&n,4);}
static void setPtr(unsigned char *where,void *p){memcpy(where,&p,sizeof(p));}
int main(void){
    unsigned char block[0x790]={0},actions[3][0x160]={0},binding[3][0x42]={0};
    Addr maps[3]={(Addr)binding[0],(Addr)binding[1],(Addr)binding[2]};
    for(int i=0;i<3;i++){
        binding[i][0x18]=(unsigned char)i; binding[i][0x41]=1; actions[i][0x158]=2;
    }
    unsigned char *x=block+16,*y=x+0x78;
    set4(x,0x3012);set4(y,0x3013);
    set4(x+12,1);setPtr(x+16,maps);
    set4(y+28,1);setPtr(y+32,maps+1);
    set4(actions[0]+0x128,0x273434c8);set4(actions[1]+0x128,0xcfb88c0f);
    set4(actions[2]+0x128,0x69cf4b1f);
    Cache cache={0};Context c;unsigned n=0;
    #define READ() observe(&cache,(Addr)block,1,(Addr)actions,3,&c)
    CHECK(READ() && c.puzzle && decide(c,true,false,false)==EXPLICIT);
    CHECK(stable(EXPLICIT,&n));
    CHECK(decide(c,false,false,false)==IDLE && decide(c,true,true,false)==IDLE);
    set4(y+28,2);CHECK(READ() && c.radio && !decide(c,false,false,false));
    Context radio={.radio=true};
    CHECK(!decide(radio,false,false,false) && !decide(radio,true,true,false));
    CHECK(decide(radio,true,false,false)==INFERRED);
    set4(y+28,1);binding[0][0x41]=0;actions[1][0x158]=0;
    CHECK(READ()&&!decide(c,true,false,false));
    binding[0][0x41]=1;
    for(size_t i=0;i<N(puzzles);i++){
        set4(actions[0]+0x128,puzzles[i]);
        CHECK(READ() && decide(c,true,false,false)==EXPLICIT);
    }
    for(size_t i=0;i<N(view);i++){
        set4(actions[0]+0x128,view[i]);CHECK(READ() && !decide(c,true,false,false));
    }
    set4(actions[0]+0x128,0x27a5ebc0);
    CHECK(READ() && decide(c,true,false,false)==INFERRED && !decide(c,true,false,true));
    CHECK(!stable(IDLE,&n) && !stable(INFERRED,&n) && !stable(INFERRED,&n));
    CHECK(stable(INFERRED,&n) && !stable(IDLE,&n));
    set4(actions[1]+0x128,view[0]); actions[1][0x158]=2;
    CHECK(READ() && c.camera && !decide(c,true,false,false));
    set4(x+12,257);CHECK(!READ());set4(x+12,1);
    set4(x,0);CHECK(!READ());CHECK(!READ());set4(x,0x3012);CHECK(READ());
    CHECK(!observe(&cache,0,1,(Addr)actions,3,&c));
    printf("PASS: %zu puzzle controls, %zu camera guards, safe dial, paused, radio, vehicle, aiming, transitions, invalid/inactive records.\n",N(puzzles),N(view));
    return 0;
}
