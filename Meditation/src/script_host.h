// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// The two timer callbacks can run in many scripts within one game frame.
// Camera, light and face resources can be reclaimed with their creator.
// Prefer a caller already ticking continuously before F12. Observe bounded
// samples of thread IDs only, without retaining any VM pointers.
enum { HOST_SLOTS=24, HOST_PROBES=64, HOST_STREAK=60 };
typedef struct {int id; uint32_t frame,streak;} TimerCaller;
static struct {
    TimerCaller callers[HOST_SLOTS];
    uint32_t frame,probes;
    int preferred;
    bool started,matched,done;
} host;
static int preferred_caller(uint32_t frame,int exclude){
    uint32_t best=HOST_STREAK-1;
    int id=0;
    for(unsigned i=0;i<HOST_SLOTS;i++){
        const TimerCaller *p=&host.callers[i];
        if(p->id && p->id!=exclude && frame-p->frame==1 && p->streak>best){
            id=p->id;best=p->streak;
        }
    }
    return id;
}
static void record_caller(int id,uint32_t frame){
    if(!id || id==-1)return;
    TimerCaller *freeSlot=NULL;
    for(unsigned i=0;i<HOST_SLOTS;i++){
        TimerCaller *p=&host.callers[i];
        if(p->id==id){
            if(p->frame==frame)return; // repeated timer calls are one observation
            p->streak=frame-p->frame==1?p->streak+1:1;
            p->frame=frame;
            return;
        }
        if(!freeSlot && (!p->id || frame-p->frame>1))freeSlot=p;
    }
    if(freeSlot)*freeSlot=(TimerCaller){id,frame,1};
}
static bool host_callback(uint32_t frame){
    if(!host.started || host.frame!=frame){
        // If a live script stopped ticking, fall back next frame. No input
        // is consumed by a caller that was skipped while awaiting the host.
        if(!host.matched || frame-host.frame!=1)
            host.preferred=preferred_caller(frame,0);
        host.frame=frame;host.started=true;
        host.matched=host.done=false;host.probes=0;
    }
    if(host.done)return false;
    int id=VAL(GET_ID_OF_THIS_THREAD);
    host.probes++;
    if(host.preferred && id!=host.preferred && host.probes==1){
        // A retired owner may take the shot with it. Dispatch a replacement
        // in this very frame rather than waiting for a callback that cannot run.
        if(!VAL(IS_THREAD_ACTIVE,host.preferred,0)){
            int old=host.preferred;
            host.preferred=preferred_caller(frame,old);
            if(active==ENTERING || active==SEATED)event("Camera script retired. Selecting live callback.");
        }else if(active==ENTERING || active==SEATED){
            // Protect controls even on the one frame a live owner sleeps.
            block_controls(false);
        }
    }
    record_caller(id,frame);
    host.matched=host.preferred && id==host.preferred;
    host.done=host.matched || host.probes>=HOST_PROBES;
    return host.matched || (!host.preferred && host.probes==1) ||
           (host.preferred && host.probes>=HOST_PROBES);
}
