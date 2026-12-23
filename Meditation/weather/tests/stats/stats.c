#include <stdio.h>
#include "schedule.h"
#define N 500000
enum { START=16*1440+405, STOP=START+30*1440 };
static int n,ns,hh[100],storms[100],seen[26],trace;
static void record_event(WeatherState s){
    if(s.start<START||s.start>=STOP)return;
    if(s.to>=24) storms[ns++]=s.start;
    if(s.to==25) hh[n++]=s.start;
    if(trace) {seen[s.to]++;if(s.to>=24) printf("actual day %d %02d:%02d %s -> %s reason %d\n",s.start/1440+1,(s.start/60)%24,s.start%60,weather_presets[s.from],weather_presets[s.to],s.reason);}
}
#include "instrumented.inc"
int main(void){
    WeatherRules r={.change_percent=50,.initial_weights={30,25,15,15,5,10},.weights_after={{5,15,35,30,5,10},{35,40,15,10,0,0}},.force_window_start_hours=12,.max_hours=24,.limit_by_category=1};
    FILE* f=fopen("random-weather.seed","rb");
    if(!f||fread(&r.seed,8,1,f)!=1)return 1;
    fclose(f);
    int any=0,anyStorm=0,fixed=0,exact=0,exactTail=0,sum=0,sumS=0,zero=0;
    for(int i=0;i<=N;i++){
        if(i)r.seed=mix(UINT64_C(0x9e3779b97f4a7c15)*i);
        trace=i==0;
        int first=draw_preset(&r,0,-1,false);
        WeatherState state={.from=first,.to=first,.reason=INITIAL,.deadline=deadline_for(&r,0)};
        n=ns=0;
        for(int d=0;d<=46;d++) state=advance_day(&r,state,d,(d+1)*1440-1);
        if(!i){if(n!=3||ns!=3||hh[0]!=26781||hh[1]!=29081||hh[2]!=33545)return 2;continue;}
        sum+=n;sumS+=ns;zero+=n==0;
        int cluster=0,co=0,pre=0;
        for(int j=0;j<n;j++){
            if(j>=2&&hh[j]-hh[j-2]<=8640) cluster=1;
            if(hh[j]>=18*1440&&hh[j]<24*1440)pre++;
        }
        for(int j=2;j<ns;j++)if(storms[j]-storms[j-2]<=8640)co=1;
        any+=cluster; anyStorm+=co; fixed+=pre>=3;
        exact+=(cluster&&n==3&&ns==3);
        exactTail+=(cluster&&n==3&&ns==3&&hh[2]<=STOP-20*1440);
    }
    printf("samples %d totalH %d totalStorm %d noH %d fixed_19_24 %d any144h3H %d any144h3Storm %d only3H_cluster_noOther %d and20dTail %d\n",N,sum,sumS,zero,fixed,any,anyStorm,exact,exactTail);
    return 0;
}
