// Local ABI stand-in for the Windows loader test. Never distribute this test DLL to mods.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#define API __declspec(dllexport)
static HMODULE owner;
static void (*cleanup)(void);
static unsigned bits;
API void unloadHandlerRegister(HMODULE h,void(*fn)(void)){owner=h;cleanup=fn;if(h && fn)bits|=1;}
API void scriptRegister(HMODULE h,void(*fn)(void)){if(h==owner && fn)bits|=2;}
API void scriptUnregister(HMODULE h){if(h==owner)bits|=4;}
API unsigned verify(int run){if(run && cleanup)cleanup();return bits;}
API void scriptWait(DWORD ms){(void)ms;}
API void nativeInit(uint64_t id){(void)id;}
API void nativePush64(uint64_t v){(void)v;}
API uint64_t *nativeCall(void){return NULL;}
API BOOL nativeExists(uint64_t id){(void)id;return FALSE;}
API void logLine(const char *s){(void)s;}
API unsigned getGameVersion(void){return 0;}
