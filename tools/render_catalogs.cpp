// Desktop-only layout verification. This compiles the real UI/model sources,
// uses the packaged fonts/artwork, and captures their SDL software output.
// It is not part of the Wii U app or its downloads/install path.
//
// Native build (SDL2, SDL2_image and SDL2_ttf development packages required):
// c++ -std=c++20 -O2 -Wall -Wextra -Werror -Iinclude -Isource (continued below)
//   tools/render_install_menu.cpp source/ui.cpp source/model.cpp (continued)
//   $(pkg-config --cflags --libs sdl2 SDL2_image SDL2_ttf) -o /tmp/render-install
// Run from a temporary directory with fs:/vol/content symlinked to the actual
// content directory, then pass the absolute screenshot output directory.

#include "ui.hpp"
#include "input.hpp"
#include "config.hpp"
#include "custom_maps.hpp"
#include <fstream>
#include <iterator>
#include <SDL2/SDL_image.h>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

namespace {
using namespace unbound;

GameInstall fixtureInstall(const GameSku* sku, Device updateDevice,
                           Device gameDevice, const std::string& language) {
    GameInstall install;
    install.sku = sku;
    install.consoleRegion = Region::USA;
    install.base = {gameDevice, {}, 0, true};
    install.update.device = updateDevice;
    install.update.present = true;
    install.update.titleVersion = requiredOfficialUpdateVersion(sku);
    install.update.root = updateDevice == Device::USB ? "storage_usb01:/" : "storage_mlc01:/";
    const std::string titleKey = installTargetKey(sku->updateTitleId, updateDevice);
    install.update.root += "usr/title/0005000e/" + titleKey.substr(titleKey.size() - 8);
    install.languageFolder = language;
    install.modVersion = "0.0.05P2.1";
    return install;
}

bool screenshot(const std::filesystem::path& path) {
    SDL_Window* window = SDL_GetWindowFromID(1);
    SDL_Renderer* renderer = window ? SDL_GetRenderer(window) : nullptr;
    int width = 0, height = 0;
    if (!renderer || SDL_GetRendererOutputSize(renderer, &width, &height) != 0) {
        std::cerr << "Cannot locate UI renderer: " << SDL_GetError() << '\n';
        return false;
    }
    SDL_Surface* surface = SDL_CreateRGBSurfaceWithFormat(0, width, height, 32,
                                                         SDL_PIXELFORMAT_RGBA32);
    if (!surface) {
        std::cerr << "Cannot allocate capture: " << SDL_GetError() << '\n';
        return false;
    }
    const bool ok = SDL_RenderReadPixels(renderer, nullptr, surface->format->format,
                                         surface->pixels, surface->pitch) == 0 &&
                    IMG_SavePNG(surface, path.string().c_str()) == 0;
    if (!ok) std::cerr << "Capture failed: " << SDL_GetError() << ' ' << IMG_GetError() << '\n';
    SDL_FreeSurface(surface);
    if (ok) std::cout << path.string() << '\n';
    return ok;
}
}

