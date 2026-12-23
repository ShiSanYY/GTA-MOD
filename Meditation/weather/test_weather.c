// Standalone Windows regression tests. No game process or game files needed.
// Uses a scratch directory containing copies of random-weather.ini and .seed.
#include "random_weather.c"
#include <stdlib.h>
#include <limits.h>

#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "FAILED line %d: %s\n", __LINE__, #expr); exit(2); } } while (0)
static WeatherCalendar reload;
static unsigned counts[2][6][6], totals[2][6];

static bool equal(WeatherState a, WeatherState b) {
    return a.start == b.start && a.since == b.since && a.deadline == b.deadline &&
           a.extreme_until == b.extreme_until && a.from == b.from &&
           a.to == b.to && a.reason == b.reason && a.duration == b.duration;
}

static int category(int preset) {
    return preset < 3 ? 0 : preset < 10 ? 1 : preset < 17 ? 2 :
           preset < 21 ? 3 : preset < 24 ? 4 : 5;
}

static void simulate(void) {
    WeatherState prev = calendar.before_day[0];
    int until = prev.to == HURRICANE ? (int)rules.hurricane_days * 1440 :
                prev.to == TROPICAL_STORM ? (int)rules.tropical_days * 1440 : 0;
    int last = -1, shortest[2]={INT_MAX,INT_MAX}, blocked_window=0;
    int max_age = 0, forced = 0, regular = 0, same = 0, cross = 0, multi = 0, ties = 0;
    const int days = calendar_day(2399, 11, 31) + 1;
    const int end = days * MINUTES_PER_DAY;
    CHECK(days > 100000 && days < WEATHER_DAY_CAPACITY);
    CHECK(calendar_day(2000, 1, 29) > 0 && calendar_day(2100, 1, 29) == -1);
    CHECK(calendar_day(1970, 0, 1) == 0);
    CHECK(calendar_day(1970, 0, 32) == -1 && calendar_day(2400, 0, 1) == -1);
    int today = 0, min_forced = 1441, before_12 = 0;
    unsigned histogram[721] = {0};
    for (int m = 0; m < end; ++m) {
        const int day = m / MINUTES_PER_DAY, hm = m % MINUTES_PER_DAY;
        WeatherState s = weather_at(&calendar, m);
        if (!hm) {
            CHECK(equal(prev, calendar.before_day[day]));
            today = 0;
            if (s.start < m && s.start + s.duration > m) ++cross;
            if (day >= 11 && day < 22)
                printf("Jan %02d 00:00 %s%s\n", day + 1, weather_presets[s.to],
                       m < s.start + s.duration ? " (fading)" : "");
        }
        CHECK(s.to < 26 && s.from < 26 && s.since <= s.start && s.start <= m);
        CHECK(m - s.since < 1440);
        CHECK(s.deadline > m && s.deadline-s.since >= 720 && s.deadline-s.since <= 1440);
        if (m == prev.deadline) CHECK(s.reason == LIMIT_CHANGE && s.start == m);
        if (s.since == prev.since) CHECK(s.deadline == prev.deadline);
        if (!equal(prev, s)) {
            CHECK(s.start == m && prev.to == s.from && s.from != s.to);
            CHECK(!prev.duration || m >= prev.start + prev.duration + 30);
            CHECK(s.reason == LIMIT_CHANGE || s.reason == RANDOM_CHANGE);
            const int a = category(s.from), b = category(s.to);
            const int high = a > b ? a : b;
            const int base = high == 5 ? 75 : high == 4 ? 55 : 35;
            CHECK(s.duration >= base && s.duration <= base + 15);
            CHECK(weather_progress(&s, m, 0) == 0.0f);
            CHECK(weather_progress(&s, m + s.duration, 0) == 1.0f);
            CHECK(fabsf(weather_progress(&s,m+s.duration/2,s.duration%2*30000)-0.5f) < 0.0001f);
            CHECK(s.since == (a == b ? prev.since : m));
            if (a == b) ++same;
            else if (m - prev.since > max_age) max_age = m - prev.since;
            CHECK(rules.weights_after[a < 2 ? WEATHER_A : WEATHER_B][b] > 0);
            const int cap = s.reason == LIMIT_CHANGE;
            const bool cooling = (unsigned)(day+1) >= rules.cooldown_from_day && m < until;
            if (cooling) {
                CHECK(b != STORM_CLASS);
                ++blocked_window;
            }
            // Only draws whose distribution was not restricted belong in
            // the original weight test. Group B never offers storms here.
            if (!cooling || !rules.weights_after[a < 2 ? WEATHER_A : WEATHER_B][STORM_CLASS]) {
                ++counts[cap][a][b];
                ++totals[cap][a];
            }
            if (b == STORM_CLASS) {
                if (last >= 0 && (unsigned)(day+1) >= rules.cooldown_from_day) {
                    int gap=m-last;
                    int ix=weather_at(&calendar,last).to==HURRICANE?0:1;
                    if(gap<shortest[ix]) shortest[ix]=gap;
                }
                const int days = s.to == HURRICANE ? (int)rules.hurricane_days : (int)rules.tropical_days;
                if (days && m+days*1440>until) until=m+days*1440;
                last=m;
            }
            CHECK(s.extreme_until==until);
            if (cap) {
                CHECK(a != b && m == prev.deadline);
                const int age = m - prev.since;
                CHECK(age >= 720 && age <= 1440);
                if (age < min_forced) min_forced = age;
                ++histogram[age-720];
                ++forced;
                if (!hm) ++ties;
            } else {
                CHECK(m - prev.since < 720);
                if (a != b) ++before_12;
                ++regular;
            }
            if (++today == 2) ++multi;
            CHECK(today <= 3); // up to two deadlines plus a daily opportunity
            if (day >= 11 && day < 22)
                printf("Jan %02d %02d:%02d %s -> %s %s fade=%u\n", day+1,hm/60,hm%60,
                       weather_presets[s.from],weather_presets[s.to],cap?"cap":"random",(unsigned)s.duration);
        }
        prev = s;
    }
    CHECK(same && cross && multi && forced && regular && max_age == 1440);
    if (rules.hurricane_days || rules.tropical_days) {
        CHECK(blocked_window && shortest[0] >= (int)rules.hurricane_days*1440 &&
              shortest[1] >= (int)rules.tropical_days*1440);
        printf("PASS shared cooldown: shortest intervals after hurricane %d min, after tropical storm %d min; %d transitions protected\n",
               shortest[0],shortest[1],blocked_window);
    }
    CHECK(min_forced == 720 && before_12 > 0);
    const double expected = forced / 721.0;
    for (int j=0;j<=720;++j) CHECK(fabs(histogram[j]-expected) < 6.0*sqrt(expected));
    printf("PASS force window %d..%d min, all 721 slots sampled, %d early class changes\n",
           min_forced,max_age,before_12);
    printf("PASS %d days, %d minutes. Max category interval=%d min. Random=%d cap=%d same-category=%d midnight fades=%d multi-event days=%d midnight caps=%d\n",
           days,end,max_age,regular,forced,same,cross,multi,ties);
    for (int cap = 0; cap <= 1; ++cap) {
        for (int a = 0; a < 6; ++a) {
            const unsigned *w = rules.weights_after[a < 2 ? WEATHER_A : WEATHER_B];
            const unsigned n = totals[cap][a];
            CHECK(n > 0);
            printf("%s from %d n=%u %%:",cap?"cap":"normal",a,n);
            for (int b = 0; b < 6; ++b) {
                const double p = cap && a==b ? 0.0 : (double)w[b]/(100-(cap?w[a]:0));
                const unsigned observed = counts[cap][a][b];
                if (p==0) CHECK(!observed);
                if (cap) CHECK(fabs(observed-n*p) < 6.0*sqrt(n*p*(1-p))+1);
                printf(" %.2f",100.0*observed/n);
            }
            puts("");
        }
    }
}

