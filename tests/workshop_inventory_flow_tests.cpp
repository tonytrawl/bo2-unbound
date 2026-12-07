// Exercise the production Workshop-opening flow. Local presence is provided by
// a seam; production filesystem/receipt presence tests run with plugin tests.
#include "config.hpp"
#include "model.hpp"
#include "workshop_bundle.hpp"
#include "workshop_browse.hpp"
#include <cassert>
#include <functional>
#include <iostream>
#include <map>
using namespace unbound;
namespace {
using ProgressCallback=std::function<void(const std::string&,const std::string&,int)>;
struct Ui {void loading(const std::string&,const std::string&,int){}};
std::vector<WorkshopPlugin> catalog;
std::map<std::string,std::string> files;
unsigned presenceCalls=0,networkCalls=0;
std::string lowerKey(std::string value){for(auto& c:value)c=char(std::tolower(static_cast<unsigned char>(c)));return value;}
void appendWarning(std::string& text,const std::string& value){text+=value;}
bool readTextFile(const std::string& path,std::string& text,std::size_t maximum){const auto i=files.find(path);if(i==files.end()||i->second.size()>maximum)return false;text=i->second;return true;}
bool loadWorkshopCatalog(Ui&,std::vector<WorkshopPlugin>& plugins,std::string&,bool){plugins=catalog;return true;}
bool inspectWorkshopPluginPresence(const WorkshopPlugin& plugin,PluginInstallStatus& status,std::string&){
    ++presenceCalls;status={};
    if(plugin.key=="MANAGED"){status.presence=PluginPresence::Managed;status.installedVersion="1.0.2";status.installedRevision=2;}
    else if(plugin.key=="MANUAL")status.presence=PluginPresence::Unmanaged;
    return true;
}
bool fetchTrustedPluginRelease(const WorkshopPlugin&,PluginRelease&,std::string&,std::string&,const std::string* =nullptr){++networkCalls;return false;}
template<class Work> bool runBackgroundOperation(const char*,const ProgressCallback& progress,Work work){return work(progress);}
#include "workshop_inventory_flow_impl.inc"
}
int main(){
    Ui ui;std::string warning;
    WorkshopPlugin managed;managed.key="MANAGED";managed.name="Managed app";managed.releaseFeedUrl=config::ReleasesUrl;
    managed.managedPaths={"wiiu/environments/aroma/plugins/Test.wps"};
    auto manual=managed;manual.key="MANUAL";manual.name="Manual plugin";
    auto absent=managed;absent.key="ABSENT";absent.name="Absent plugin";catalog={managed,manual,absent};
    PluginRelease cached;cached.pluginKey=managed.key;cached.revision=3;cached.version="1.0.3";cached.downloadUrl="https://example.test/plugin.zip";
    cached.sha256=std::string(64,'a');cached.compressedBytes=10;cached.files={{managed.managedPaths[0],std::string(64,'b'),3}};
    files[std::string(config::PluginCacheRoot)+"/managed-release.txt"]=serializePluginRelease(cached);
    auto older=cached;older.revision=1;older.version="1.0.1";const auto shared=serializePluginRelease(older);
    std::vector<PluginRuntime> runtimes;
    assert(openWorkshop(ui,runtimes,warning,false,&shared));
    assert(runtimes.size()==3&&presenceCalls==3&&networkCalls==0);
    std::vector<PluginInstallStatus> statuses;std::vector<bool> checked,ready;
    for(const auto& item:runtimes){assert(item.checked);statuses.push_back(item.status);checked.push_back(item.checked);ready.push_back(item.releaseReady);}
    assert(runtimes[0].release.revision==3&&runtimes[0].status.updateAvailable);
    assert((workshopPlugins(catalog,statuses,checked,ready,"",WorkshopFilter::Installed)==std::vector<std::size_t>{0,1}));
    assert((workshopPlugins(catalog,statuses,checked,ready,"",WorkshopFilter::Updates)==std::vector<std::size_t>{0}));
    assert(openWorkshop(ui,runtimes,warning,true,&shared)&&presenceCalls==6&&networkCalls==3);
    std::cout<<"Production Workshop overview: all installed states populated before opening an item, offline startup, manual installs, cached-update comparison and explicit refresh passed\n";
}
