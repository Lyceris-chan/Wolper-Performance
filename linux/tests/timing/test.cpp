#include "windows.h"
#include "src/Game/GameContext.h"
#include "src/Features/DisplayRate.h"
#include "src/Features/FrameLimiter.h"
#include "src/Features/Proton.h"
#include <iostream>
namespace GpuSync {std::int64_t TakeFrameWaitTicks(){assert(false);return 0;}}
int main() {
    Proton::Configure(true);
    bool wine=Proton::Active();
    bool fallback=std::getenv("NO_TIMER");
    DisplayRate::Refresh(wine);assert(!DisplayRate::Hertz()&&displays==1);
    now+=9990000;hz=240;DisplayRate::Refresh(wine);assert(displays==1);
    now+=10000;DisplayRate::Refresh(wine);assert(displays==2&&DisplayRate::Hertz()==240);
    now+=10000000;DisplayRate::Refresh(wine);assert(displays==(wine?2:3));
    unsigned before=displays;hz=144;DisplayRate::Invalidate();DisplayRate::Refresh(wine);assert(displays==before+1 && DisplayRate::Hertz()==144);
    now+=100000000;hz=240;DisplayRate::Refresh(wine);assert(DisplayRate::Hertz()==240 && displays==before+2);
    before=displays;
    for(int i=1;i<=60000;i++){now+=10000;DisplayRate::Refresh(wine);}
    assert(displays-before==(wine?6:60));
    for(int i=0;i<20000;i++){FrameLimiter::Update(0,false,false,true);FrameLimiter::OnPresent();}
    assert(!probes&&!spins&&!waits&&!sleeps);
    GameContext::frame=1;
    for(int i=0;i<60;i++,GameContext::frame++){FrameLimiter::Update(60,false,false,false);FrameLimiter::OnPresent();}
    assert(!spins&&!waits&&!sleeps);
    auto start=now;
    for(int i=0;i<601;i++){
        FrameLimiter::Update(60,false,false,false);FrameLimiter::OnPresent();
        if(i<600)now+=22000;
    }
    assert(std::abs((now-start)-100000000LL)<=11000);
    assert(probes==(wine?0u:1u));
    assert(wine ? spins==0:spins>=594000);
    assert(fallback ? sleeps>=599 && !waits : waits>=599 && !sleeps);
    start=now;
    for(int i=0;i<5000;i++){FrameLimiter::Update(0,false,false,true);FrameLimiter::OnPresent();}
    assert(start==now && FrameLimiter::GameTimeMs()==0 && FrameLimiter::CurrentLowLatencyStatus()==FrameLimiter::LowLatencyStatus::Off);
    std::cout<<"pass - wine="<<wine<<" timer="<<!fallback<<" display lookups/min="<<displays-before<<" waits="<<waits+sleeps<<" spins="<<spins<<" sync probes="<<probes<<"\n";
}
