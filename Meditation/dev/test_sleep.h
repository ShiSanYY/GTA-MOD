// SPDX-License-Identifier: GPL-3.0-or-later
// Runs through the same selected script callback as the on-foot tests.
static void start_choice(void){
    keys[cfg.key]=true;
    unsigned doneBefore=hits[CHOICE_DONE];
    frame(1,0,0);
    TEST(carActive && nap.phase==CAR_CHOOSE && !active && !boost && !worldBoost);
    TEST(groupLive && controlsLive && created==3 && !clock_visible(active) && hits[CHOICE_DONE]==doneBefore);
    frame(0,0,0);TEST(!carDark);
    keys[cfg.key]=false;frame(0,0,0);TEST(!carDark);
}
static void confirm_choice(void){
    TEST(!keys[cfg.key]);
    choiceDone=701;frame(0,0,0);choiceDone=0;
    TEST(carDark && !carOn && nap.phase==CAR_DARK && !groupLive && !controlsLive);
}
static void return_choice(void){
    choiceDone=702;frame(0,0,0);choiceDone=0;
    TEST(!carActive && !carDark && !groupLive && !controlsLive);
}
static void cycle_choice(bool shorter){
    unsigned before=hits[CHOICE_TEXT];
    menuDown=shorter;choiceDone=700;frame(0,0,0);frame(0,0,0);
    choiceDone=0;menuDown=false;frame(0,0,0);
    TEST(hits[CHOICE_TEXT]==before+1 && !carDark);
}
// Exercise the actual request emitted by CAR_VERIFY through both periodic
// samples. Only the game (simulated by the second sample) clears tired.
static void check_sleep_recovery(bool tired){
    uint32_t role=(uint32_t)restRole;
    TEST(role==(male?0x072b3ff4u:0xd058819fu) && equal(restPed,me) && !restApplied);
    uint32_t now=2500000+U32(0xab5cdd0)*3600,prior=now-(tired?60:6)*3600,food=now-110000;
    uint64_t cells[160]={0},*locals=cells+8,obj[20]={0},stats[16]={0},list[4]={0},rows[10]={0};
    int h=(int)U32(0xab5cdd0);
    uint32_t fields[]={0,0,(uint32_t)h,4,5,2028,now};
    locals[0]=5;locals[-1]=(uintptr_t)obj;
    for(int i=0;i<7;i++)locals[41+i]=locals[48+i]=fields[i];
    obj[1]=(uint64_t)role<<32;obj[2]=(uint64_t)(male?0x25350e5cu:0xb3634b85u)<<32;
    obj[10]=(uintptr_t)stats;obj[12]=now-5;obj[15]=((uint64_t)food<<32)|prior;
    obj[16]=tired?0x101:0x100;
    // Actual trial saves have [food,rest,0] and [food,rest,0,7].
    // Use the managed array data offset and a non-data final header cell.
    stats[1]=role;stats[14]=(uintptr_t)list;list[1]=(uintptr_t)rows;list[2]=male?3:4;
    rows[1]=4;rows[2]=8;rows[4]=UINT64_MAX;
    rows[5]=(9ull<<32)|food;rows[6]=(8ull<<32)|prior;rows[7]=2616356;rows[8]=(7ull<<32);
    uintptr_t out=(uintptr_t)&locals[54];
    // Missing, duplicate or stale data must never be rescued by treating
    // array header bytes as if they were extra timer rows.
    uintptr_t objData=(uintptr_t)(obj+1);
    rows[4]=0;rows[7]=rows[6];TEST(!rest_record(objData,8,role,now));
    rows[7]=2616356;rows[5]++;TEST(!rest_record(objData,8,role,now));rows[5]--;
    rows[6]++;TEST(!rest_record(objData,8,role,now));rows[6]--;
    rows[1]=2;TEST(!rest_record(objData,8,role,now));rows[1]=4;
    rows[4]=UINT64_MAX;
    rest_condition(out,0,0,h,4,5,2028,role);
    TEST(restOffset==40);
    TEST(restRole && (uint32_t)restApplied==now && obj[16]==(tired?0x101:0x100) && rows[6]==((8ull<<32)|now));
    obj[15]=((uint64_t)food<<32)|now;
    rest_condition(out,0,0,h,4,5,2028,role);TEST(!!restRole==tired);
    obj[16]=0x100;
    rest_condition(out,0,0,h,4,5,2028,role);
    TEST(!restRole && rows[5]==((9ull<<32)|food) && rows[7]==2616356 && rows[8]==(7ull<<32));
}
static void page_key_test(void){
    FILE *f=_wfopen(L"build\\tmp\\sleep-keys-check.ini",L"w+bD");TEST(f);
    fputs("# VODKA\nEnabled = 1\nDpadUp = Up\nDpadDown = Down\n",f);rewind(f);
    TEST(page_bindings(f));fseek(f,0,SEEK_END);fputs("DpadDown = S\n",f);rewind(f);
    TEST(!page_bindings(f));fclose(f);
    unsigned old=cfg.key;cfg.key=VK_UP;TEST(!use_page_keys());cfg.key=old;
    start_choice();
    unsigned labelsBefore=hits[CHOICE_TEXT];
    uint32_t id=nap.menu.keys.session,now=GetTickCount();
    TEST(id && id==(uint32_t)pageInput.session);
    sample_page_keys(id,0,now-110);sample_page_keys(id,1,now-90);sample_page_keys(id,0,now-75);
    frame(0,0,0);
    TEST(nap.menu.slot==1 && !carDark && hits[CHOICE_TEXT]==labelsBefore+1);
    // A late mapped edge for that same tap does not turn a second time.
    inputEdge=0x911cb09eu;choiceDone=700;linkedMask=enabledMask=6;
    frame(0,0,0);inputEdge=choiceDone=0;linkedMask=enabledMask=7;frame(0,0,0);
    TEST(hits[CHOICE_TEXT]==labelsBefore+1);
    // Real game and monitor both report a Down press.
    sample_page_keys(id,2,now);sample_page_keys(id,2,now);
    inputEdge=0x4403f97fu;choiceDone=700;frame(0,0,0);inputEdge=choiceDone=0;
    sample_page_keys(id,0,now);frame(0,0,0);
    TEST(nap.menu.slot==0 && hits[CHOICE_TEXT]==labelsBefore+2 && pageInput.read==pageInput.write);
    sample_page_keys(id,1,now-400);sample_page_keys(id,0,now-350);frame(0,0,0);
    TEST(nap.menu.slot==0);
    sample_page_keys(id,1,now);sample_page_keys(id,0,now);return_choice();
    TEST(!pageInput.session);
    start_choice();frame(0,0,0);
    TEST(!nap.menu.slot && !carDark && nap.menu.keys.session!=id);
    return_choice();
    puts("Parked arrows: native + short press, late edge deduplication, remap, timeout and session reset OK (mock).");
}
static void sleep_test(void){
    unsigned char action[0x200]={0},prompt[0xbe0]={0};
    uintptr_t ptr=(uintptr_t)prompt;
    trace_sleep_action(0,(uintptr_t)action);
    memcpy(action+0x1f0,&ptr,sizeof ptr);
    trace_sleep_action(1,(uintptr_t)action);
    TEST(!sample_sleep_field(0,0,&ptr,sizeof ptr));
    TEST(!sample_sleep_field(UINTPTR_MAX,1,&ptr,sizeof ptr));
    settle();cfg.fallback=3;
    memset(keys,0,sizeof keys);
    U32(0xab5cdcc)=2028;U32(0xab5cdc8)=1;U32(0xab5cdc4)=12;
    U32(0xab5cdd0)=23;U32(0xab5cdd4)=8;U32(0xab5cdd8)=30;
    BYTE_AT(0x7f028ea)=0;U32(0x7f028dc)=0;
    vehicle=(Entity){1234,7};walkSpeed=0;stopped=true;
    TEST(!active&&!finishing&&!carActive&&!restRole);
    unsigned oldClock=hits[ADVANCE_TO_HMS],oldBody=starts,oldAudio=hits[MUSIC];
    Session old={0};Input parkedInput={.ped=me,.car=vehicle,.toggle=true,.available=true,.allowed=true,.stationary=true};
    TEST(!transition(&old,parkedInput) && old.phase==OFF);
    for(unsigned hour=0;hour<24;hour++){
        unsigned expected=hour<3 || hour>=18?0:hour<9?1:hour<15?2:3;
        TEST(next_period(hour)==expected);
        for(unsigned slot=0;slot<4;slot++){
            TEST(change_period(slot,hour,true)==(slot+3)%4);
            TEST(change_period(slot,hour,false)==(slot+1)%4);
        }
    }
    unsigned beforeGroup=hits[SLEEP_GROUP];
    nativeCarResult=false;
    mockModel=(uint32_t)carbonizzare;
    frame(1,0,0);TEST(!active && !carActive && hits[SLEEP_GROUP]==beforeGroup);
    mockModel=carbonizzare;
    nativeCarResult=true;
    start_choice();TEST(hits[SLEEP_GROUP]==beforeGroup+1);
    return_choice();TEST(!carActive);
    puts("Vehicle model: Carbonizzare AB50F48174204E80 passed intact to type check and reached Group; truncated ID rejected (mock).");
    // Test both native answers on every shipped key. Only the game's car
    // category may reach the Group and none may start ground meditation.
    static const struct {uint64_t key; bool car;} cases[]={
        #define ROAD_MODEL(id) {id,true},
        #define OTHER_MODEL(id) {id,false},
        #include "../src/vehicle_models.inc"
        #undef OTHER_MODEL
        #undef ROAD_MODEL
    };
    for(int answer=0;answer<2;answer++){
        unsigned supported=0;
        nativeCarResult=answer!=0;
        for(size_t i=0;i<ARRAYSIZE(cases);i++){
            mockModel=cases[i].key;
            unsigned messages=hits[SLEEP_GROUP],checksBefore=hits[MODEL_IS_CAR];
            frame(1,0,0);
            TEST(!active && !boost && !worldBoost && hits[MODEL_IS_CAR]==checksBefore+1);
            TEST(!!carActive==cases[i].car && hits[SLEEP_GROUP]==messages+cases[i].car);
            if(cases[i].car){
                TEST(nap.phase==CAR_CHOOSE);
                return_choice();
                TEST(!carActive && !active);
                supported++;
            }
        }
        TEST(ARRAYSIZE(cases)==327 && supported==233);
    }
    TEST(stock_kind(carbonizzare)==STOCK_CAR && stock_kind((uint32_t)carbonizzare)==STOCK_UNKNOWN);
    mockModel=0;
    unsigned nativeHits=hits[MODEL_IS_CAR];
    frame(1,0,0);TEST(!carActive && !active && hits[MODEL_IS_CAR]==nativeHits);
    nativeCarResult=false;
    mockModel=0xf000123474204e80ULL; // Same low word, unknown key.
    frame(1,0,0);TEST(!carActive && !active);
    nativeCarResult=true;start_choice();
    return_choice();
    mockModel=carbonizzare;
    puts("Vehicle metadata: both native answers on 327 IDs, 233 CAR routed to Group and 94 others skipped; new native car accepted (mock).");
    page_key_test();
    // A direction on the first callback and another after just one
    // neutral frame. Simulate one-frame game PAD edges with no repeats.
    unsigned quick=hits[CHOICE_TEXT];
    frame(1,0,0);linkedMask=enabledMask=6;inputEdge=0x911cb09eu;frame(0,0,0);
    inputEdge=0;linkedMask=enabledMask=7;frame(0,0,0);frame(0,0,0);
    TEST(nap.menu.slot==1 && hits[CHOICE_TEXT]==quick+4 && !carDark);
    for(int n=0;n<8;n++){
        linkedMask=enabledMask=6;inputEdge=n%2?0x911cb09eu:0x4403f97fu;
        choiceDone=700;frame(0,0,0);
        TEST(nap.menu.slot==(unsigned)(n%2) && !carDark);
        inputEdge=choiceDone=0;linkedMask=enabledMask=7;frame(0,0,0);
    }
    TEST(hits[CHOICE_TEXT]==quick+12);return_choice();
    // Held-only directions cover a skipped native JUST_PRESSED frame.
    // Its delayed completion and later held samples must not turn twice.
    start_choice();quick=hits[CHOICE_TEXT];
    menuDown=true;frame(0,0,0);choiceDone=700;frame(0,0,0);
    choiceDone=0;frame(0,0,0);frame(0,0,0);
    TEST(nap.menu.slot==3 && hits[CHOICE_TEXT]==quick+1);
    menuDown=false;frame(0,0,0);
    inputEdge=0x911cb09eu;frame(0,0,0);inputEdge=0;
    menuUp=true;frame(0,0,0);menuUp=false;frame(0,0,0);
    TEST(nap.menu.slot==0 && hits[CHOICE_TEXT]==quick+2);return_choice();
    frame(1,0,0);inputEdge=0x4403f97fu;linkedMask=enabledMask=6;frame(0,0,0);
    nap.menu.queuedAt-=300;inputEdge=0;linkedMask=enabledMask=7;
    frame(0,0,0);frame(0,0,0);TEST(nap.menu.slot==0 && !nap.menu.queued);return_choice();
    waking=true;frame(1,0,0);TEST(!carActive && !groupLive);waking=false;
    puts("Parked input: initial press, rapid directions, held-only sample, no repeated turn, expired input and foreign fade OK (mock).");
    // 0.10.6 group 173581. Clock=21, native menu 7 -> 6 on each
    // direction and 7 -> 5 on accept. No synthetic completion.
    U32(0xab5cdd0)=21;
    start_choice();
    unsigned replaySlot=0;
    for(const char *s="uduuuudd";*s;s++){
        unsigned labelsBefore=hits[CHOICE_TEXT];
        inputEdge=*s=='u'?0x911cb09eu:0x4403f97fu;
        linkedMask=enabledMask=6;frame(0,0,0);
        replaySlot=(replaySlot+(*s=='u'?1:3))%4;
        TEST(nap.menu.slot==replaySlot && labelPeriod==wakeLabels[replaySlot] && !carDark);
        inputEdge=0;linkedMask=enabledMask=7;
        frame(0,0,0);frame(0,0,0);frame(0,0,0);
        TEST(hits[CHOICE_TEXT]==labelsBefore+1);
    }
    inputEdge=0x43dbf61fu;linkedMask=enabledMask=5;frame(0,0,0);
    TEST(carDark && !controlsLive && !groupLive && !carOn);
    inputEdge=0;linkedMask=enabledMask=7;
    cancelled=INTERRUPT_HARD;frame(0,0,0);
    TEST(!carDark && !carActive && carOn && hits[ADVANCE_TO_HMS]==oldClock);
    U32(0xab5cdd0)=23;
    // A different option lost readiness, a whole group disappeared,
    // or no key matched. None is a sleep confirmation.
    for(unsigned mask=0;mask<=7;mask++){
        if(mask==5)continue;
        start_choice();inputEdge=0x43dbf61fu;
        linkedMask=enabledMask=mask;frame(0,0,0);
        TEST(!carDark && carActive && nap.menu.slot==0);
        inputEdge=0;linkedMask=enabledMask=7;return_choice();
    }
    start_choice();linkedMask=enabledMask=5;frame(0,0,0);
    TEST(!carDark && carActive);linkedMask=enabledMask=7;return_choice();
    start_choice();linkedMask=enabledMask=5;inputEdge=0x911cb09eu;frame(0,0,0);
    TEST(!carDark && carActive && nap.menu.slot==0);
    inputEdge=0;linkedMask=enabledMask=7;return_choice();
    start_choice();linkedMask=enabledMask=0;choiceDone=701;frame(0,0,0);
    linkedMask=enabledMask=7;frame(0,0,0);frame(0,0,0);
    inputEdge=0x43dbf61fu;linkedMask=enabledMask=5;frame(0,0,0);
    TEST(carActive && !carDark);choiceDone=inputEdge=0;linkedMask=enabledMask=7;return_choice();
    puts("0.10.6 replay: up/down 7->6 and accept 7->5, missing or mismatched edges and unrelated prompt loss OK (mock).");
    // A save in progress blocked the first F12 in 0.10.6. Wait with
    // the engine off, without claiming PAD or falling through to walking.
    unsigned req=hits[SLEEP_CONTROLS],groups=hits[SLEEP_GROUP],engines=hits[CAR_ENGINE];
    carOn=false;savingNow=true;frame(1,0,0);frame(0,0,0);
    TEST(nap.phase==CAR_WAIT && !active && !controlsLive && !groupLive);
    TEST(hits[SLEEP_CONTROLS]==req && hits[SLEEP_GROUP]==groups && hits[CAR_ENGINE]==engines);
    savingNow=false;frame(0,0,0);
    TEST(nap.phase==CAR_CHOOSE && groupLive && !carOn && hits[SLEEP_GROUP]==groups+1);
    frame(0,0,0);frame(0,0,0);return_choice();
    start_choice();return_choice();TEST(!carOn && hits[CAR_ENGINE]==engines);
    carOn=true;savingNow=true;req=hits[SLEEP_CONTROLS];
    frame(1,0,0);frame(1,0,0);TEST(!carActive);
    frame(1,0,0);nap.started-=SAVE_WAIT_MS;frame(0,0,0);TEST(!carActive);
    frame(1,0,0);keys['W']=true;frame(0,0,0);keys['W']=false;TEST(!carActive);
    frame(1,0,0);stopped=false;frame(0,0,0);stopped=true;TEST(!carActive);
    frame(1,0,0);vehicle.a++;frame(0,0,0);vehicle.a--;TEST(!carActive);
    frame(1,0,0);cancelled=INTERRUPT_HARD;frame(0,0,0);TEST(!carActive);
    frame(1,0,0);vehicle=(Entity){0};frame(0,0,0);vehicle=(Entity){1234,7};
    TEST(!carActive && !active && !entryWait.armed && hits[SLEEP_CONTROLS]==req);
    savingNow=false;frame(0,0,0);TEST(!carActive);
    start_choice();savingNow=true;frame(0,0,0);savingNow=false;
    TEST(!carActive && !controlsLive && !groupLive && !carDark);
    puts("Parked sleep: F12 while saving, no control capture, engine off, expiry, interruption and retry OK (mock).");
    bool *reasons[]={&drivingAuto,&wantedNow,&arrestedNow,&combat,&loading,&scene,&noPrompt};
    for(size_t i=0;i<ARRAYSIZE(reasons);i++){
        *reasons[i]=true;frame(1,0,0);TEST(!active && !carActive);*reasons[i]=false;
    }
    cfg.vehicle=false;frame(1,0,0);TEST(!carActive&&!active);cfg.vehicle=true;
    bool *faults[]={&failControls,&failOption,&failText,&emptyLabel};
    for(size_t i=0;i<ARRAYSIZE(faults);i++){
        *faults[i]=true;frame(1,0,0);*faults[i]=false;
        TEST(!carActive && !carDark && !groupLive && !controlsLive);
    }
    // Regression: all handles exist, disabled=0 and PAD works, but the
    // action manager never made any of the three HUD prompts ready.
    linkedMask=enabledMask=0;
    start_choice();inputEdge=0x43dbf61fu;choiceDone=701;frame(0,0,0);
    TEST(carActive && !carDark && hits[ADVANCE_TO_HMS]==oldClock);
    choiceDone=0;inputEdge=0x308588e6u;frame(0,0,0);inputEdge=0;
    TEST(!carActive && !controlsLive && !groupLive);
    linkedMask=enabledMask=7;
    // A one-frame success, a missing option and failed strict readiness
    // must never start a fade or keep the controls indefinitely.
    unsigned flagsBefore=hits[GROUP_FLAG];
    linkedMask=enabledMask=3;start_choice();
    linkedMask=enabledMask=7;choiceDone=701;frame(0,0,0);
    TEST(!carDark && carActive && nap.menu.stable==1);
    enabledMask=5;frame(0,0,0);frame(0,0,0);
    TEST(!carDark && hits[GROUP_FLAG]==flagsBefore+1 && parkedGroup);
    nap.menu.lastReady-=1700;frame(0,0,0);choiceDone=0;
    TEST(!carActive && !groupLive && !controlsLive && !carDark);
    linkedMask=enabledMask=0;start_choice();frame(0,0,0);
    TEST(hits[GROUP_FLAG]==flagsBefore+2);
    choiceDone=701;frame(0,0,0);
    linkedMask=enabledMask=7;frame(0,0,0);frame(0,0,0);frame(0,0,0);
    choiceDone=0;frame(0,0,0);
    TEST(nap.menu.observed && !carDark);cycle_choice(false);return_choice();
    start_choice();TEST(parkedGroup && nap.menu.observed);
    linkedMask=enabledMask=3;choiceDone=701;frame(0,0,0);
    TEST(!carDark && carActive);nap.menu.lastReady-=1700;frame(0,0,0);choiceDone=0;
    TEST(!carActive && !groupLive && !controlsLive && !carDark);
    linkedMask=enabledMask=7;
    start_choice();inputEdge=0x308588e6u;choiceDone=701;frame(0,0,0);inputEdge=choiceDone=0;
    TEST(!carActive && !controlsLive && !carDark);
    start_choice();keys[VK_BACK]=true;frame(0,0,0);keys[VK_BACK]=false;
    TEST(!carActive && !controlsLive && !groupLive);
    puts("Sleep prompts: empty text, enabled without ready, one frame, partial loss, single parked modifier, recovery, back before confirm OK (mock).");
    // Keep a live request while all three native prompts stay ready.
    start_choice();
    unsigned requested=hits[SLEEP_CONTROLS],freed=hits[RELEASE_CONTROLS];
    for(int i=0;i<210;i++)frame(0,0,0);
    TEST(controlsLive && groupLive && hits[SLEEP_CONTROLS]==requested);
    inputEdge=0x43dbf61fu;frame(0,0,0);inputEdge=0;
    TEST(!carDark && carActive); // menu input alone must not auto-confirm
    controlsLive=false;choiceDone=701;frame(0,0,0);choiceDone=0;
    TEST(!carActive && !groupLive && !carDark && hits[RELEASE_CONTROLS]==freed);
    start_choice();return_choice();TEST(hits[RELEASE_CONTROLS]==freed+1);
    start_choice();groupLive=false;frame(0,0,0);TEST(!carActive);
    start_choice();stale=true;frame(0,0,0);stale=false;
    TEST(groupLive && !carActive);groupLive=false;
    start_choice();nap.started-=61000;frame(0,0,0);TEST(!carActive && !groupLive);
    start_choice();failText=true;choiceDone=700;frame(0,0,0);failText=false;choiceDone=0;
    TEST(!carActive && !groupLive);
    start_choice();stopped=false;frame(0,0,0);TEST(!carActive);stopped=true;
    start_choice();me.b++;frame(0,0,0);me.b--;TEST(!carActive);
    start_choice();vehicle.a++;frame(0,0,0);vehicle.a--;TEST(!carActive);
    start_choice();health--;frame(0,0,0);TEST(!carActive);
    start_choice();offsetX+=8;frame(0,0,0);offsetX-=8;TEST(!carActive);
    start_choice();cancelled=1;frame(0,0,0);TEST(!carActive);
    start_choice();keys['V']=true;frame(0,0,0);keys['V']=false;TEST(!carDark && carActive);
    keys[cfg.key]=true;frame(1,0,0);keys[cfg.key]=false;frame(0,0,0);
    TEST(!carActive && !carDark && !groupLive && !controlsLive);
    // A clock rollover and a one-frame native confirmation can coincide.
    start_choice();U32(0xab5cdd0)=0;keys['V']=true;confirm_choice();keys['V']=false;
    TEST(labelHours==6 && labelPeriod==0xb0a67b9fu);
    cancelled=INTERRUPT_HARD;frame(0,0,0);TEST(!carDark && !carActive && carOn);
    U32(0xab5cdd0)=23;
    start_choice();confirm_choice();combat=true;frame(0,0,0);combat=false;
    TEST(!carDark && carOn && !carActive && !restRole && hits[ADVANCE_TO_HMS]==oldClock);
    start_choice();confirm_choice();nap.started-=5000;frame(0,0,0);
    TEST(!carDark && carOn && !carActive && !restRole && hits[ADVANCE_TO_HMS]==oldClock);
    // Abort during black. Neither foreign fades nor game loading may
    // trigger an unowned recovery or a second clock/engine operation.
    for(unsigned mode=0;mode<6;mode++){
        start_choice();confirm_choice();unsigned releases=hits[SLEEP_IN];
        dropFadeIn=true;cancelled=INTERRUPT_HARD;frame(0,0,0);
        TEST(!carActive && carOn && carDark && hits[SLEEP_IN]==releases+1);
        loading=mode==0;switching=mode==1;waking=mode==2;savingNow=mode==3;
        if(mode==4)me.b++;
        wakeFade.since-=2000;wakeFade.sent-=2000;wakeFade.last-=300;
        frame(0,0,0);
        TEST(hits[SLEEP_IN]==releases+1+(mode==5) && carDark && !carActive);
        wakeFade.last-=300;frame(0,0,0);
        TEST(hits[SLEEP_IN]==releases+1+(mode==5));
        if(mode==4)me.b--;
        loading=switching=waking=savingNow=dropFadeIn=false;
        wakeFade.since-=WAKE_LIMIT;wakeFade.sent-=WAKE_LIMIT;wakeFade.last-=300;frame(0,0,0);
        TEST(!wakeFade.state && hits[SLEEP_IN]==releases+1+(mode==5));
        TEST(!restRole && hits[ADVANCE_TO_HMS]==oldClock && !controlsLive);
        carDark=false; // game ends the external blackout
    }
    // The first release must still reach a live but suspended owner.
    start_choice();confirm_choice();
    int savedCaller=vmOwner;
    vmOwner=92;host.preferred=92;host.matched=true;
    cancelled=INTERRUPT_HARD;frame(0,0,0);
    TEST(!carActive && carOn && carDark && awaiting_fade_owner());
    wakeFade.since-=WAKE_LIMIT+500;wakeFade.last-=500;frame(0,0,0);
    TEST(awaiting_fade_owner() && carDark);
    vmOwner=savedCaller;script_timer();TEST(!carDark && !awaiting_fade_owner());
    host.preferred=savedCaller;host.matched=true;
    frame(0,0,0);TEST(!wakeFade.state && !restRole && hits[ADVANCE_TO_HMS]==oldClock);
    puts("Wake safety: interruption, load, switch, foreign fade, saving, actor change, retry limit and late caller OK (mock).");
    // 0.10.10 log: 22:55 -> midnight, bike, same car at 00:15 -> 06.
    U32(0xab5cdd0)=22;U32(0xab5cdd4)=55;U32(0xab5cdd8)=18;
    start_choice();cycle_choice(true);TEST(nap.menu.slot==3);confirm_choice();
    nap.started-=1422;frame(0,0,0);frame(0,0,0);
    TEST(!carDark && U32(0xab5cdd0)==0 && hits[ADVANCE_TO_HMS]==++oldClock);
    check_sleep_recovery(true);
    mockModel=0x074c429dde950bc5ULL;nativeCarResult=false;
    for(int i=0;i<3;i++){frame(1,0,0);TEST(!carActive && !groupLive && !wakeFade.state);}
    mockModel=carbonizzare;nativeCarResult=true;
    U32(0xab5cdd4)=15;U32(0xab5cdd8)=11;
    start_choice();TEST(!nap.menu.slot);confirm_choice();
    nap.started-=1422;frame(0,0,0);
    int caller=vmOwner;unsigned inward=hits[SLEEP_IN];
    vmOwner=93;host.preferred=93;host.matched=true;spinnerOn=true;frame(0,0,0);
    TEST(!carActive && carDark && hits[SLEEP_IN]==inward && hits[ADVANCE_TO_HMS]==++oldClock);
    TEST(U32(0xab5cdd0)==6 && !controlsLive && !groupLive);
    check_sleep_recovery(false);
    vmOwner=caller;script_unscaled();TEST(!carDark && hits[SLEEP_IN]==inward+1 && spinnerOn);
    host.preferred=caller;host.matched=true;spinnerOn=false;frame(0,0,0);
    TEST(!wakeFade.state && hits[SLEEP_IN]==inward+1);
    puts("0.10.10 replay: midnight clears tired, bike, parked 06:00 already rested, owner handoff, paired fade OK (mock).");
    carOn=true;
    // Same parked car, same actor and no restart of the engine. Replay
    // 22:43 -> 06:00 -> 12:00 and sleep once more before reopening.
    U32(0xab5cdd0)=22;U32(0xab5cdd4)=43;U32(0xab5cdd8)=28;
    unsigned firstDay=U32(0xab5cdc4),beforeEngine=hits[CAR_ENGINE];
    for(unsigned n=0;n<3;n++){
        start_choice();TEST(nap.menu.slot==n);
        if(n==0){cycle_choice(true);cycle_choice(false);}
        inputEdge=0x43dbf61fu;choiceDone=701;linkedMask=enabledMask=5;frame(0,0,0);
        choiceDone=inputEdge=0;linkedMask=enabledMask=7;
        TEST(!carOn && !groupLive && !controlsLive && carDark);
        unsigned fades=hits[SLEEP_IN];
        nap.started-=1500;frame(0,0,0);
        if(n==1){
            // Second sleep. A different VM consumes the verify frame.
            // The original caller is later than host.done on that frame.
            int original=vmOwner;
            vmOwner=91;host.preferred=91;host.matched=true;
            spinnerOn=true;frame(0,0,0);
            TEST(host.done && !carActive && !groupLive && carDark && awaiting_fade_owner());
            TEST(hits[SLEEP_IN]==fades && hits[ADVANCE_TO_HMS]==oldClock+1);
            vmOwner=original;dropFadeIn=true;script_unscaled();dropFadeIn=false;
            TEST(carDark && wakeFade.state==WAKE_SENT && hits[SLEEP_IN]==fades+1);
            host.preferred=original;host.matched=true;
            frame(0,0,0);TEST(carDark && hits[SLEEP_IN]==fades+1);
            wakeFade.since-=1900;wakeFade.sent-=1900;wakeFade.last-=250;
            frame(0,0,0);TEST(!carDark && spinnerOn && hits[SLEEP_IN]==fades+2);
            spinnerOn=false;frame(0,0,0);TEST(!wakeFade.state && hits[SLEEP_IN]==fades+2);
            puts("Second wake: foreign host, late original owner, lost first fade-in, spinner and one keyed retry OK (mock).");
        }else{
            frame(0,0,0);TEST(hits[SLEEP_IN]==fades+1);
        }
        TEST(!carActive && !carDark && hits[ADVANCE_TO_HMS]==++oldClock);
        TEST(U32(0xab5cdd0)==6*(n+1) && U32(0xab5cdc4)==firstDay+1);
        check_sleep_recovery(true);
    }
    start_choice();return_choice();
    TEST(!carOn && hits[CAR_ENGINE]==beforeEngine+1 && hits[ADVANCE_TO_HMS]==oldClock);
    puts("0.10.8 replay: one stationary car, same actor, 06 -> 12 -> 18, no ignition, fourth F12 reopens, one advance per confirmation (mock).");
    carOn=true;
    for(unsigned k=0;k<12;k++){
        male=(k%2)!=0;bool sameHour=k>=8;unsigned slot=sameHour?k-8:k/2;
        U32(0xab5cdd0)=sameHour?wakeHours[slot]:23;U32(0xab5cdd4)=7;
        unsigned day=U32(0xab5cdc4);
        if(k==7){
            // Full parked trace with engine off, deferred save, one real
            // direction edge and one accept edge, no CHOICE_DONE signal.
            carOn=false;savingNow=true;frame(1,0,0);savingNow=false;
            frame(0,0,0);frame(0,0,0);frame(0,0,0);
            TEST(!carOn && nap.menu.stable==2);
            inputEdge=0x4403f97fu;linkedMask=enabledMask=6;frame(0,0,0);
            inputEdge=0;linkedMask=enabledMask=7;frame(0,0,0);frame(0,0,0);
        }else start_choice();
        if(sameHour){
            for(unsigned i=0;i<4 && nap.menu.slot!=slot;i++)cycle_choice(false);
        }else if(k!=7){
            cycle_choice(true);TEST(nap.menu.slot==3 && labelHours==1);
            for(unsigned i=0;i<=slot;i++)cycle_choice(false);
        }
        TEST(nap.menu.slot==slot && !restClock.tracking);
        TEST(labelPeriod==wakeLabels[slot] && labelHours==(sameHour?1:wakeHours[slot]+1));
        if(k==7){
            inputEdge=0x43dbf61fu;linkedMask=enabledMask=5;frame(0,0,0);
            inputEdge=0;linkedMask=enabledMask=7;
            TEST(!controlsLive && !groupLive && carDark && !carOn);
        }else confirm_choice();
        frame(0,0,0);TEST(nap.phase==CAR_DARK);
        nap.started-=1500;frame(0,0,0);TEST(nap.phase==CAR_VERIFY);
        if(k==0)waking=true;
        frame(0,0,0);frame(0,0,0);
        TEST(!carActive&&!carDark&&!active && hits[ADVANCE_TO_HMS]==++oldClock);
        TEST(U32(0xab5cdd0)==wakeHours[slot]+sameHour && U32(0xab5cdc4)==day+!sameHour);
        check_sleep_recovery(true);
        // With no departure, a fresh press after every wake must reopen.
        if(k==0){
            frame(1,0,0);TEST(nap.phase==CAR_WAIT && !groupLive && !controlsLive);
            waking=false;frame(0,0,0);
        }else frame(1,0,0);
        TEST(carActive && nap.phase==CAR_CHOOSE && groupLive && !active);
        return_choice();
        TEST(!carActive && !active && hits[ADVANCE_TO_HMS]==oldClock);
        carOn=true;
        TEST(starts==oldBody && hits[MUSIC]==oldAudio);
        if(k==11){
            vehicle=(Entity){0};dictReady=true;frame(1,0,0);
            TEST(active==ENTERING && !carActive && flow.isolated);
            frame(1,0,0);settle();
            TEST(!active && !carActive && !finishing);
            vehicle=(Entity){1234,7};
        }
    }
    // Reproduce the observed 06:00 -> 07:00 mismatch. Wrong time must
    // never receive rest or invoke the advance a second time.
    U32(0xab5cdd0)=23;start_choice();confirm_choice();nap.started-=1600;frame(0,0,0);
    TEST(nap.phase==CAR_VERIFY && U32(0xab5cdd0)==6);
    U32(0xab5cdd0)=7;frame(0,0,0);TEST(!restRole && carActive);
    nap.started-=1300;frame(0,0,0);
    TEST(!restRole && !carActive && !carDark && hits[ADVANCE_TO_HMS]==++oldClock);
    carOn=true;
    puts("Wake: native civil hour signature, 06/12/18/00, 60h tired -> timer 8 -> native clear, food unchanged, 1h offset rejected (mock).");
    start_choice();confirm_choice();skipClock=true;nap.started-=1600;frame(0,0,0);
    nap.started-=1300;frame(0,0,0);skipClock=false;
    TEST(!restRole && !carDark && !carActive && hits[ADVANCE_TO_HMS]==oldClock+1);
    TEST(!worldBoost && !boost && !active);
    start_choice();return_choice();
    vehicle=(Entity){0};frame(0,0,0);
    TEST(!controlsLive && !groupLive);
    puts("Vehicle controls: native sleep request, 210 frames, repeated F12, missing or lost request, full handle, retry and release OK (mock).");
    puts("Vehicle sleep: isolated dispatch, native group, no temporary clock context, flags, localized arguments, return, stale handles, completion after F12 release, safety gates, aborts, 4 periods x 2 actors, same hour, overnight, single clock request, verified rest and stationary reopen OK (mock).");
}