static void replay(void) {
    CHECK(weather_build_calendar(&reload,&rules));
    CHECK(!memcmp(calendar.before_day,reload.before_day,sizeof(calendar.before_day)));
    uint32_t x=3;
    for (int i=0;i<100000;++i) {
        x = x*1664525u+1013904223u;
        int minute = (int)(x % (WEATHER_DAY_CAPACITY*1440u-2881u));
        WeatherState now = state_for_minute(minute);
        CHECK(equal(now,weather_at(&reload,minute)));
        CHECK(equal(state_for_minute(minute+2880),weather_at(&reload,minute+2880)));
        CHECK(equal(now,state_for_minute(minute)));
    }
    puts("PASS 100000 unordered forecast, sleep and reload checks");
}

static void test_limits(void) {
    WeatherRules r=rules;
    r.change_percent=0;
    CHECK(weather_build_calendar(&reload,&r));
    int start=0;
    for (int i=0;i<5000;++i) {
        const WeatherState s=weather_at(&reload,start);
        CHECK(s.since==start && s.deadline-start>=720 && s.deadline-start<=1440);
        CHECK(equal(s,weather_at(&reload,s.deadline-1)));
        const WeatherState next=weather_at(&reload,s.deadline);
        CHECK(next.reason==LIMIT_CHANGE && category(s.to)!=category(next.to));
        start=s.deadline;
    }
    r.force_window_start_hours=25;
    CHECK(!weather_build_calendar(&reload,&r));
    r.force_window_start_hours=1;
    CHECK(!weather_build_calendar(&reload,&r));
    r.force_window_start_hours=24;
    CHECK(weather_build_calendar(&reload,&r));
    for (int i=1;i<5000;i++) {
        WeatherState before=weather_at(&reload,i*1440-1), after=weather_at(&reload,i*1440);
        CHECK(before.since==(i-1)*1440 && after.since==i*1440 && after.reason==LIMIT_CHANGE);
        CHECK(category(before.to)!=category(after.to));
    }
    r.change_percent=100;
    r.max_hours=2;
    r.force_window_start_hours=2;
    CHECK(weather_build_calendar(&reload,&r));
    for (int i=0;i<1000000;++i) {
        const WeatherState s=weather_at(&reload,i);
        CHECK(i-s.since < 120);
    }
    r.max_hours=1;
    CHECK(!weather_build_calendar(&reload,&r));
    r.max_hours=24;
    r.force_window_start_hours=12;
    memset(r.weights_after[0],0,sizeof(r.weights_after[0]));
    r.weights_after[0][0]=100;
    CHECK(!weather_build_calendar(&reload,&r));
    r.limit_by_category=0;
    CHECK(weather_build_calendar(&reload,&r));
    for (int i=0;i<2000000;i+=13) {
        const WeatherState s=weather_at(&reload,i);
        CHECK(i-s.start<1440 && s.start==s.since);
    }
    puts("PASS midnight deadline, 0/100 daily probability, short limit, invalid weights, preset mode");
    r = rules;
    r.hurricane_days=3;
    r.tropical_days=5;
    r.cooldown_from_day=1;
    memset(r.weights_after[0],0,sizeof(r.weights_after[0]));
    r.weights_after[0][0]=90;
    r.weights_after[0][STORM_CLASS]=10;
    CHECK(!weather_build_calendar(&reload,&r));
    r=rules;
    memset(r.initial_weights,0,sizeof(r.initial_weights));
    r.initial_weights[STORM_CLASS]=100;
    r.hurricane_days=3;
    r.tropical_days=5;
    r.cooldown_from_day=1;
    CHECK(weather_build_calendar(&reload,&r));
    WeatherState initial=weather_at(&reload,0);
    CHECK(initial.extreme_until==(initial.to==HURRICANE ? 4320 : 7200));
    for(int m=1;m<initial.extreme_until;++m) {
        const WeatherState s=weather_at(&reload,m);
        CHECK(!s.start || category(s.to)!=STORM_CLASS);
    }
    puts("PASS initial storm cooldown and zero eligible weight guard");
}

