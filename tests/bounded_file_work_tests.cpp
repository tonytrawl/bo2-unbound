#include "bounded_file_work.hpp"
#include <cassert>
#include <iostream>
#include <array>
using namespace unbound;
int main(){
    std::array<std::atomic<unsigned>,64> visited{};std::atomic<unsigned> active{0},maximum{0};
    std::string error;unsigned used=0;const auto caller=std::this_thread::get_id();
    const auto work=[&](std::size_t i,unsigned slot,std::string&){
        assert(slot<2);assert(visited[i].fetch_add(1)==0);
        const unsigned running=++active;unsigned previous=maximum;
        while(previous<running&&!maximum.compare_exchange_weak(previous,running)){}
        SDL_Delay(3);--active;return true;
    };
    const auto pulse=[&](std::size_t completed,std::size_t total){assert(std::this_thread::get_id()==caller&&completed<=total);};
    assert(boundedFileWork(visited.size(),2,work,pulse,error,&used));
    assert(used==2&&maximum==2&&active==0);for(auto& count:visited)assert(count==1);
    for(auto failure:{fake_sdl::Failure::Thread}){
        for(auto& count:visited)count=0;
        fake_sdl::nextFailure=failure;
        assert(boundedFileWork(visited.size(),2,work,pulse,error,&used));
        assert(used==1);for(auto& count:visited)assert(count==1);assert(fake_sdl::noHandles());
    }
    std::atomic<unsigned> closed{0};
    const auto failing=[&](std::size_t i,unsigned,std::string& message){SDL_Delay(2);++closed;if(i==0){message="injected IO failure";return false;}return true;};
    assert(!boundedFileWork(64,2,failing,pulse,error));assert(error=="injected IO failure"&&closed<=64&&fake_sdl::noHandles());
    assert(boundedFileWork(0,2,work,pulse,error)&&fake_sdl::noHandles());
    std::cout<<"Bounded file workers: exactly-once work, real two-worker overlap, main-coordinator progress, sequential startup fallback, stop-on-failure and mandatory joins passed\n";
}
