// Passive observation only. Compare hand travel relative to the moving spine.
// No inference about clip identity from these measurements.
struct SwingProbe {
    Motion gait=Other;
    bool requested=false,reported=false;
    U since=0,last=0,count=0;
    float low[2]{},high[2]{},height[2]{},front[2]{},side[2]{};
    void sample(Actor a,Motion m,bool enabled,U now){
        if(!armTelemetry || callFault)return;
        if(m==Other){count=0;return;}
        if(m!=gait || enabled!=requested || now-last>400)count=0;
        gait=m;requested=enabled;last=now;
        Ped p=a.ped;
        U l=api::bone(p,0xA49BBD43u),r=api::bone(p,0xB35ABA83u),b=api::bone(p,0xE07293B0u);
        bool valid=l<4096 && r<4096 && b<4096 && l!=r && b!=l && b!=r;
        float travel[2]{},z[2]{},lateral[2]{};
        if(valid && !callFault){
            Point spine=api::bonePos.operator()<Point>(p,b);
            Point forward=api::forward.operator()<Point>(p);
            float len=sqrtf(forward.x*forward.x+forward.y*forward.y);
            valid=isfinite(len) && len>.5f;
            for(int i=0;valid && i<2;++i){
                Point h=api::bonePos.operator()<Point>(p,i?r:l);
                float x=h.x-spine.x,y=h.y-spine.y;
                z[i]=h.z-spine.z;
                float d2=x*x+y*y+z[i]*z[i];
                valid=d2>0 && d2<4.f;
                travel[i]=(x*forward.x+y*forward.y)/len;
                lateral[i]=(x*forward.y-y*forward.x)/len;
            }
        }
        // This call starts only with a clean fault flag. A missing diagnostic
        // result must never take the health or fall guard offline.
        if(callFault){armTelemetry=false;callFault=false;valid=false;}
        if(!valid){
            if(!reported)trace("%s arm sample unavailable",a.label());
            reported=true;count=0;return;
        }
        if(!count)since=now;
        for(int i=0;i<2;++i){
            if(!count || travel[i]<low[i])low[i]=travel[i];
            if(!count || travel[i]>high[i])high[i]=travel[i];
            front[i]=(count?front[i]:0.f)+travel[i];
            side[i]=(count?side[i]:0.f)+lateral[i];
            height[i]=(count?height[i]:0.f)+z[i];
        }
        ++count;
        if(now-since<1500)return;
        if(count>=6)trace("%s arms %s owned=%u n=%u span_m(L/R)=%.3f/%.3f mean_z_m(L/R)=%.3f/%.3f front_m=%.3f/%.3f side_m=%.3f/%.3f",
            a.label(),m==Idle?"idle":m==Walk?"walk":m==Run?"run":"sprint",U(enabled),count,
            high[0]-low[0],high[1]-low[1],height[0]/count,height[1]/count,
            front[0]/count,front[1]/count,side[0]/count,side[1]/count);
        count=0;
    }
};
