#include "batch_selection.hpp"
#include "quick_update.hpp"
#include "package_layout.hpp"
#include "plugin_policy.hpp"
#include <cassert>
#include <iostream>
using namespace unbound;
int main(){
 BatchSelection b;assert(b.toggle("custom-kino"));assert(b.toggle("plugin:STARPAD"));assert(b.toggle("mod-example"));
 assert(b.contains("custom-kino")&&b.keys()[1]=="plugin:STARPAD");
 assert(b.toggle("custom-kino")&&!b.contains("custom-kino"));assert(b.toggle("custom-kino")&&b.keys().back()=="custom-kino");
 b.erase("plugin:STARPAD");assert(b.size()==2&&b.contains("mod-example")); // Failure leaves unfinished selections only.
 b.clear();for(unsigned i=0;i<64;++i)assert(b.toggle(std::to_string(i)));assert(!b.toggle("overflow")&&b.size()==64);
 std::string error;
 assert(validBatchDestinations({"fs:/vol/external01/packages/core.zip","fs:/vol/external01/packages/patch.zip"},{"storage_usb01:/content/menu.lua","storage_usb01:/content/menu.lua"},error));
 assert(!validBatchDestinations({"FS:/vol/external01/unbound/content/source.zip"},{"fs:/vol/external01/unbound/content/source.zip"},error));
 assert(!validBatchDestinations({}, {"sd:/mods/file","sd:/mods/file/child"},error));
 assert(!validBatchDestinations({"fs:/sd/source.zip"},{"fs:/sd/source.zip/child"},error));
 assert(!validBatchDestinations({"fs:/sd/mods/source.zip"},{"fs:/sd/mods"},error));
 QuickUpdatePlan p;WorkshopPlugin app;app.key="STARPAD";app.name="StarPad";PluginRelease r;r.revision=12;r.version="0.8.33";r.compressedBytes=2048;r.sha256=std::string(64,'a');r.downloadUrl="https://example.test/starpad.zip";
 PluginInstallStatus state;state.presence=PluginPresence::Managed;state.installedRevision=11;state.installedVersion="0.8.32";
 assert(!appendQuickPluginUpdate(p,app,r,state,false)&&p.empty());assert(appendQuickPluginUpdate(p,app,r,state,true)&&p.rows.size()==1&&!p.hasGameContent());assert(!appendQuickPluginUpdate(p,app,r,state,true));
 assert(sameQuickUpdatePlan(p,p));auto changed=p;changed.plugins[0].release.sha256=std::string(64,'b');assert(!sameQuickUpdatePlan(p,changed));
 for(auto presence:{PluginPresence::NotInstalled,PluginPresence::Unmanaged,PluginPresence::Damaged}){QuickUpdatePlan absent;state.presence=presence;assert(!appendQuickPluginUpdate(absent,app,r,state,true)&&absent.empty());}
 assert(!shouldCheckPluginUpdateAtStartup(app,false));
 GameInstall install;install.sku=&SupportedSkus[0];install.game=Game::BlackOpsII;install.modVersion="1.0.7";install.update={Device::USB,stockTitleRoot(Device::USB,install.sku->updateTitleId),128,true};
 auto releases=parseReleases("UNIVERSAL|FULL|-|1.0.7|https://example.test/core.zip|"+std::string(64,'a')+"|10\n");
 MapPack map;map.id="custom-ascension";map.name="Ascension";map.full.version="1.0.1";map.full.compressedBytes=400;
 auto plan=quickUpdatePlan(releases,install,{{&map,"1.0.0"}},"1.0.6");assert(plan.core.empty()&&plan.maps.size()==1&&plan.rows.size()==1);
 assert(quickUpdatePlan(releases,install,{{&map,""}},"1.0.6").empty());
 std::cout<<"Batch selection: stable cross-category identity, explicit ZIP order, source protection, conflicting target rejection, installed-only Workshop update planning, and plugin opt-out passed\n";
}
