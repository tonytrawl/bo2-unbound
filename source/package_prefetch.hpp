#pragma once
#include "model.hpp"
#include "download_control.hpp"
#include <SDL2/SDL.h>
#include <atomic>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace unbound {
struct PrefetchItem { Release release; std::string label,path; bool checkLocal=true; };
inline const PrefetchItem* followingPackage(const std::vector<PrefetchItem>& items,const Release& current) {
    for(std::size_t i=0;i+1<items.size();++i)
        if(items[i].release.sha256==current.sha256 && items[i].release.downloadUrl==current.downloadUrl)
            return items[i+1].release.sha256==current.sha256 ? nullptr : &items[i+1];
    return nullptr;
}
inline bool prefetchSpaceAvailable(std::uint64_t free,std::uint64_t expanded,std::uint64_t next) {
    constexpr std::uint64_t reserve=32ULL*1024*1024;
    return next>0 && expanded<=free && next<=free-expanded && reserve<=free-expanded-next;
}
enum class PrefetchResult { Idle, Running, Ready, Failed, Cancelled };
struct PrefetchSnapshot { std::string label,detail;int percent=-1;PrefetchResult result=PrefetchResult::Idle; };
class PackagePrefetch {
public:
    using Progress=std::function<void(const std::string&,const std::string&,int)>;
    using Work=std::function<bool(const PrefetchItem&,DownloadControl&,const Progress&,std::string&)>;
    PackagePrefetch()=default;
    PackagePrefetch(const PackagePrefetch&)=delete;
    PackagePrefetch& operator=(const PackagePrefetch&)=delete;
    ~PackagePrefetch(){cancel();finish();}
    bool start(const PrefetchItem& item,Work work) {
        if(state_)return false;
        state_=std::make_unique<State>();state_->item=item;state_->work=std::move(work);
        state_->mutex=SDL_CreateMutex();
        if(!state_->mutex){state_.reset();return false;}
        thread_=SDL_CreateThreadWithStackSize(State::run,"HQ next package",256*1024,state_.get());
        if(!thread_){SDL_DestroyMutex(state_->mutex);state_.reset();return false;}
        return true;
    }
    bool matches(const std::string& hash)const{return state_&&state_->item.release.sha256==hash;}
    bool active()const{return bool(state_);}
    bool running()const{return state_&&!state_->done.load(std::memory_order_acquire);}
    void cancel(){if(state_)state_->control.requestCancel();}
    PrefetchSnapshot snapshot()const {
        if(!state_)return {};
        PrefetchSnapshot result;result.label=state_->item.label;
        SDL_LockMutex(state_->mutex);result.detail=state_->detail;result.percent=state_->percent;SDL_UnlockMutex(state_->mutex);
        result.result=running()?PrefetchResult::Running:state_->result;
        return result;
    }
    PrefetchResult finish() {
        if(!state_)return PrefetchResult::Idle;
        SDL_WaitThread(thread_,nullptr);thread_=nullptr;
        const auto result=state_->result;
        SDL_DestroyMutex(state_->mutex);state_.reset();return result;
    }
private:
    struct State {
        PrefetchItem item;Work work;DownloadControl control;
        SDL_mutex* mutex=nullptr;std::atomic<bool> done{false};
        std::string detail;int percent=-1;PrefetchResult result=PrefetchResult::Running;
        static int run(void* opaque) {
            auto& state=*static_cast<State*>(opaque);
            const Progress progress=[&](const std::string&,const std::string& detail,int percent){
                if(SDL_TryLockMutex(state.mutex)==0){state.detail=detail.substr(0,512);state.percent=percent;SDL_UnlockMutex(state.mutex);}
            };
            std::string error;
            const bool ok=state.work(state.item,state.control,progress,error);
            state.result=ok?PrefetchResult::Ready:state.control.cancelled()?PrefetchResult::Cancelled:PrefetchResult::Failed;
            state.done.store(true,std::memory_order_release);return 0;
        }
    };
    std::unique_ptr<State> state_;SDL_Thread* thread_=nullptr;
};
} // namespace unbound