static int fast_frame(void){return 1;}
static void test_handoff(void) {
    for (int i=0;i<26;++i) indices[i]=(uint32_t)i;
    const int minute=16*1440+1430;
    const int64_t ms=(int64_t)minute*MILLIS_PER_MINUTE;
    const GameDate date={.year=1970,.month=0,.day=17,.hour=23,.minute=50};
    WeatherBlend from={30,31,0.4f}, out=single_weather(state_for_minute(minute).to);
    owns_weather=false;
    apply_handoff(from,40,ms,&out,&date);
    CHECK(handoff_active && same_weather(normalize(out),from));
    for (int i=1;i<=35;++i) {
        const WeatherState s=state_for_minute(minute+i);
        const WeatherBlend natural=scheduled_weather(s,weather_progress(&s,minute+i,0));
        const WeatherBlend observed=out;
        out=natural;
        apply_handoff(observed,40,ms+i*MILLIS_PER_MINUTE,&out,&date);
        CHECK(valid_blend(out,40) && handoff_active==(i<35));
        if (i==35) CHECK(same_weather(out,natural));
    }
    puts("PASS 35-minute cross-midnight handoff from simulated override");
    CHECK(clock_jump(144000));
    clock_recent=fast_frame;
    CHECK(!clock_jump(144000) && !clock_jump(700000) && clock_jump(900000) && clock_jump(-1));
    for(int i=1;i<=600;i++){
        int64_t now=ms+35*MILLIS_PER_MINUTE+i*144000LL;
        int at=(int)(now/MILLIS_PER_MINUTE);
        WeatherState s=state_for_minute(at);
        const WeatherBlend natural=scheduled_weather(s,weather_progress(&s,at,(int)(now%MILLIS_PER_MINUTE)));
        WeatherBlend observed=out;
        out=natural;
        apply_handoff(observed,40,now,&out,&date);
        CHECK(!handoff_active && same_weather(out,natural));
    }
    clock_recent=NULL;
    CHECK(clock_jump(144000));
    puts("PASS 600 consecutive 30 Hz accelerated weather frames over 24 game hours");
}

