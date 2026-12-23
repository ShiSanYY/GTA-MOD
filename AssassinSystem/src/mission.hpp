#pragma once
// Hunt-only modes. This reads the value written by the
// game's SET_MISSION_FLAG. It cannot tell whether a story flow is ticking.
namespace assassin {
struct MissionFlag {
    static constexpr size_t imageSize=0x0B06D000;
    static constexpr U flag=0x09E40E38;
    static constexpr U call=0x03E90E11,writer=0x03E95DE0;
    static constexpr unsigned char callerBytes[]={0x83,0x38,0,0x0F,0x95,0xC1,0xE8,0xC4,0x4F,0,0};
    static constexpr unsigned char writerBytes[]={0x38,0x0D,0x52,0xB0,0xFA,5,0x74,6,0x88,0x0D,0x4A,0xB0,0xFA,5,0xC3};
    const volatile unsigned char* value=nullptr;
    bool fault=false;
    int last=-1;
    bool bind(){
        size_t bytes=0;
        auto base=static_cast<const unsigned char*>(getGameImage(&bytes));
        if(!base || bytes!=imageSize || getGameVersion()!=1794606036 || fault)return false;
        __try {
            if(memcmp(base+call,callerBytes,sizeof callerBytes) ||
               memcmp(base+writer,writerBytes,sizeof writerBytes))return false;
            value=base+flag;
            return true;
        } __except(EXCEPTION_EXECUTE_HANDLER){fault=true;return false;}
    }
    int read(){
        if(fault || !value)return -1;
        int n=-1;
        __try {n=*value;} __except(EXCEPTION_EXECUTE_HANDLER){n=-1;}
        if(n<0 || n>1){
            fault=true;
            logLine("[Assassin] mission flag invalid. Stopping hunt.");
            return -1;
        }
        if(last!=n){
            logLine(n?"[Assassin] mission flag=1":"[Assassin] mission flag=0");
            last=n;
        }
        return n;
    }
};
inline MissionFlag missionFlag{};
}
