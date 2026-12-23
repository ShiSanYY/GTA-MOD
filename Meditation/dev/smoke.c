// SPDX-License-Identifier: GPL-3.0-or-later
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <string.h>
int wmain(int argc,wchar_t **argv) {
    if(argc!=4)return 10;
    HMODULE dll=LoadLibraryW(argv[3]);
    if(!dll){fprintf(stderr,"Windows loader error %lu\n",GetLastError());return 11;}
    int (*recent)(void)=(int (*)(void))(void*)GetProcAddress(dll,"MeditationClockRecent");
    if(!recent || recent())return 13;
    for(int i=0;i<100;i++){
        Sleep(20);
        FILE *log=_wfopen(L"meditation.log",L"rb");
        if(!log)continue;
        char s[4096]={0};
        size_t n=fread(s,1,sizeof(s)-1,log);fclose(log);
        if(n && strstr(s,"Meditation 0.10.11 alpha.") && !strstr(s,"Callbacks installed.")){
            puts("Windows loader: DLL attach, configuration and log startup OK (no game process).");
            return 0;
        }
    }
    return 12;
}