static WeatherBlend simulate_route(int minute, WeatherBlend before, WeatherBlend native, bool live) {
    const GameDate date = {.year=1970,.month=0,.day=minute/1440+1,.hour=minute/60%24,.minute=minute%60};
    route_weather(minute/1440, &native, live, before, &date, weather_control());
    return native;
}

static void test_missions(void) {
    // Private zeroed fixture. No game process or game executable is used.
    title = calloc((size_t)CLOCK + sizeof(GameDate),1);
    CHECK(title);
    const unsigned ids[] = {OVERTIME_TYPE, FORCED_TYPE, OVERRIDE_TYPE, SCRIPT_PREVIOUS, SCRIPT_NEXT};
    for (int i=0;i<5;++i) *(int32_t *)(title+ids[i])=-1;
    uint8_t records[40 * WEATHER_STRIDE]={0};
    for (unsigned i=0;i<WEATHER_PRESET_COUNT;++i) {
        uint32_t hash=name_hash(weather_presets[i]);
        memcpy(records+i*WEATHER_STRIDE,&hash,sizeof(hash));
    }
    *(uint32_t *)(title+TYPE_COUNT)=40;
    *(uint8_t **)(title+TYPE_TABLE)=records;
    CHECK(weather_control()==0);
    const int now=16*1440+645;
    const WeatherState s=weather_at(&calendar,now);
    const WeatherBlend natural=scheduled_weather(s,weather_progress(&s,now,0));
    const WeatherBlend foreign={31,32,0.4f};
    WeatherBlend out=simulate_route(now,natural,foreign,true);
    CHECK(same_weather(out,natural) && owns_weather && !handoff_active);
    title[ON_MISSION]=1;
    CHECK(weather_control()==IN_MISSION);
    // The title pre-writes a different buffer; the ordinary mission must not snap to it.
    out=simulate_route(now+1,foreign,foreign,true);
    CHECK(same_weather(out,natural) && owns_weather && !handoff_active);
    const int signals[]={OVERTIME_TYPE,RELEASE_PENDING,FORCED_TYPE,FREEZE_WEATHER,OVERRIDE_TYPE};
    const unsigned reasons[]={TIMED,RELEASING,FORCED,FROZEN,OVERRIDE};
    for (int k=0;k<5;++k) {
        const bool byte_flag=k==1 || k==3;
        if (byte_flag) title[signals[k]]=1;
        else *(int32_t *)(title+signals[k])=0;
        CHECK(weather_control()==(IN_MISSION|reasons[k]));
        out=simulate_route(now+2,out,foreign,true);
        CHECK(same_weather(out,foreign) && !owns_weather && !handoff_active);
        if (byte_flag) title[signals[k]]=0;
        else *(int32_t *)(title+signals[k])=-1;
    }
    uint32_t mgr[2]={0,1};
    *(uint32_t **)(title+ATMOS_PRESETS)=mgr;
    CHECK(weather_control()==(IN_MISSION|ATMOSPHERE));
    out=simulate_route(now+2,out,foreign,true);
    CHECK(same_weather(out,foreign) && !owns_weather);
    mgr[1]=0;
    *(int32_t *)(title+SCRIPT_PREVIOUS)=0;
    CHECK(!native_control(weather_control()));
    *(int32_t *)(title+SCRIPT_NEXT)=7;
    CHECK(weather_control()==(IN_MISSION|SCRIPT_BLEND));
    title[RELEASE_PENDING]=1;
    out=simulate_route(now+3,out,foreign,true);
    CHECK(same_weather(out,foreign) && last_control==(IN_MISSION|SCRIPT_BLEND|RELEASING));
    *(int32_t *)(title+SCRIPT_PREVIOUS)=-1;
    *(int32_t *)(title+SCRIPT_NEXT)=-1;
    title[ON_MISSION]=0;
    out=simulate_route(now+4,out,foreign,true);
    CHECK(same_weather(out,foreign) && !owns_weather);
    title[RELEASE_PENDING]=0;
    out=simulate_route(now+5,out,foreign,true);
    CHECK(same_weather(out,foreign) && owns_weather && handoff_active);
    const int64_t start=handoff.start;
    for (int i=1;i<=35;++i) {
        // A native forecast probe cannot interrupt a live transition.
        title[FREEZE_WEATHER]=1;
        WeatherBlend probe=simulate_route(now+1440,out,foreign,false);
        CHECK(same_weather(probe,foreign) && owns_weather && handoff_active && last_control==0);
        title[FREEZE_WEATHER]=0;
        out=simulate_route(now+5+i,out,foreign,true);
        CHECK(handoff.start==start && handoff_active==(i<35));
        CHECK(valid_blend(out,40));
    }
    // The fixture seed can schedule a natural change during this handoff.
    const WeatherState end_state=weather_at(&calendar,now+40);
    CHECK(same_weather(out,scheduled_weather(end_state,weather_progress(&end_state,now+40,0))));
    // Overlay applied mid-mission then released without an exit. Normal exit must
    // not restart the fade. A second hard directive must win immediately.
    title[ON_MISSION]=1;
    out=simulate_route(now+41,out,foreign,true);
    *(int32_t *)(title+FORCED_TYPE)=31;
    out=simulate_route(now+42,out,foreign,true);
    CHECK(same_weather(out,foreign) && !owns_weather);
    *(int32_t *)(title+FORCED_TYPE)=-1;
    out=simulate_route(now+43,out,foreign,true);
    CHECK(same_weather(out,foreign) && handoff_active);
    title[ON_MISSION]=0;
    out=simulate_route(now+44,out,foreign,true);
    CHECK(handoff_active && handoff.start==(int64_t)(now+43)*MILLIS_PER_MINUTE);
    title[FREEZE_WEATHER]=1;
    out=simulate_route(now+45,out,foreign,true);
    CHECK(!owns_weather && !handoff_active && same_weather(out,foreign));
    title[FREEZE_WEATHER]=0;
    // Entry after clock skip: blend from the last visible weather, then reach
    // the correct moving endpoint of a natural fade at minute 35.
    const int jump=16*1440+15*60+20;
    out=simulate_route(jump,natural,foreign,true);
    title[ON_MISSION]=1;
    WeatherBlend previous=out;
    out=simulate_route(jump+20,foreign,foreign,true);
    CHECK(handoff_active && same_weather(out,previous));
    for (int i=1;i<=35;++i)
        out=simulate_route(jump+20+i,out,foreign,true);
    WeatherState target=weather_at(&calendar,jump+55);
    CHECK(!handoff_active && same_weather(out,scheduled_weather(target,weather_progress(&target,jump+55,0))));
    *(uint32_t *)(title+TYPE_COUNT)=0;
    out=simulate_route(jump+56,out,foreign,true);
    CHECK(!owns_weather && same_weather(out,foreign));
    free(title);
    title=NULL;
    puts("PASS ordinary mission continuity, native guards, mid-mission override, release, re-entry, forecast isolation, clock jump, table fallback");
}

