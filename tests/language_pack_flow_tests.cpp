// Execute the production automatic planner with in-memory network/state and
// an installer seam. Actual ZIP routing/commit behavior is tested separately.
#include "language_packs.hpp"
#include "quick_update.hpp"
#include <cassert>
#include <functional>
#include <iostream>
using namespace unbound;
namespace {
using MapJob=QuickMapUpdate;
std::map<std::string,std::string> files,remote;std::vector<MapJob> executed;
bool blocked=false,failInstall=false,downloadWasCancelled=false;std::string lastSessionError;
struct Ui {void loading(const std::string&,const std::string&,int){}};
bool repairNeeded(){return blocked;}
void appendWarning(std::string& notice,const std::string& value){if(!notice.empty())notice+='\n';notice+=value;}
bool readTextFile(const std::string& path,std::string& text,std::size_t maximum){auto i=files.find(path);if(i==files.end()||i->second.size()>maximum)return false;text=i->second;return true;}
bool writeTextFileAtomic(const std::string& path,const std::string& text,std::string&){files[path]=text;return true;}
bool readInstallState(const std::string& path,std::string& text,std::string&){text=files[path];return true;}
bool downloadText(const std::string& url,std::string& text,std::string& error){auto i=remote.find(url);if(i==remote.end()){error="Offline";return false;}text=i->second;return true;}
#include "language_installed_version.inc"
bool installMapJobs(Ui&,const GameInstall& install,const std::vector<MapJob>& jobs,std::string& error,bool automatic){
    assert(automatic);executed=jobs;
    if(failInstall){error="Fixture install interrupted";blocked=true;return false;}
    auto& marker=files[install.update.root+"/"+config::VersionRelativePath];
    for(const auto& job:jobs){
        files[languageStatePath(install,job.id,".applied.txt")]=files[languageStatePath(install,job.id,".intent.txt")];
        files[mapReceiptPath(std::string(config::gameStateRoot())+"/maps",job.id,install.languageFolder,install.update.device)]=job.release.version+"\n"+install.update.root+"\n";
        marker=markerWithPack(marker,job.id,job.release.version,install.languageFolder,install.update.device);
    }
    return true;
}
#include "language_pack_flow.hpp"
}
int main(){
    assert(changedContentIds({},true)==std::set<std::string>{"core"});
    Ui ui;GameInstall install;install.sku=&SupportedSkus[0];install.destinationReady=true;install.languageFolder="spanish";
    install.update={Device::USB,"storage_usb01:/usr/title/0005000e/1010cf00",128,true};install.modVersion="1.0.6";
    const auto markerPath=install.update.root+"/"+config::VersionRelativePath;files[markerPath]="1.0.6\n";
    const auto raw=std::string(LanguageRepoRaw)+"main/";const std::string url=raw+"bo2/spanish/manifest.txt",hash(64,'a');
    const std::string header="# UNBOUND_LANGUAGE_PACKAGES_V1\nGAME|bo2\nLANGUAGE|spanish\n";
    const auto package=[&](const std::string& id,const std::string& dependency){return "PACKAGE|"+id+"|"+id+"|1.0.0|"+raw+"bo2/spanish/"+id+".zip|"+hash+"|20\nREQUIRES|"+id+"|"+dependency+"|1.0.0|-\n";};
    remote[config::gameLanguageCatalogUrl()]="# UNBOUND_LANGUAGE_CATALOG_V1\nGAME|bo2\nLANGUAGE|spanish|Spanish|"+url+"\n";
    remote[url]=header+package("buried","pack-3")+package("kino","custom-kino-der-toten");
    const auto installContent=[&](const std::string& id){
        files[markerPath]=markerWithPack(files[markerPath],id,"1.0.0",install.languageFolder,install.update.device);
        files[mapReceiptPath(std::string(config::gameStateRoot())+"/maps",id,install.languageFolder,install.update.device)]="1.0.0\n"+install.update.root+"\n";
    };
    std::string notice;
    assert(syncLanguagePacks(ui,install,{},notice)&&executed.empty()); // Neither map owned.
    installContent("pack-3");
    assert(syncLanguagePacks(ui,install,{},notice)&&executed.size()==1&&executed[0].id=="lang-spanish-buried");
    executed.clear();assert(syncLanguagePacks(ui,install,{},notice)&&executed.empty());
    installContent("custom-kino-der-toten");
    assert(syncLanguagePacks(ui,install,{},notice)&&executed.size()==1&&executed[0].id=="lang-spanish-kino");
    remote[url]+=package("new-map","pack-3");executed.clear();
    assert(syncLanguagePacks(ui,install,{},notice)&&executed.size()==1&&executed[0].id=="lang-spanish-new-map");
    executed.clear();assert(syncLanguagePacks(ui,install,{"pack-2"},notice)&&executed.empty());
    assert(syncLanguagePacks(ui,install,{"pack-3"},notice)&&executed.size()==2); // Only matching maps.
    // Losing a receipt, moving to NAND, and selecting French cannot claim Spanish installs.
    auto other=install;other.languageFolder="french";executed.clear();assert(syncLanguagePacks(ui,other,{},notice)&&executed.empty());
    other=install;other.update.device=Device::MLC;other.update.root="storage_mlc01:/usr/title/0005000e/1010cf00";
    files[other.update.root+"/"+config::VersionRelativePath]="1.0.6\n";
    assert(syncLanguagePacks(ui,other,{},notice)&&executed.empty());
    remote[url]+=package("later","pack-3");failInstall=true;executed.clear();
    assert(!syncLanguagePacks(ui,install,{},notice)&&executed.size()==1&&blocked);
    assert(files[languageStatePath(install,"lang-spanish-later",".applied.txt")].empty());
    executed.clear();assert(syncLanguagePacks(ui,install,{},notice)&&executed.empty()); // Repair blocks a new stage.
    blocked=false;failInstall=false;assert(syncLanguagePacks(ui,install,{},notice)&&executed.size()==1);
    remote.clear();executed.clear();assert(syncLanguagePacks(ui,install,{},notice)&&executed.empty()); // Valid saved feed.
    config::activeGame=Game::Ghosts;executed.clear();assert(syncLanguagePacks(ui,install,{},notice)&&executed.empty());
    std::cout<<"Production language planner: owned-content gating, newly added maps, no repeat downloads, offline cache, game/target separation and interrupted-stage recovery passed\n";
}
