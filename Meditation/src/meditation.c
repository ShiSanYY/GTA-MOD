// SPDX-License-Identifier: GPL-3.0-or-later
#include "timing.h"
static HINSTANCE instance;
#include "display.h"
static void monitor(void) {
    SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    bool was=down(cfg.key),seen=false;
    DWORD keyAt=0,drawAt=0;
    while(enabled){
        MSG msg;
        while(PeekMessageW(&msg,NULL,0,0,PM_REMOVE)){
            TranslateMessage(&msg);DispatchMessageW(&msg);
        }
        HWND host=foreground();
        sync_buttons(host);bool key=down(cfg.key);
        DWORD now=GetTickCount();
        if(readyTick&&!seen){event("Script timer callback online.");seen=true;}
        bool blocked=!host||paused()||down(VK_ESCAPE)||down(VK_F10)||down(VK_F11);
        if(blocked || ((active || carActive) && (DWORD)(now-(DWORD)heartbeat)>1800 && (LONG)(now-(DWORD)heartbeat)>0)){
            InterlockedExchange(&pendingMove,0);
            InterlockedExchange(&pending,0);
            if(active || carActive){
                // Losing focus or entering a menu always wins over a stalled script.
                LONG wasCancelled=blocked?InterlockedExchange(&cancelled,INTERRUPT_HARD):
                    InterlockedCompareExchange(&cancelled,INTERRUPT_STALL,0);
                if(!wasCancelled)
                    event(!host?"Abort: game lost focus.":paused()?"Abort: pause.":blocked?"Abort: menu.":"Abort: script inactive for 1.8s.");
                InterlockedExchange(&boost,0);
            }
        }else if(key&&!was){
            keyAt=now;
            InterlockedExchange(&keyPressedAt,(LONG)now);
            InterlockedExchange(&pending,1);
            if(active)InterlockedExchange(&boost,0);
        }
        monitor_page_keys(blocked,now);
        if(!blocked && (active==SEATED || active==ENTERING))queue_move_exit();
        was=key;
        if(pending && now-keyAt>450 && InterlockedExchange(&pending,0))event("No game tick for hotkey.");
        if(now-drawAt>=32){draw_clock(host);drawAt=now;}
        Sleep((mouseFilter || pageInput.session)?2:10);
    }
}
static DWORD WINAPI start(void *arg) {
    (void)arg;
    if(!configure())return 0;
    event("Meditation 0.10.11 alpha. VODKA. Vehicle sleep. Four-hour rest. Steady seated expression and compensated 3x default world. ABI reference: worldsmith by worldsmithh.");
    for(int i=0;i<2400;i++) {
        game=(unsigned char*)GetModuleHandleW(L"larp-image-b99f876b74d4a77f.dll");
        if(game)break;
        Sleep(25);
    }
    if(!game || !install()) {event("Unsupported image, occupied call site or world already loaded. Disabled.");return 0;}
    event("Callbacks installed. Waiting for script timer.");
    monitor();return 0;
}
BOOL WINAPI DllMain(HINSTANCE mod,DWORD why,LPVOID reserved) {
    (void)reserved;
    if(why==DLL_PROCESS_ATTACH) {
        instance=mod;DisableThreadLibraryCalls(mod);
        HANDLE h=CreateThread(NULL,0,start,NULL,0,NULL);
        if(h)CloseHandle(h);
    }
    return TRUE;
}

