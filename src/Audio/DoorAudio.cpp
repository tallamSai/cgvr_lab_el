#include "Audio/DoorAudio.hpp"
#define MA_NO_DECODING
#define MA_NO_ENCODING
#define MA_NO_RESOURCE_MANAGER
#define MA_NO_ENGINE
#define MINIAUDIO_IMPLEMENTATION
#include <miniaudio.h>
#include <array>
#include <atomic>
#include <cmath>
#include <algorithm>
#include <cstdio>
namespace rs {
struct DoorAudio::Impl {
    std::atomic<float> gain{1.f};
    ma_device device{};
    std::array<float,24000> samples{};
    std::atomic<bool> start{false};
    size_t cursor=samples.size();
    bool ready=false;
    static void render(ma_device *dev,void *out,const void *,ma_uint32 count){
        auto &s=*static_cast<Impl*>(dev->pUserData);
        if(s.start.exchange(false,std::memory_order_relaxed))s.cursor=0;
        auto *dst=static_cast<float*>(out);
        size_t n=std::min<size_t>(count,s.samples.size()-s.cursor);
        float gain=s.gain.load(std::memory_order_relaxed);
        for(size_t i=0;i<n;++i)dst[i]=gain*s.samples[s.cursor+i];
        std::fill(dst+n,dst+count,0.f);s.cursor+=n;
    }
    Impl(){
        for(size_t i=0;i<samples.size();++i){
            double t=i/48000.,env=std::min(1.,t/.024)*std::min(1.,(.5-t)/.10);
            samples[i]=float(env*(.043*std::sin(6.283185*(96*t-31*t*t))+.023*std::sin(6.283185*530*t)*std::exp(-34*t)));
        }
        auto config=ma_device_config_init(ma_device_type_playback);
        config.playback.format=ma_format_f32;config.playback.channels=1;config.sampleRate=48000;
        config.dataCallback=render;config.pUserData=this;
        if(ma_device_init(nullptr,&config,&device)!=MA_SUCCESS)return;
        ready=ma_device_start(&device)==MA_SUCCESS;
        if(!ready)ma_device_uninit(&device);
    }
    ~Impl(){if(ready)ma_device_uninit(&device);}
};
DoorAudio::DoorAudio():impl(std::make_unique<Impl>()){
    if(!impl->ready)std::fputs("Door audio output unavailable\n",stderr);
}
DoorAudio::~DoorAudio()=default;
void DoorAudio::volume(float gain) noexcept{impl->gain.store(gain,std::memory_order_relaxed);}
void DoorAudio::play() noexcept{impl->start.store(true,std::memory_order_relaxed);}
}