int wmain(int argc, wchar_t **argv) {
    CHECK(argc==2);
    wchar_t dir[PATH_LENGTH],config[PATH_LENGTH];
    CHECK(wcslen(argv[1])<PATH_LENGTH-40);
    swprintf(dir,PATH_LENGTH,L"%ls\\",argv[1]);
    profile_file(config,dir,L"random-weather.ini");
    wchar_t seed_path[PATH_LENGTH];
    profile_file(seed_path,dir,L"random-weather.seed");
    CHECK(GetFileAttributesW(seed_path)!=INVALID_FILE_ATTRIBUTES);
    CHECK(GetPrivateProfileIntW(L"Weather",L"MaxWeatherHours",0,config)==24);
    CHECK(GetPrivateProfileIntW(L"Weather",L"ForceWindowStartHours",0,config)==12);
    CHECK(GetPrivateProfileIntW(L"Weather",L"LimitByCategory",0,config)==1);
    profile_file(log_path,dir,L"test-handoff.log");
    CHECK(load_settings(dir,config));
    CHECK(rules.change_percent==50 && rules.force_window_start_hours==12 &&
          rules.max_hours==24 && rules.limit_by_category==1);
    CHECK(weather_build_calendar(&calendar,&rules));
    simulate();
    replay();
    test_limits();
    test_handoff();
    test_missions();
    puts("ALL TESTS PASSED");
    return 0;
}
