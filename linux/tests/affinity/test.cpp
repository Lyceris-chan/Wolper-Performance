#include "windows.h"
#include <atomic>
#include <iostream>
#include <semaphore>
#include <thread>
#include "src/Features/Proton.h"
#include "src/Features/ProtonAffinity.h"
using namespace ProtonAffinity;
int main(int argc,char** argv){
    assert(argc==2);
    Proton::Configure(true);
    assert(Proton::Active());
    auto& l=Proton::Settings();
    if(std::string(argv[1])=="ignore"){
        assert(l.gameCpu==-1 && l.renderCpu==-1);Update(true);assert(CurrentStatus()==Status::Off);return 0;
    }
    const auto full=getMask(0);assert(full==0xffff);
    std::binary_semaphore run(0),done(0);
    std::atomic<bool> stop=false;
    std::thread render([&]{
        presenter=GetCurrentThreadId();
        done.release();
        for(;;){run.acquire();if(stop)break;OnPresent();done.release();}
    });
    done.acquire();
    auto pair=[&](){Update(true);assert(CurrentStatus()==Status::Waiting);run.release();done.acquire();Update(true);};
    auto off=[&](){Update(false);assert(CurrentStatus()==Status::Off && opened==closed && getMask(0)==full && getMask(presenter)==full);};
    if(std::string(argv[1])=="siblings"){
        pair();assert(CurrentStatus()==Status::Unavailable && !writes);off();
    }else{
        assert(l.gameCpu==2 && l.renderCpu==0);
        for(int i=0;i<20000;i++){Update(false);OnPresent();}
        assert(writes==0 && queries==0 && opened==0);
        pair();assert(CurrentStatus()==Status::Active);assert(getMask(0)==4 && getMask(presenter)==1);
        int q=queries; for(int i=0;i<20000;i++)Update(true);assert(writes==2 && queries==q && opened==2);
        off();assert(writes==4);
        rejectSecond=true;pair();assert(CurrentStatus()==Status::Unavailable && writes==6 && opened==closed);
        assert(getMask(0)==full && getMask(presenter)==full);
        for(int i=0;i<20000;i++)Update(true);
        assert(writes==6);off();rejectSecond=false;
        allowed=0xfffb;pair();assert(CurrentStatus()==Status::Unavailable && writes==6);off();allowed=0xffff;
        oneGroup=false;pair();assert(CurrentStatus()==Status::Unavailable && writes==6);off();oneGroup=true;
        badOwner=true;pair();assert(CurrentStatus()==Status::Unavailable && writes==6);off();badOwner=false;
        Update(true);OnPresent();Update(true);assert(CurrentStatus()==Status::Unavailable && writes==6);off();
        pair();assert(CurrentStatus()==Status::Active);
        assert(SetThreadAffinityMask(reinterpret_cast<HANDLE>(uintptr_t(currentID)),0x0003)==4);
        Update(false);assert(getMask(0)==3 && getMask(presenter)==full && opened==closed);
        SetThreadAffinityMask(reinterpret_cast<HANDLE>(uintptr_t(currentID)),full);
        pair();Proton::Configure(false);Update(true);off();
        std::cout<<"pass - active, 20k steady frames, off, partial failure, thread identity, permissions, external override, restoration, and opt-out\n";
    }
    stop=true;run.release();render.join();
}
