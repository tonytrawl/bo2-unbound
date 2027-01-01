#include "batch_selection.hpp"
#include "quick_update.hpp"
#include "package_layout.hpp"
#include <cassert>
#include <iostream>
#include <set>
using namespace unbound;
struct Ui{};
enum class WorkshopTab{CustomMaps,Mods};
enum class CoreRecoveryLoadStatus{Missing,Pending};
struct PluginRuntime{WorkshopPlugin plugin;PluginRelease release;PluginInstallStatus status;bool releaseReady=true;std::string feedStatus;};
struct Catalog{std::vector<MapPack> items;std::vector<std::string> versions;};
using MapJob=QuickMapUpdate;
Catalog mapsCatalog,modsCatalog;
CoreRecoveryLoadStatus recoveryStatus=CoreRecoveryLoadStatus::Missing;
bool downloadWasCancelled=false,blocked=false,acceptReview=true,cancelMap=false,failLanguage=false;
std::string sdCoreVersion="1.0.6",lastSessionError,failId,lastReviewNote;
std::vector<std::string> events;
unsigned reviews=0;
bool repairNeeded(){return blocked;}
void waitModal(Ui&,const std::string&,const std::string&,bool=false){}
void refreshPluginRuntime(Ui&,PluginRuntime&,int,bool){}
void loadWorkshopContent(Ui&,WorkshopTab){}
void refreshWorkshopContentVersions(const GameInstall&,WorkshopTab){}
Catalog& workshopContentCatalog(WorkshopTab tab){return tab==WorkshopTab::Mods?modsCatalog:mapsCatalog;}
bool reviewBatch(Ui&,const GameInstall&,const std::vector<QuickUpdateRow>&,const std::string&,const std::string& note){++reviews;lastReviewNote=note;return acceptReview;}
struct ContentPrefetchScope{ContentPrefetchScope(Ui&,const std::vector<const Release*>&,const std::vector<MapJob>&,bool){}};
bool installMapJobs(Ui&,const GameInstall&,const std::vector<MapJob>& jobs,std::string& error,bool){
 for(const auto& job:jobs){events.push_back(job.id);if(job.id==failId){if(cancelMap)downloadWasCancelled=true;else error="injected map failure";return false;}}return true;
}
bool syncLanguagePacks(Ui&,const GameInstall&,const std::set<std::string>&,std::string& error){events.push_back("languages");if(failId=="language-cancel"){downloadWasCancelled=true;return false;}if(failLanguage){error="language failure";return false;}return true;}
bool downloadAndInstallPlugin(Ui&,PluginRuntime& app,bool replace,std::string& error){events.push_back(app.plugin.key+(replace?":replace":""));if(app.plugin.key==failId){error="injected app failure";return false;}return true;}
#define HQ_BATCH_FLOW_TEST
#include "workshop_batch_flow.hpp"
int main(){
 Ui ui;GameInstall install;install.game=Game::BlackOpsII;install.sku=&SupportedSkus[0];install.modVersion="1.0.7";install.update={Device::USB,stockTitleRoot(Device::USB,install.sku->updateTitleId),128,true};
 for(const char* id:{"custom-first","custom-second"}){MapPack p;p.id=id;p.name=id;p.full.version="1.0.0";p.full.compressedBytes=100;mapsCatalog.items.push_back(p);mapsCatalog.versions.push_back("");}
 PluginRuntime app;app.plugin.key="STARPAD";app.plugin.name="StarPad";app.release.revision=2;app.release.version="0.8.33";app.release.compressedBytes=100;std::vector<PluginRuntime> apps{app};BatchSelection basket;
 const auto reset=[&](){events.clear();reviews=0;basket.clear();basket.toggle("custom-first");basket.toggle("custom-second");basket.toggle("plugin:STARPAD");failId.clear();cancelMap=false;failLanguage=false;downloadWasCancelled=false;acceptReview=true;blocked=false;apps[0]=app;};
 reset();assert(runWorkshopBatch(ui,install,apps,basket,true)&&basket.empty()&&reviews==1);assert((events==std::vector<std::string>{"custom-first","custom-second","languages","STARPAD"}));
 reset();basket.toggle("custom-missing");assert(!runWorkshopBatch(ui,install,apps,basket,true)&&events.empty()&&reviews==0&&basket.size()==4);
 reset();acceptReview=false;assert(!runWorkshopBatch(ui,install,apps,basket,true)&&events.empty()&&reviews==1&&basket.size()==3);
 reset();failId="custom-second";assert(!runWorkshopBatch(ui,install,apps,basket,true)&&!basket.contains("custom-first")&&basket.contains("custom-second")&&basket.contains("plugin:STARPAD"));assert((events==std::vector<std::string>{"custom-first","custom-second"}));
 reset();failId="custom-first";cancelMap=true;assert(!runWorkshopBatch(ui,install,apps,basket,true)&&events.size()==1&&basket.size()==3&&downloadWasCancelled);
 reset();failId="STARPAD";assert(!runWorkshopBatch(ui,install,apps,basket,true)&&basket.size()==1&&basket.contains("plugin:STARPAD"));assert(events[2]=="languages");
 reset();failId="language-cancel";assert(!runWorkshopBatch(ui,install,apps,basket,true)&&events.back()=="languages"&&basket.size()==1&&downloadWasCancelled);
 reset();failLanguage=true;assert(!runWorkshopBatch(ui,install,apps,basket,true)&&events.back()=="languages"&&basket.size()==1);
 reset();apps[0].status.presence=PluginPresence::Unmanaged;assert(runWorkshopBatch(ui,install,apps,basket,true)&&events.back()=="STARPAD:replace"&&lastReviewNote.find("backed up, replaced")!=std::string::npos);
 reset();apps[0].status.presence=PluginPresence::Damaged;apps[0].status.repairable=false;assert(!runWorkshopBatch(ui,install,apps,basket,true)&&reviews==0&&events.empty());
 reset();blocked=true;assert(!runWorkshopBatch(ui,install,apps,basket,true)&&events.empty());
 reset();install.modVersion="Not installed";basket.clear();basket.toggle("plugin:STARPAD");assert(runWorkshopBatch(ui,install,apps,basket,true)&&events==std::vector<std::string>{"STARPAD"});
 std::cout<<"Production Workshop batch flow: one confirmation, complete preflight, map/language/app order, cancellation, stop-on-first-failure, completed-item retention, manual replacement consent and repair gates passed\n";
}
