#include "ui.hpp"
#include "config.hpp"
#include "input.hpp"
#include <SDL2/SDL_image.h>
#include <filesystem>
#include <iostream>
using namespace unbound;
bool capture(const std::filesystem::path& p){auto* renderer=SDL_GetRenderer(SDL_GetWindowFromID(1));int w,h;SDL_GetRendererOutputSize(renderer,&w,&h);auto* s=SDL_CreateRGBSurfaceWithFormat(0,w,h,32,SDL_PIXELFORMAT_RGBA32);bool ok=SDL_RenderReadPixels(renderer,nullptr,s->format->format,s->pixels,s->pitch)==0&&IMG_SavePNG(s,p.string().c_str())==0;SDL_FreeSurface(s);return ok;}
bool tap(Ui& ui,int x,int y,TouchActionKind kind,int value){ui.touchAction({true,false,0,0});ui.touchAction({true,true,x,y});const auto a=ui.touchAction({true,false,x,y});return a&&a->kind==kind&&a->value==value;}
int main(int argc,char** argv){
 if(argc!=2)return 2;
 const std::filesystem::path out=argv[1];std::filesystem::create_directories(out);
 SDL_setenv("SDL_VIDEODRIVER","dummy",1);SDL_setenv("SDL_AUDIODRIVER","dummy",1);SDL_SetHint(SDL_HINT_RENDER_DRIVER,"software");Ui ui;std::string error;if(!ui.initialize(error)){std::cerr<<error;return 1;}
 GameInstall install;install.sku=&SupportedSkus[0];install.modVersion="1.0.7";install.update={Device::USB,stockTitleRoot(Device::USB,install.sku->updateTitleId),128,true};install.languageFolder="english";
 std::vector<MapPack> maps;const char* names[]={"Ascension","Der Riese","Kino der Toten","Nacht der Untoten","Octagonal Ascension","Shi No Numa","Verruckt"};const char* ids[]={"custom-ascension","custom-der-riese","custom-kino","custom-nacht","custom-octagonal","custom-shi","custom-verruckt"};
 for(int i=0;i<7;++i){MapPack m;m.id=ids[i];m.name=names[i];m.full.version="1.0.0";m.full.compressedBytes=(400+i)*1024ULL*1024;m.description=i==0?"Fight the undead at a Soviet cosmodrome. The countdown to the zombie apocalypse has begun.":"A classic Zombies survival map, brought to Black Ops II on Wii U by the Unbound team.";maps.push_back(m);}
 ui.setNavigation(2,false);ui.setWorkshopBatch({"custom-ascension","custom-der-riese","plugin:STARPAD"});ui.workshopContent(WorkshopTab::CustomMaps,maps,{"","","1.0.0"},0,0,"Selections stay checked when you change categories.",true);
 if(!capture(out/"workshop-batch.png")||!tap(ui,1000,610,TouchActionKind::BatchReview,0)||!tap(ui,280,350,TouchActionKind::CustomMapRow,0))return 3;
 WorkshopPlugin star;star.key="STARPAD";star.name="StarPad";star.creator="Priception";star.description="StarPad brings achievements to the Wii U. Earn Bronze, Silver and Gold medals as you play, and complete every achievement in a game to earn its Star.";star.appBundle=true;
 ui.pluginCatalog({star},{PluginInstallStatus{}},{true},0,0,"",{true});if(!capture(out/"workshop-apps-batch.png")||!tap(ui,1000,610,TouchActionKind::BatchReview,0)||!tap(ui,1000,530,TouchActionKind::WorkshopDetails,0))return 4;
 const std::string folder="fs:/vol/external01/unbound/packages";std::vector<SdPackageEntry> entries={{"..","fs:/vol/external01/unbound",true,0},{"BO2-Unbound-Core-v1.0.7.zip",folder+"/core.zip",false,560637174},{"Ascension-v1.0.0.zip",folder+"/ascension.zip",false,460174213},{"Der-Riese-v1.0.0.zip",folder+"/der-riese.zip",false,451807996}};
 ui.localPackages(folder,entries,2,0,"ZIPs run in the order you select them.",false,{folder+"/core.zip",folder+"/ascension.zip",folder+"/der-riese.zip"});if(!capture(out/"sd-zip-batch.png")||!tap(ui,1000,580,TouchActionKind::BatchReview,0)||!tap(ui,1200,630,TouchActionKind::BatchClear,0))return 5;
 std::vector<QuickUpdateRow> updates={{"Unbound Core","1.0.6","1.0.7","Core patch",9263000},{"Ascension","1.0.0","1.0.1","Custom map patch",3200000},{"StarPad","0.8.32","0.8.33","App / plugin update",8000000}};
 for(auto& row:updates){row.downloadSeconds=10;row.installSeconds=18;row.networkBytes=row.bytes;row.timingFromHistory=true;}
 ui.quickUpdate(install,updates,false);if(!capture(out/"startup-workshop-updates.png")||!tap(ui,1000,565,TouchActionKind::Button,int(button::A)))return 6;
 ui.batchReview(install,updates,"Review your selected items","One review. All selected items install in order; language files follow the game packages.");if(!capture(out/"batch-review.png")||!tap(ui,1000,565,TouchActionKind::Button,int(button::A)))return 7;
 ui.firstTimePreview(0);if(!capture(out/"first-time-checks-proposal.png"))return 8;
 ui.firstTimePreview(2);if(!capture(out/"first-time-review-proposal.png"))return 9;
 ui.shutdown();std::cout<<"Real UI renders and batch checkbox/review/details/clear touch targets passed\n";
}
