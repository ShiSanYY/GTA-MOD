#include <process.h>
#include <stdlib.h>
int main(int argc,char**argv){
    const char *a[128]={"E:\\GTA\\ModsDev\\_tools\\zig-x86_64-windows-0.14.1\\zig.exe","dlltool"};
    if (argc>125) return 2;
    for(int i=1;i<argc;i++) a[i+1]=argv[i];
    return (int)_spawnv(_P_WAIT,a[0],a);
}