int main(int argc,char** argv){
 if(argc!=2&&argc!=4)return 2;
 const std::filesystem::path output=argv[1];std::filesystem::create_directories(output);
 SDL_setenv("SDL_VIDEODRIVER","dummy",1);SDL_setenv("SDL_AUDIODRIVER","dummy",1);SDL_SetHint(SDL_HINT_RENDER_DRIVER,"software");
 Ui ui;std::string error;if(!ui.initialize(error)){std::cerr<<error;return 1;}
 const auto capture=[&](std::string name){return screenshot(output/(name+".png"));};
 const auto tap=[&](int x,int y,TouchActionKind kind,int value){
   ui.touchAction({true,false,0,0});ui.touchAction({true,true,x,y});auto action=ui.touchAction({true,false,x,y});
   if(!action||action->kind!=kind||action->value!=value){std::cerr<<"Tap failed at "<<x<<","<<y<<" expected "<<int(kind)<<"/"<<value<<"\n";return false;}return true;
 };
 auto install=fixtureInstall(&SupportedSkus[0],Device::USB,Device::Disc,"spanish");install.modVersion="1.0.6";install.destinationReady=true;
 std::vector<MapPack> packs;
 const char* names[]={"Revolution","Uprising","Vengeance","Apocalypse"};
 const char* descriptions[]={"Die Rise, Nuketown Zombies / Downhill, Grind, Hydro, Mirage","Mob of the Dead / Magma, Encore, Vertigo, Studio","Buried / Cove, Detour, Rush, Uplink","Origins / Pod, Frost, Takeoff, Dig"};
 for(int i=0;i<4;++i){MapPack p;p.id="pack-"+std::to_string(i+1);p.name=std::string("Unbound DLC ")+std::to_string(i+1)+": "+names[i];p.description=descriptions[i];p.full.version="1.0.0";p.full.compressedBytes=(i+1)*400ULL*1024*1024;packs.push_back(p);}
 if(argc==4){std::ifstream file(argv[2]);const std::string feed((std::istreambuf_iterator<char>(file)),{});if(!parseMapPacks(feed,packs,error)||packs.size()!=4)return 20;}
 ui.setNavigation(0,false);
 Release latest{"UNIVERSAL",ReleaseKind::Full,"-","1.0.6","","",560543672};
 ui.home(install,&latest,"# Unbound DLC 4 is live!\n\nOrigins, Workshop maps, and the latest UNC changes are here.",1,"");
 if(!capture("home-manage-installation")||!tap(901,491,TouchActionKind::HomeAction,1)||!tap(1236,535,TouchActionKind::HomeAction,1)||!tap(1060,510,TouchActionKind::HomeAction,1))return 23;
 ui.setNavigation(1,false);
 ui.mapPacks(packs,{true,true,true,true},{"","","",""},0,install,"",false,560543672);
 if(!capture("map-pack-picker")||!tap(1050,620,TouchActionKind::MapPackRow,4)||!tap(800,500,TouchActionKind::MapPackRow,3)||!tap(400,620,TouchActionKind::MapPackRow,5))return 3;
 ui.mapPacks(packs,{false,true,true,false},{"1.0.0","","","1.0.0"},2,install,"",true);
 if(!capture("map-pack-reinstall"))return 4;
 auto many=packs;for(int i=4;i<32;++i){auto p=packs[0];p.id="pack-"+std::to_string(i+1);p.name="Community Pack "+std::to_string(i+1);many.push_back(p);}
 ui.mapPacks(many,std::vector<bool>(32,true),std::vector<std::string>(32),31,install,"");
 if(!capture("map-pack-page-8")||!tap(800,500,TouchActionKind::MapPackRow,31)||!tap(1140,295,TouchActionKind::MapPackPage,-1))return 5;
 config::activeGame=Game::Ghosts;ui.mapPacks({}, {}, {},0,install,"");if(!capture("map-pack-ghosts-empty"))return 6;config::activeGame=Game::BlackOpsII;
 std::vector<MapPack> maps;
 const char* mapNames[]={"Kino der Toten","Nacht der Untoten","Octagonal Ascension"};
 const char* mapDescriptions[]={"Return to the abandoned theater. A classic Zombies survival map, brought to Black Ops II on Wii U by the Unbound team.","Where it all began. Hold out against the undead in the original World at War Zombies map, now on Wii U.","The classic challenge map brought to BO2 by HD ERICK, and now to WiiU by the Unbound team"};
 for(int i=0;i<3;++i){auto m=packs[0];m.id="custom-"+std::to_string(i);m.name=mapNames[i];m.description=mapDescriptions[i];maps.push_back(m);}
 if(argc==4){std::ifstream file(argv[3]);const std::string feed((std::istreambuf_iterator<char>(file)),{});if(!parseWorkshopContent(feed,maps,error,false)||maps.size()!=3)return 21;}
 const auto named=[&](const std::string& name){for(std::size_t i=0;i<maps.size();++i)if(maps[i].name==name)return i;return maps.size();};
 const auto kino=named("Kino der Toten"),nacht=named("Nacht der Untoten"),octagonal=named("Octagonal Ascension");
 if(kino>=maps.size()||nacht>=maps.size()||octagonal>=maps.size())return 22;
 std::vector<std::string> mapVersions;for(const auto& map:maps)mapVersions.push_back(map.full.version);mapVersions[nacht].clear();
 ui.setWorkshopBrowse("",WorkshopFilter::All);ui.workshopContent(WorkshopTab::CustomMaps,maps,mapVersions,kino,0,"",true);
 if(!capture("workshop-custom-maps")||!tap(400,240,TouchActionKind::WorkshopTab,int(WorkshopTab::CustomMaps))||!tap(830,145,TouchActionKind::WorkshopSearch,0)||!tap(1150,145,TouchActionKind::WorkshopZip,0)||!tap(670,290,TouchActionKind::WorkshopFilter,2)||!tap(400,430,TouchActionKind::CustomMapRow,int(nacht))||!tap(1000,610,TouchActionKind::CustomMapAction,int(kino)))return 7;
 ui.setWorkshopBrowse("ascension",WorkshopFilter::Installed);ui.workshopContent(WorkshopTab::CustomMaps,maps,mapVersions,octagonal,0,"",true);
 if(!capture("workshop-search-filter")||!tap(400,350,TouchActionKind::CustomMapRow,int(octagonal)))return 8;
 ui.setWorkshopBrowse("none",WorkshopFilter::All);ui.workshopContent(WorkshopTab::CustomMaps,maps,{},0,0,"",true);if(!capture("workshop-no-matches"))return 9;
 ui.setWorkshopBrowse("",WorkshopFilter::All);ui.workshopContent(WorkshopTab::Mods,{}, {},0,0,"",true);if(!capture("workshop-mods"))return 10;
 std::vector<WorkshopPlugin> plugins;
 WorkshopPlugin star;star.key="STARPAD";star.name="StarPad";star.creator="Priception";star.description="StarPad brings achievements to the Wii U. Earn Bronze, Silver and Gold medals as you play, and complete every achievement in a game to earn its Star.";star.appBundle=true;plugins.push_back(star);
 auto mic=star;mic.key="GAMEPAD_MIC_REDIRECT";mic.name="GamePad Mic Redirect";mic.appBundle=false;mic.description="Use the GamePad microphone in supported games.";plugins.push_back(mic);
 auto mod=mic;mod.key="MODLOAD";mod.name="Mod Load Plugin";plugins.push_back(mod);
 std::vector<PluginInstallStatus> status(3);status[0].presence=PluginPresence::Managed;status[0].installedVersion="0.8.32";
 ui.pluginCatalog(plugins,status,{true,true,true},0,0,"",{true,true,true});
 if(!capture("workshop-apps-plugins")||!tap(1000,610,TouchActionKind::PluginRow,0)||!tap(1100,235,TouchActionKind::WorkshopTab,int(WorkshopTab::Plugins)))return 11;
 ui.setWorkshopBrowse("",WorkshopFilter::Installed);
 ui.pluginCatalog(plugins,status,{true,true,true},0,0,"",{true,true,true});
 if(!capture("workshop-installed-apps")||!tap(400,350,TouchActionKind::PluginRow,0)||!tap(500,290,TouchActionKind::WorkshopFilter,1))return 24;
 ui.setWorkshopBrowse("",WorkshopFilter::Installed);
 ui.workshopContent(WorkshopTab::CustomMaps,maps,mapVersions,kino,0,"",true);
 if(!capture("workshop-installed-maps"))return 25;
 config::activeGame=Game::Ghosts;
 ui.pluginCatalog(plugins,status,{true,true,true},0,0,"",{true,true,true});if(!capture("workshop-installed-ghosts"))return 26;
 config::activeGame=Game::BlackOpsII;
 ui.workshopSearch("OCTAGONAL",1,0);if(!capture("workshop-search-keyboard")||!tap(300,320,TouchActionKind::SearchKey,0))return 12;
 ui.localPackages("fs:/vol/external01",{},0,0,"",false);if(!capture("workshop-install-zip"))return 13;
 ui.shutdown();std::cout<<"Real SDL catalog renders and touch targets passed\n";return 0;
}
