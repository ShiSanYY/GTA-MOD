// Only the original driver's base poses. Steering, grip changes, control
// inputs and the driving task remain with the game.
struct DriverSet {const char* family; U normal,hurt;};
constexpr DriverSet sets[]={
    {"standard",0x2D610262,0xD3024744},
    {"classic",0x24A09C0E,0x96186B47},
    {"sports",0x56D7FA4F,0x65FED431},
    {"supercar",0x6E01E2DE,0xD77EB655},
    {"suv",0x30AF01BC,0xCFE54F67},
    {"pickup",0x6B12C269,0x2A97E954},
    {"truck",0x1EFD2FC2,0x97E879D6},
    {"van",0xBA5E730E,0x8260659A}
};
constexpr U familyCount=sizeof(sets)/sizeof(sets[0]);
constexpr U posture[]={0x48A35826,0x3E687B03,0x872A0165};
constexpr const char* postureName[]={"still","sit_slow","sit_fast"};
struct DriverStream {
    U users=0;
    bool requested=false;
    void add(U d){
        ++users;
        if(!requested && !api::loaded(d) && !callFault){
            api::requestDict(d);
            requested=true;
        }
    }
    void drop(U d){
        if(--users==0 && requested){api::dropDict(d);requested=false;}
    }
};
DriverStream streams[familyCount];
struct Driving {
    U family=familyCount,active=3,want=3,changed=0,sent=0,checked=0,failures=0,observed=3;
    U loadingAt=0;
    bool scanned=false,confirmed=false,unavailable=false,loadingFailed=false;
    void stop(Actor a){
        if(active<3 && a.present() && api::playingClip(a.ped,sets[family].hurt,posture[active],1u)){
            api::stopPose(a.ped,sets[family].hurt,posture[active],.3f);
            trace("%s driving stop %s",a.label(),postureName[active]);
        }
        active=3;confirmed=false;
    }
    void release(Actor a){
        stop(a);
        if(family<familyCount)streams[family].drop(sets[family].hurt);
        *this={};
    }
    // Prefer positive matches. With blended locomotion the clip query can
    // be silent. Only use the residency hint if exactly one family is loaded.
    U identifySet(Actor a){
        U only=familyCount,count=0;
        for(U i=0;i<familyCount;++i){
            if(!api::loaded(sets[i].normal))continue;
            ++count;only=i;
        }
        if(count==1)return only;
        if(count>1){
            for(U i=0;i<familyCount;++i){
                if(!api::loaded(sets[i].normal))continue;
                for(U part:posture)if(api::playingClip(a.ped,sets[i].normal,part,1u))return i;
            }
        }
        return familyCount;
    }
    void update(Actor a,U now){
        Ped p=a.ped;
        if(api::phone(p)||api::aim(p)||api::driveby(p)||api::shooting(p)||!api::wheels(a.vehicle)){
            stop(a);want=3;return;
        }
        float forward=api::localSpeed.operator()<Point>(a.vehicle,1u).y;
        if(callFault || !isfinite(forward) || forward<-.25f){stop(a);want=3;return;}
        if(!scanned || now-checked>=1500){
            U index=identifySet(a);
            if(index!=family){
                release(a);
                if(index<familyCount && !callFault && api::dictExists(sets[index].hurt)){
                    family=index;loadingAt=now;
                    streams[index].add(sets[index].hurt);
                    trace("%s driving family=%s candidate=%08X",a.label(),sets[index].family,sets[index].hurt);
                }
            }
            if(family==familyCount && !unavailable){
                trace("%s driving family unresolved, native injury only",a.label());unavailable=true;
            }
            scanned=true;checked=now;
        }
        if(family==familyCount || failures>=3 || callFault)return;
        const auto& f=sets[family];
        if(!api::loaded(f.hurt)){
            if(active<3){stop(a);want=3;}
            if(!loadingFailed && now-loadingAt>=2500){
                loadingFailed=true;trace("%s driving dictionary not loaded %08X",a.label(),f.hurt);
            }
            return;
        }
        if(active<3){
            if(api::playingClip(p,f.hurt,posture[active],1u)){
                if(!confirmed)trace("%s driving MATCH %s/%s",a.label(),f.family,postureName[active]);
                confirmed=true;
                if(now-sent>=2000)failures=0;
            }else if(confirmed || now-sent>=900){
                if(now-sent<2000)++failures;
                trace("%s driving %s failures=%u",a.label(),confirmed?"ended":"unconfirmed",failures);
                active=3;confirmed=false;want=3;return;
            }
        }
        // Let native playback win over the trial. Never stop an observed clip.
        if(active==3){
            for(U i=0;i<3;++i)if(api::playingClip(p,f.hurt,posture[i],1u)){
                if(observed!=i)trace("%s driving native MATCH %s/%s",a.label(),f.family,postureName[i]);
                observed=i;want=3;return;
            }
            observed=3;
        }
        // Speed is a fallback only for native blends with no positive match.
        U next=forward<(want==0 ? .75f : .25f) ? 0u : forward>(want==2 ? 12.f : 15.f) ? 2u : 1u;
        for(U i=0;i<3;++i)if(api::playingClip(p,f.normal,posture[i],1u)){next=i;break;}
        if(want!=next){want=next;changed=now;return;}
        if(now-changed<450 || active==next || callFault)return;
        if(api::playingClip(p,f.hurt,posture[next],1u)||callFault)return;
        stop(a);
        if(callFault)return;
        PoseRequest r{0,f.hurt,posture[next]};
        r.start=0;r.rate=1.f;r.blendIn=.5f;r.blendOut=.3f;
        r.options=128;r.flags=1;r.duration=15000;
        api::playPose(p,&r);
        sent=now;active=next;confirmed=false;
        trace("%s driving submit %s/%s [%08X/%08X] forward=%.2f",a.label(),f.family,postureName[next],f.hurt,posture[next],forward);
    }
};
