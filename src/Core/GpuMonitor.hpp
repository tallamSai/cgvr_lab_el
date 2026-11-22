#pragma once
#include <windows.h>
#include <cstring>
#include <string_view>
namespace rs {
// NVML exposes a C ABI. Resolve only the small, optional subset used here.
class GpuMonitor {
    HMODULE dll{};
    void *device{};
    using Clock=int(*)(void*,unsigned,unsigned*);
    using Reasons=int(*)(void*,unsigned long long*);
    using Shutdown=int(*)();
    Shutdown shutdown{};
    Clock clock{},maximum{},temperature{};
    Reasons reasons{};
    double next=0;
    template<class T>T symbol(const char *s){return reinterpret_cast<T>(GetProcAddress(dll,s));}
public:
    unsigned mhz=0,maxMHz=0,temp=0;unsigned long long flags=0;
    explicit GpuMonitor(std::string_view renderer){
        dll=LoadLibraryExW(L"nvml.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
        if(!dll)return;
        auto init=symbol<int(*)()>("nvmlInit_v2");
        if(!init||init())return;
        shutdown=symbol<Shutdown>("nvmlShutdown");
        auto count=symbol<int(*)(unsigned*)>("nvmlDeviceGetCount_v2");
        auto handle=symbol<int(*)(unsigned,void**)>("nvmlDeviceGetHandleByIndex_v2");
        auto name=symbol<int(*)(void*,char*,unsigned)>("nvmlDeviceGetName");
        unsigned n=0;if(!count||!handle||!name||count(&n))return;
        for(unsigned i=0;i<n;i++){void *d{};char label[128]{};
            if(!handle(i,&d)&&!name(d,label,sizeof(label))&&renderer.find(label)!=renderer.npos){device=d;break;}}
        clock=symbol<Clock>("nvmlDeviceGetClockInfo");maximum=symbol<Clock>("nvmlDeviceGetMaxClockInfo");
        temperature=symbol<Clock>("nvmlDeviceGetTemperature");reasons=symbol<Reasons>("nvmlDeviceGetCurrentClocksThrottleReasons");
    }
    ~GpuMonitor(){if(shutdown)shutdown();if(dll)FreeLibrary(dll);}
    bool sample(double now){
        if(!device||now<next)return false;next=now+1.;
        if(!clock||clock(device,0,&mhz))mhz=0;
        if(!maximum||maximum(device,0,&maxMHz))maxMHz=0;
        if(!temperature||temperature(device,0,&temp))temp=0;
        if(!reasons||reasons(device,&flags))flags=0;return mhz!=0;
    }
};
}
