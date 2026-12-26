#include <chrono>
#include <atomic>
#include <algorithm>
#include <iostream>
#include <vector>
#include <thread>
#include <semaphore>
#include <cstdint>
#include <map>
#include <sched.h>
#include <cerrno>
#include <numeric>
#include <cassert>
#include <cmath>

using Clock=std::chrono::steady_clock;
using namespace std::chrono_literals;
unsigned long long sink;
int movesGame=0,movesRender=0;
void pin(int cpu) {
    if (cpu < 0) return;
    cpu_set_t allowed, desired; CPU_ZERO(&allowed);CPU_ZERO(&desired);CPU_SET(cpu, &desired);
    assert(sched_getaffinity(0,sizeof(allowed),&allowed)==0 && CPU_ISSET(cpu,&allowed));
    assert(sched_setaffinity(0,sizeof(desired),&desired)==0);
    assert(sched_getcpu()==cpu);
}
uint64_t work(uint64_t x,int n) {
    for(int i=0;i<n;++i) {
        x ^= x << 13; x ^= x >> 7; x ^= x << 17;
        x = x*1664525u+1013904223u;
    }
    return x;
}
int main(int argc, char **args) {
    assert(argc==4);
    int game=std::atoi(args[1]),render=std::atoi(args[2]),n=std::atoi(args[3]);
    assert(n>20);
    std::binary_semaphore begin{0},done{0};
    uint64_t data=23, output=0;
    std::vector<double> latency,wake;
    auto after = Clock::now();
    std::thread present([&]{
        pin(render);
        int last=sched_getcpu();
        for(int i=-100;i<n;i++) {
            begin.acquire();
            int here=sched_getcpu();
            if(i>=0) movesRender+=last!=here;
            last=here;
            output=work(data,65000); done.release();
        }
    });
    pin(game);
    int last=sched_getcpu();
    auto start=Clock::now();
    for(int i=-100;i<n;i++) {
        const auto due=start+std::chrono::nanoseconds((i+100)*1000000000LL/237);
        std::this_thread::sleep_until(due);
        auto now=Clock::now();
        int here=sched_getcpu();
        if(i>=0) movesGame+=last!=here;
        last=here;
        data=work(output+17,100000);
        begin.release();done.acquire();
        after=Clock::now();
        if(i>=0) {
            latency.push_back(std::chrono::duration<double,std::micro>(after-now).count());
            wake.push_back(std::chrono::duration<double,std::micro>(now-due).count());
        }
    }
    present.join();
    std::sort(latency.begin(),latency.end());std::sort(wake.begin(),wake.end());
    std::cout<<game<<","<<render<<","<<n<<","<<latency[n/2]<<","<<latency[n*99/100]<<","<<latency[n*999/1000]<<","<<wake[n*99/100]<<","<<movesGame<<","<<movesRender<<","<<output<<"\n";
}
