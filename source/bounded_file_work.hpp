#pragma once
#include <SDL2/SDL.h>
#include <array>
#include <atomic>
#include <cstddef>
#include <functional>
#include <string>
#include <type_traits>

namespace unbound {
// Each slot owns its file/ZIP handles and buffers. Only this coordinator emits
// progress; joining every slot precedes any activation or rollback.
template<class Work,class Pulse>
bool boundedFileWork(std::size_t count,unsigned requested,Work&& work,Pulse&& pulse,
                     std::string& error,unsigned* usedWorkers=nullptr){
    using Job=std::remove_reference_t<Work>;
    struct Shared {
        Job& work;std::size_t count;
        std::atomic<std::size_t> next{0},completed{0};
        std::atomic<unsigned> finished{0};std::atomic<bool> failed{false};
        std::string error{};
        bool one(std::size_t index,unsigned slot){
            std::string message;
            if(!work(index,slot,message)){
                if(!failed.exchange(true))error=message;
                return false;
            }
            completed.fetch_add(1);return true;
        }
    } shared{work,count};
    struct Slot {
        Shared* shared=nullptr;unsigned id=0;
        static int run(void* opaque){
            auto& slot=*static_cast<Slot*>(opaque);auto& state=*slot.shared;
            while(!state.failed.load()){
                const auto index=state.next.fetch_add(1);
                if(index>=state.count)break;
                if(!state.one(index,slot.id))break;
            }
            state.finished.fetch_add(1,std::memory_order_release);return 0;
        }
    };
    std::array<Slot,2> slots{};std::array<SDL_Thread*,2> threads{};unsigned started=0;
    const unsigned maximum=count<2?1:(requested<2?1:2);
    for(unsigned i=0;i<maximum;++i){
        slots[i]={&shared,i};
        threads[i]=SDL_CreateThreadWithStackSize(Slot::run,"HQ file worker",256*1024,&slots[i]);
        if(!threads[i])break;
        ++started;
    }
    if(usedWorkers)*usedWorkers=started?started:1;
    if(!started){
        for(std::size_t i=0;i<count;++i){
            pulse(i,count);
            if(!shared.one(i,0))break;
        }
    }else{
        while(shared.finished.load(std::memory_order_acquire)<started){
            pulse(shared.completed.load(),count);SDL_Delay(25);
        }
        for(unsigned i=0;i<started;++i)SDL_WaitThread(threads[i],nullptr);
    }
    pulse(shared.completed.load(),count);
    if(shared.failed.load()){error=shared.error;return false;}
    return shared.completed.load()==count;
}
} // namespace unbound
