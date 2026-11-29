#include "package_prefetch.hpp"
#include <cassert>
#include <iostream>
#include <limits>
#include <thread>
using namespace unbound;
static void until(const std::function<bool()>& ready){
    const auto deadline=SDL_GetTicks64()+3000;
    while(!ready()){assert(SDL_GetTicks64()<deadline);SDL_Delay(1);}
}
int main(){
    const auto item=[](char hash,const char* label){PrefetchItem p;p.release.sha256=std::string(64,hash);p.release.downloadUrl="https://downloads.test/"+std::string(label);p.label=label;p.path="cache/"+std::string(label);return p;};
    std::vector<PrefetchItem> items{item('a',"Core"),item('b',"DLC1"),item('c',"DLC2"),item('d',"DLC3")};
    assert(followingPackage(items,items[0].release)==&items[1]);
    assert(followingPackage(items,items[1].release)==&items[2]);
    assert(followingPackage(items,items[2].release)==&items[3]);
    assert(!followingPackage(items,items.back().release));
    auto duplicate=items;duplicate[1].release.sha256=duplicate[0].release.sha256;
    assert(!followingPackage(duplicate,duplicate[0].release));
    constexpr std::uint64_t reserve=32ULL*1024*1024;
    assert(prefetchSpaceAvailable(reserve+300,100,200));
    assert(!prefetchSpaceAvailable(reserve+299,100,200));
    assert(!prefetchSpaceAvailable(100,101,200));
    assert(!prefetchSpaceAvailable(std::numeric_limits<std::uint64_t>::max(),1,std::numeric_limits<std::uint64_t>::max()));
    assert(!prefetchSpaceAvailable(reserve+300,100,0));
    for(const auto failure:{fake_sdl::Failure::Mutex,fake_sdl::Failure::Thread}){
        PackagePrefetch worker;fake_sdl::nextFailure=failure;
        assert(!worker.start(items[1],[](const auto&,auto&,const auto&,auto&){assert(false);return false;}));
        assert(!worker.active()&&fake_sdl::noHandles());
    }
    std::atomic<bool> downloading{false},installing{false},overlapped{false},complete{false};
    const auto uiThread=std::this_thread::get_id();
    {
        PackagePrefetch worker;
        assert(worker.start(items[1],[&](const auto& next,DownloadControl& control,const auto& progress,std::string&){
            assert(std::this_thread::get_id()!=uiThread&&next.label=="DLC1"&&!control.hasInputPoll());
            downloading=true;
            until([&]{return installing.load();});overlapped=true;
            while(!complete.load()){progress("Downloading",std::string(2000,'x'),53);SDL_Delay(1);}
            return true;
        }));
        until([&]{return downloading.load();});installing=true;
        until([&]{return overlapped.load();});
        assert(!worker.start(items[2],[](const auto&,auto&,const auto&,auto&){assert(false);return true;}));
        until([&]{return worker.snapshot().percent==53;});
        auto snapshot=worker.snapshot();assert(snapshot.result==PrefetchResult::Running&&snapshot.detail.size()==512);
        complete=true;until([&]{return !worker.running();});
        assert(worker.snapshot().result==PrefetchResult::Ready&&worker.matches(items[1].release.sha256));
        assert(worker.finish()==PrefetchResult::Ready&&!worker.active());
        // Download failure is isolated; the successful current install stays successful.
        assert(worker.start(items[2],[](const auto&,auto&,const auto&,std::string& error){error="network unavailable";return false;}));
        until([&]{return !worker.running();});assert(worker.finish()==PrefetchResult::Failed);
    }
    assert(fake_sdl::noHandles());
    std::atomic<bool> entered{false},closed{false};
    {
        PackagePrefetch worker;
        assert(worker.start(items[3],[&](const auto&,DownloadControl& control,const auto&,auto&){
            entered=true;until([&]{return control.cancelRequested();});closed=true;control.markCancelled();return false;
        }));
        until([&]{return entered.load();});worker.cancel();
        assert(worker.finish()==PrefetchResult::Cancelled&&closed);
    }
    assert(fake_sdl::noHandles());entered=false;closed=false;
    {
        PackagePrefetch worker;
        assert(worker.start(items[1],[&](const auto&,DownloadControl& control,const auto&,auto&){
            entered=true;until([&]{return control.cancelRequested();});closed=true;control.markCancelled();return false;
        }));until([&]{return entered.load();});
    }
    assert(closed&&fake_sdl::noHandles());
    std::cout<<"Package lookahead: concurrent install/download, strict ordering, one-slot bound, storage reserves, progress snapshots, network failure, cancellation/join and SDL failure fallback passed\n";
}
