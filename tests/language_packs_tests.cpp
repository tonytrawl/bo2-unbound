#include "language_packs.hpp"
#include "workshop_browse.hpp"
#include <cassert>
#include <iostream>
using namespace unbound;
int main(){
    const std::string hash(64,'a');std::string error;
    const auto raw=std::string(LanguageRepoRaw)+"main/";
    std::vector<LanguageListing> languages;
    assert(parseLanguageCatalog("# UNBOUND_LANGUAGE_CATALOG_V1\nGAME|bo2\n",languages,error)&&languages.empty());
    const auto catalog="# UNBOUND_LANGUAGE_CATALOG_V1\nGAME|bo2\nLANGUAGE|spanish|Spanish|"+raw+"bo2/spanish/manifest.txt\n";
    assert(parseLanguageCatalog(catalog,languages,error)&&languages.size()==1);
    assert(!parseLanguageCatalog("LANGUAGE|spanish|Spanish|"+raw+"bo2/spanish/manifest.txt",languages,error));
    assert(!parseLanguageCatalog(catalog+catalog,languages,error)&&languages.empty());
    assert(!languagePublisherUrl("https://raw.githubusercontent.com/Unbound-Project/Unbound-LangPacks.evil/main/a"));
    assert(!languagePublisherUrl("https://github.com/Other/Unbound-LangPacks/releases/download/1/a.zip"));
    const std::string header="# UNBOUND_LANGUAGE_PACKAGES_V1\nGAME|bo2\nLANGUAGE|spanish\n";
    const auto record=[&](std::string id,std::string version="1.0.0",std::string bytes="50"){
        return "PACKAGE|"+id+"|Spanish "+id+"|"+version+"|"+raw+"bo2/spanish/"+id+".zip|"+hash+"|"+bytes+"\n";
    };
    const auto requirement=[](std::string id,std::string dependency="pack-3",std::string min="1.0.0",std::string max="-"){
        return "REQUIRES|"+id+"|"+dependency+"|"+min+"|"+max+"\n";
    };
    std::vector<LanguagePackage> packages;
    assert(parseLanguagePackages(header+record("buried")+requirement("buried"),"spanish",packages,error));
    auto package=packages.front();
    LanguageInventory inventory{{"core","1.0.6"}};
    assert(!languagePackageEligible(package,inventory));
    inventory["pack-2"]="1.0.1";assert(!languagePackageEligible(package,inventory));
    inventory["pack-3"]="1.0.0";assert(languagePackageEligible(package,inventory));
    inventory["pack-3"]="0.9.0";assert(!languagePackageEligible(package,inventory));
    inventory["pack-3"]="1.0.1";
    package.requiresContent.push_back({"core","1.0.6","1.0.6"});assert(languagePackageEligible(package,inventory));
    inventory["core"]="1.0.7";assert(!languagePackageEligible(package,inventory));inventory["core"]="1.0.6";
    for(auto device:{Device::USB,Device::MLC})for(const auto& language:{"spanish","french"}){
        GameInstall install;install.sku=&SupportedSkus[0];install.update={device,std::string(device==Device::USB?"storage_usb01:/":"storage_mlc01:/")+"usr/title/0005000e/1010cf00",128,true};install.destinationReady=true;install.languageFolder=language;
        const auto id=languageManagedId(language,package);const auto stamp=languageAppliedStamp(package,install,inventory);
        auto marker=markerWithPack("1.0.6\n","pack-3","1.0.1",language,device);
        assert(languageIntentMatches(stamp,install,id,"1.0.0",marker,hash));
        assert(!languageIntentMatches(stamp,install,id,"1.0.0",marker,std::string(64,'b')));
        assert(!languageIntentMatches(stamp,install,id,"1.0.1",marker,hash));
        assert(!languageIntentMatches(stamp,install,id,"1.0.0",markerWithCore(marker,"1.0.7"),hash));
        assert(!languageIntentMatches(stamp,install,id,"1.0.0",markerWithPack(marker,"pack-3","1.0.2",language,device),hash));
        assert(languageNeedsApply(package,install,inventory,"","",{},error));
        assert(!languageNeedsApply(package,install,inventory,"1.0.0",stamp,{},error));
        assert(languageNeedsApply(package,install,inventory,"1.0.0",stamp,{"pack-3"},error));
        assert(!languageNeedsApply(package,install,inventory,"1.0.0",stamp,{"pack-2"},error));
        assert(!languageNeedsApply(package,install,inventory,"1.1.0",stamp,{},error));
        assert(languageStampNeedsReapply(stamp,install,"core"));
        assert(languageStampNeedsReapply(stamp,install,"pack-3"));
        assert(!languageStampNeedsReapply(stamp,install,"pack-2"));
        assert(!languageStampNeedsReapply(stamp+"REAPPLY\n",install,"pack-3"));
        assert(languageNeedsApply(package,install,inventory,"1.0.0",stamp+"REAPPLY\n",{},error));
        auto changedHash=package;changedHash.release.sha256=std::string(64,'b');
        assert(!languageNeedsApply(changedHash,install,inventory,"1.0.0",stamp+"REAPPLY\n",{},error)&&!error.empty());
        auto other=install;other.languageFolder="italian";
        assert(!languageIntentMatches(stamp,other,id,"1.0.0",marker,hash));
        assert(!languageStampNeedsReapply(stamp,other,"core"));
        other=install;other.update.root+="-other";assert(!languageIntentMatches(stamp,other,id,"1.0.0",marker,hash));
        std::string relative;
        assert(languagePayloadRelative("update/content/@language/zone.ff",language,relative)&&relative==std::string(language)+"/zone.ff");
        assert(languagePayloadRelative("update/content/"+std::string(language)+"/voice.ff",language,relative));
        for(const auto& bad:{"update/code/game.rpl","sd/content/spanish/zone.ff","update/content/mods/zone.ff","update/content/italian/zone.ff","update/content/@language/../zone.ff","update/content/@language/update.txt","update/content/global.ff"})
            assert(!languagePayloadRelative(bad,language,relative));
    }
    for(const auto& invalid:{header+record("x"),header+record("x")+requirement("x")+requirement("x"),header+record("x","wrong")+requirement("x"),header+record("x","1.0.0","0")+requirement("x"),header+record("x","1.0.0",std::to_string(config::MaxArchiveBytes+1))+requirement("x"),header+record("x")+requirement("x","pack-3","2.0.0","1.0.0"),header+requirement("x")})
        assert(!parseLanguagePackages(invalid,"spanish",packages,error)&&packages.empty());
    assert(!parseLanguagePackages(header+record("x")+requirement("x"),"french",packages,error));
    std::string many=header;
    for(int i=0;i<256;++i){const auto id="map-"+std::to_string(i);many+=record(id)+requirement(id);}
    assert(parseLanguagePackages(many,"spanish",packages,error)&&packages.size()==256);
    assert(!parseLanguagePackages(many+record("extra")+requirement("extra"),"spanish",packages,error));
    // Filtered and sorted row indices must still address the original catalog.
    MapPack z;z.name="Zulu";z.description="Moon";z.full.version="1.0.0";
    MapPack a=z;a.name="Alpha";MapPack b=z;b.name="Bravo";
    const std::vector<MapPack> maps{z,a,b};
    assert((workshopMaps(maps,{"","1.0.0","0.9.0"},"",WorkshopFilter::All)==std::vector<std::size_t>{1,2,0}));
    assert((workshopMaps(maps,{"","1.0.0","0.9.0"},"",WorkshopFilter::Updates)==std::vector<std::size_t>{2}));
    assert((workshopMaps(maps,{"","1.0.0","0.9.0"},"MOON",WorkshopFilter::Installed)==std::vector<std::size_t>{1,2}));
    assert(workshopMaps(maps,{},"absent",WorkshopFilter::All).empty());
    assert(workshopMove({1,2,0},1,1)==2&&workshopMove({2},0,0)==2);
    assert((mapPackPreviewLines("Adds Buried for Zombies, plus Cove, Detour, Rush, and Uplink for Multiplayer.")==std::pair<std::string,std::string>{"Buried","Cove, Detour, Rush, and Uplink"}));
    assert((mapPackPreviewLines("Adds Downhill for Multiplayer, plus Die Rise.")==std::pair<std::string,std::string>{"Die Rise","Downhill"}));
    std::vector<WorkshopPlugin> plugins(5);for(std::size_t i=0;i<plugins.size();++i)plugins[i].name="Plugin "+std::to_string(i);
    std::vector<PluginInstallStatus> statuses(5);
    statuses[0].presence=PluginPresence::Managed;statuses[0].updateAvailable=true;
    statuses[1].presence=PluginPresence::Unmanaged;
    statuses[2].presence=PluginPresence::Damaged;statuses[2].installedRevision=2;statuses[2].repairable=true;
    statuses[3].presence=PluginPresence::Damaged; // Unreadable state does not prove an installation.
    const std::vector<bool> known(5,true),ready(5,true);
    assert((workshopPlugins(plugins,statuses,known,ready,"",WorkshopFilter::Installed)==std::vector<std::size_t>{0,1,2}));
    assert((workshopPlugins(plugins,statuses,known,ready,"",WorkshopFilter::Updates)==std::vector<std::size_t>{0}));
    assert((workshopPlugins(plugins,statuses,known,ready,"Plugin 1",WorkshopFilter::Installed)==std::vector<std::size_t>{1}));
    assert(workshopPlugins(plugins,statuses,std::vector<bool>(5,false),ready,"",WorkshopFilter::Installed).empty());
    assert(mapGridFocus(0,4,1,0)==1&&mapGridFocus(1,4,0,1)==3&&mapGridFocus(3,4,0,1)==4&&mapGridFocus(4,4,0,-1)==3);
    assert(mapGridFocus(0,0,0,1)==0&&mapGridFocus(0,1,0,1)==1&&mapGridFocus(1,1,0,-1)==0);
    assert(mapGridFocus(30,32,1,0)==31&&mapGridFocus(30,32,0,1)==32);
    std::cout<<"Language schemas, content gating, new-package planning, replay stamps, target/ZIP restrictions and Workshop navigation passed\n";
}
