// Coordinates relative to spine1, expressed in the actor's horizontal
// frame. Comparing world coordinates would reject every moving actor.
struct HandSample {
    float side=0,forward=0,height=0,distance=-1;
    static HandSample read(Ped p,bool left){
        U hand=api::bone(p,left?0xA49BBD43u:0xB35ABA83u);
        U spine=api::bone(p,0xE07293B0u);
        if(hand>=4096 || spine>=4096 || hand==spine)return {};
        Point h=api::bonePos.operator()<Point>(p,hand),b=api::bonePos.operator()<Point>(p,spine);
        Point f=api::forward.operator()<Point>(p);
        float length=sqrtf(f.x*f.x+f.y*f.y);
        float x=h.x-b.x,y=h.y-b.y,z=h.z-b.z,d=sqrtf(x*x+y*y+z*z);
        if(!isfinite(length)||length<.5f||!isfinite(d)||d<=0||d>=2.f)return {};
        return {(x*f.y-y*f.x)/length,(x*f.x+y*f.y)/length,z,d};
    }
    float separation(HandSample b) const {
        if(distance<0 || b.distance<0)return -1.f;
        float x=side-b.side,y=forward-b.forward,z=height-b.height;
        return sqrtf(x*x+y*y+z*z);
    }
};

// Use only the middle of each one-shot. At the default 100 ms poll
// the old idle cut landed as late as .590. Leave room for tick jitter
// and the outgoing blend before the wrist starts returning to the side.
struct Window { const Clip* clip; float start,cut,latest,blend,rate; };
constexpr Window windows[]={
    {idlePain,.30f,.47f,.535f,.38f,.45f},
    {walkPain,.25f,.415f,.475f,.32f,.68f},
    {runPain,.375f,.615f,.665f,.35f,.46f}
};
constexpr const Window& windowFor(Motion m){return windows[U(m)-U(Idle)];}

struct Hold {
    U began=0,cycleMs=0,requestedAt=0,reported=0,confirmedLoops=0,progressAt=0;
    float from=0,peak=-1,progress=0;
    bool entered=false,pending=false,tail=false;
    HandSample before{};
    U elapsed(U now) const {return entered?now-began:0;}
    void finish(Actor a,U now,const char* why){
        if(tail)return;
        tail=true;
        trace("%s hold tail reason=%s loops=%u middle_ms=%u pending=%u",
            a.label(),why,confirmedLoops,elapsed(now),U(pending));
    }
    // A rewind is accepted only after the game reports the requested
    // phase range. Never resend a pending request or freeze a frame.
    void advance(Actor a,const Window& w,U now,float phase,float previous,HandSample h){
        if(tail || callFault)return;
        if(!isfinite(phase)||phase<0 || phase>1){finish(a,now,"phase");return;}
        if(pending){
            if(phase>=w.start-.025f && phase<=w.start+.11f && phase<from-.05f){
                pending=false;++confirmedLoops;
                float delta=h.separation(before);
                peak=fmaxf(peak,delta);
                if(confirmedLoops<=2 || now-reported>=5000){
                    trace("%s hold rewind confirmed gait=%u loops=%u middle_ms=%u cycle_ms=%u from=%.3f phase=%.3f sample_delta_max_m=%.3f",
                        a.label(),U(w.clip->gait),confirmedLoops,elapsed(now),cycleMs,from,phase,peak);
                    reported=now;peak=-1;
                }
            }else if(now-requestedAt>=550 || phase<w.start-.06f){
                finish(a,now,"rewind unconfirmed");return;
            }else return;
        }else if(phase+.04f<previous){
            finish(a,now,"unexpected phase change");return;
        }
        if(phase<w.start)return;
        if(phase>w.latest){finish(a,now,"missed window");return;}
        if(!entered){entered=true;began=now;}
        if(phase<w.cut)return;
        if(confirmedLoops && now-requestedAt<650){finish(a,now,"early wrap");return;}
        if(!api::loaded(w.clip->dict)||callFault){finish(a,now,"dictionary");return;}
        PoseRequest r{0,w.clip->dict,w.clip->clip};
        r.start=w.start;r.rate=w.rate;r.blendIn=r.blendOut=w.blend;
        api::playPose(a.ped,&r);
        if(!confirmedLoops)trace("%s hold try gait=%u %s %.3f->%.3f blend_s=%.3f rate=%.2f",
            a.label(),U(w.clip->gait),w.clip->part,phase,w.start,w.blend,w.rate);
        cycleMs=confirmedLoops?now-requestedAt:0;
        pending=true;from=phase;requestedAt=now;before=h;
    }
};
