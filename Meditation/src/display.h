// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#ifndef MED_DIB_TEST
static HWND overlay;
static HHOOK mouseFilter;
static LRESULT CALLBACK filter_buttons(int code, WPARAM msg, LPARAM info){
    if(code==HC_ACTION && (msg==WM_LBUTTONDOWN || msg==WM_LBUTTONUP || msg==WM_RBUTTONDOWN || msg==WM_RBUTTONUP)){
        int key=msg==WM_LBUTTONDOWN||msg==WM_LBUTTONUP?VK_LBUTTON:VK_RBUTTON;
        bool pressed=msg==WM_LBUTTONDOWN||msg==WM_RBUTTONDOWN;
        if(mouse_edge(key,pressed,foreground()!=NULL))return 1;
    }
    return CallNextHookEx(NULL,code,msg,info);
}
static void sync_buttons(HWND host) {
    static bool warned;
    if(!host || cancelled || paused() || (!active && !finishing && !releaseLatch && !mouseHeld)){
        if(mouseFilter){UnhookWindowsHookEx(mouseFilter);mouseFilter=NULL;}
        InterlockedExchange(&mouseHeld,0);
    }else if(cfg.mouseGate && !mouseFilter && !warned) {
        mouseFilter=SetWindowsHookExW(WH_MOUSE_LL,filter_buttons,instance,0);
        if(!mouseFilter){warned=true;event("Mouse filter unavailable, native control blocking only.");}
        else event("Mouse filter enabled.");
    }
}
static LRESULT CALLBACK window_proc(HWND w,UINT msg,WPARAM wp,LPARAM lp) {
    if(msg==WM_NCHITTEST)return HTTRANSPARENT;
    if(msg==WM_MOUSEACTIVATE)return MA_NOACTIVATE;
    return DefWindowProcW(w,msg,wp,lp);
}
#endif
// Draw into a 32-bit top-down DIB. Convert text coverage to premultiplied
// alpha explicitly, so transparent pixels never depend on a color key.
static bool compose(HDC dc,int width,int height,int ht,const char *text,uint32_t *pixels) {
    HFONT font=CreateFontW(-ht,0,0,0,FW_BOLD,0,0,0,DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,
                           FIXED_PITCH,L"Consolas");
    if(!font)return false;
    HFONT prev=SelectObject(dc,font);
    RECT r={0,0,width,height};
    SetBkMode(dc,TRANSPARENT);
    SetTextColor(dc,RGB(255,255,255));
    memset(pixels,0,width*height*4);
    int lines=DrawTextA(dc,text,-1,&r,DT_CENTER|DT_VCENTER|DT_SINGLELINE|DT_NOPREFIX);
    GdiFlush();SelectObject(dc,prev);DeleteObject(font);
    int edge=max(1,ht/20);
    unsigned ink=0;
    for(int y=0;y<height;y++)for(int x=0;x<width;x++){
        int index=y*width+x;
        unsigned alpha=pixels[index]&255u;
        if(alpha>100)ink++;
        if(!alpha){
            for(int j=max(0,y-edge);j<=min(height-1,y+edge);j++)
                for(int i=max(0,x-edge);i<=min(width-1,x+edge);i++)
                    if((pixels[j*width+i]&255u)>90)alpha=224;
            pixels[index]=alpha<<24;
        }else pixels[index]=0xff000000u|(alpha*0x010101u);
    }
    return lines>0 && ink>20;
}
// NativeAutoDrive uses the minimap's left and bottom offsets, reflected
// vertically. Align the visible outline rather than the padded GDI canvas.
static POINT clock_anchor(int width,int height){
    return (POINT){MulDiv(width,43,2560),MulDiv(height,38,1440)};
}
static POINT clock_origin(const uint32_t *px,int width,int height){
    POINT origin={width,height};
    for(int y=0;y<height;y++)for(int x=0;x<width;x++){
        if(!(px[y*width+x]>>24))continue;
        if(x<origin.x)origin.x=x;
        if(y<origin.y)origin.y=y;
    }
    return origin;
}
#ifndef MED_DIB_TEST
static void draw_clock(HWND host) {
    static int lastX,lastY,lastH;
    static char prev[9];
    RECT r;
    char text[9];
    if(!cfg.hud || !host || !clock_visible(active) || cancelled || paused() ||
       !clock_text(text,U32(0xab5cdd0),U32(0xab5cdd4),U32(0xab5cdd8)) ||
       !GetClientRect(host,&r) || r.bottom<200) {
        if(overlay && IsWindowVisible(overlay))ShowWindow(overlay,SW_HIDE);
        return;
    }
    if(!overlay){
        WNDCLASSW wc={.lpfnWndProc=window_proc,.hInstance=instance,.lpszClassName=L"MeditationClockV5"};
        RegisterClassW(&wc);
        overlay=CreateWindowExW(WS_EX_TOPMOST|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE|WS_EX_LAYERED|WS_EX_TRANSPARENT,
                               wc.lpszClassName,L"Meditation time",WS_POPUP,0,0,320,90,NULL,NULL,instance,NULL);
        if(!overlay){event("HUD creation failed.");cfg.hud=false;return;}
    }
    int ht=max(22,r.bottom*35/1080),width=ht*5,height=ht*3/2;
    POINT at=clock_anchor(r.right,r.bottom);
    if(!ClientToScreen(host,&at))return;
    bool first=!IsWindowVisible(overlay);
    if(!first && !strcmp(text,prev) && ht==lastH && at.x==lastX && at.y==lastY)return;
    HDC screen=GetDC(NULL),dc=CreateCompatibleDC(screen);
    BITMAPINFO bmp={.bmiHeader={.biSize=sizeof(BITMAPINFOHEADER),.biWidth=width,.biHeight=-height,
                              .biPlanes=1,.biBitCount=32,.biCompression=BI_RGB}};
    void *px=NULL;
    HBITMAP dib=CreateDIBSection(screen,&bmp,DIB_RGB_COLORS,&px,NULL,0);
    bool ok=false;
    if(dc&&dib&&px){
        HGDIOBJ old=SelectObject(dc,dib);

        BLENDFUNCTION blend={AC_SRC_OVER,0,255,AC_SRC_ALPHA};
        ok=compose(dc,width,height,ht,text,px);
        POINT origin=ok?clock_origin(px,width,height):(POINT){0};
        SIZE size={width-origin.x,height-origin.y};
        ok=ok && UpdateLayeredWindow(overlay,screen,&at,&size,dc,&origin,0,&blend,ULW_ALPHA)
            && SetWindowPos(overlay,HWND_TOPMOST,0,0,0,0,SWP_NOACTIVATE|SWP_NOMOVE|SWP_NOSIZE|SWP_SHOWWINDOW);
        SelectObject(dc,old);
    }
    if(dib)DeleteObject(dib);
    if(dc)DeleteDC(dc);
    ReleaseDC(NULL,screen);
    if(ok){
        strcpy(prev,text);lastX=at.x;lastY=at.y;lastH=ht;
        if(first){
            char line[128];snprintf(line,sizeof line,"HUD %s x=%ld y=%ld w=%d h=%d visible=%d",text,at.x,at.y,width,height,IsWindowVisible(overlay));event(line);
        }
    }else {
        char line[96];snprintf(line,sizeof line,"HUD draw failed: %lu",GetLastError());event(line);
        ShowWindow(overlay,SW_HIDE);cfg.hud=false;
    }
}
#endif
