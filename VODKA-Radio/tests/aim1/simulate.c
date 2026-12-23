#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <assert.h>
#include <stdio.h>
#include <setjmp.h>
static DWORD now=0;
static int logkeys[32],count;
static jmp_buf done;
static wchar_t name[960];
static DWORD pathOf(HMODULE m,wchar_t *out,DWORD n){(void)m;assert(wcslen(name)<n);wcscpy(out,name);return (DWORD)wcslen(name);}
static HWND window(void){return (HWND)(uintptr_t)(now<2050||now>=2160?1:0);}
static SHORT keyDown(int key){
  int down=0;
  if(key=='1')down=(now>=40&&now<55)||(now>=260&&now<690)||(now>=800&&now<1550)||(now>=1650&&now<1810)||(now>=2000&&now<2400);
  if(key==VK_RBUTTON)down=(now>=20&&now<200)||(now>=240&&now<310)||(now>=500&&now<630)||(now>=1350&&now<1410)||(now>=1600&&now<2500);
  if(key==VK_CONTROL)down=now>=1620&&now<1680;
  return down?(SHORT)0x8000:0;
}
static UINT recordInput(UINT n,INPUT *events,int bytes){
 assert(n==1 && bytes==sizeof(INPUT));KEYBDINPUT k=events->ki;
 assert(k.dwFlags&KEYEVENTF_SCANCODE);
 if(k.wScan==0x48||k.wScan==0x4b)assert(k.dwFlags&KEYEVENTF_EXTENDEDKEY);
 assert(count<32);
 if(count==1)assert(now==150);if(count==3)assert(now==310);if(count==6)assert(now==1485);if(count==9)assert(now==2050);logkeys[count++]=(k.dwFlags&KEYEVENTF_KEYUP)?-k.wScan:k.wScan;
 printf("%lu ms %s %02X\n",now,(k.dwFlags&KEYEVENTF_KEYUP)?"release":"press",k.wScan);
 return 1;
}
static void advance(DWORD ms);
#define Sleep advance
static DWORD readClock(void){return now;}
#define GetTickCount readClock
#define GetForegroundWindow window
#define GetWindowThreadProcessId(w,p) ((void)(w),*(p)=GetCurrentProcessId(),1)
#define GetClientRect(w,r) ((void)(w),(r)->right=1920,(r)->bottom=1080,1)
#define GetAsyncKeyState keyDown
#define SendInput recordInput
#define GetModuleFileNameW pathOf
#define SetWindowsHookExW(a,b,c,d) ((HHOOK)(uintptr_t)1)
#define UnhookWindowsHookEx(a) ((void)(a))
#define CallNextHookEx(a,b,c,d) 0
#include "RadioWheel.c"
static void advance(DWORD ms){
 if(now==1350||now==1410){
  MSG event={0};event.hwnd=window();event.message=now==1350?WM_RBUTTONDOWN:WM_RBUTTONUP;
  messages(HC_ACTION,PM_REMOVE,(LPARAM)&event);
  assert(event.message==WM_NULL);
 }
 now+=ms;if(now>=2600)longjmp(done,1);
}
int wmain(int argc,wchar_t** argv){
 assert(argc==2);swprintf(name,960,L"%ls\\vodka.exe",argv[1]);
 if(!setjmp(done))worker(NULL);
 int wanted[]={0x48,-0x48,0x48,-0x48,0x4b,0x10,-0x10,-0x4b,0x48,-0x48};
 assert(count==10 && !memcmp(logkeys,wanted,sizeof(wanted)));
 puts("PASS actual worker: aim tap, early aim release, hold, station right click, modifier, focus loss/return");
 return 0;
}

