#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#define API __declspec(dllexport)
typedef void (*key_fn)(DWORD,WORD,BYTE,BOOL,BOOL,BOOL,BOOL);
static HMODULE owner;
static void (*onUnload)(void);
static unsigned bits;
API void unloadHandlerRegister(HMODULE h,void(*cb)(void)){owner=h;onUnload=cb;if(h&&cb)bits|=1;}
API void scriptRegister(HMODULE h,void(*fn)(void)){if(h==owner&&fn)bits|=2;}
API void scriptUnregister(HMODULE h){if(h==owner)bits|=4;}
API unsigned verify(int run){if(run&&onUnload)onUnload();return bits;}
API void scriptWait(DWORD ms){(void)ms;}
API void keyboardHandlerRegister(key_fn fn){(void)fn;}
API void keyboardHandlerUnregister(key_fn fn){(void)fn;}
API void nativeInit(uint64_t id){(void)id;}
API void nativePush64(uint64_t arg){(void)arg;}
API uint64_t *nativeCall(void){return NULL;}
API BOOL nativeExists(uint64_t id){(void)id;return FALSE;}
API void logLine(const char *s){(void)s;}
API void showNotification(const char *s){(void)s;}
API int createTextureFromPixels(const void* pixels,int w,int h){
    (void)pixels;(void)w;(void)h;return -1;
}
API void drawImage(int id,float x,float y,float w,float h,float alpha){
    (void)id;(void)x;(void)y;(void)w;(void)h;(void)alpha;
}
API void releaseTexture(int id){(void)id;}
API float getTextWidth(const char *s,float h){(void)s;return h;}
API unsigned getGameVersion(void){return 0;}
API void *getGameImage(size_t* n){*n=0;return NULL;}
API int hookInstall(HMODULE h,void* a,void* fn,void** orig,const void* expected,int len){
    (void)h;(void)a;(void)fn;(void)orig;(void)expected;(void)len;
    return 0;
}
