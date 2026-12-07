#pragma once
#include "map_packs.hpp"
#include <map>
#include <cctype>
#include <set>
#include <sstream>

namespace unbound {
struct LanguageListing {std::string folder,name,url;};
struct LanguageRequirement {std::string id,minimum,maximum;};
struct LanguagePackage {std::string id,name;Release release;std::vector<LanguageRequirement> requiresContent;};
using LanguageInventory=std::map<std::string,std::string>;
inline constexpr const char* LanguageRepoRaw="https://raw.githubusercontent.com/Unbound-Project/Unbound-LangPacks/";
inline bool languagePublisherUrl(const std::string& url,bool manifest=false){
    const bool raw=url.rfind(std::string(LanguageRepoRaw)+"main/",0)==0||url.rfind(std::string(LanguageRepoRaw)+"refs/heads/main/",0)==0;
    return raw||(!manifest&&url.rfind("https://github.com/Unbound-Project/Unbound-LangPacks/releases/download/",0)==0);
}
inline bool languageFolderKey(const std::string& s){return packId(s)&&s.size()<=16;}
inline bool languageVersion(const std::string& value){
    std::vector<std::string> errors;return parseReleases("UNIVERSAL|FULL|-|"+value+"|https://example.invalid/package.zip|"+std::string(64,'a')+"|1",&errors).size()==1&&errors.empty();
}
inline bool languageDependencyId(const std::string& id){
    return id=="core"||(packId(id)&&(id.rfind("pack-",0)==0||id.rfind("custom-",0)==0||id.rfind("mod-",0)==0));
}
inline bool parseLanguageCatalog(const std::string& text,std::vector<LanguageListing>& listings,std::string& error){
    listings.clear();error.clear();bool header=false,gameIdentity=false;std::set<std::string> seen;std::istringstream rows(text);std::string line;
    while(std::getline(rows,line)){
        if(line.rfind("\xef\xbb\xbf",0)==0)line.erase(0,3);
        line=trim(line);
        if(line=="# UNBOUND_LANGUAGE_CATALOG_V1")header=true;
        if(line.empty()||line[0]=='#')continue;
        const auto f=packFields(line);
        if(f.size()==2&&f[0]=="GAME"){
            if(gameIdentity||f[1]!=(config::ghostsMode()?"ghosts":"bo2")){error="Language catalog is for a different game.";listings.clear();return false;}
            gameIdentity=true;continue;
        }
        if(f.size()!=4||f[0]!="LANGUAGE"||!languageFolderKey(f[1])||f[2].empty()||f[2].size()>100||!languagePublisherUrl(f[3],true)||!seen.insert(f[1]).second||listings.size()>=32){listings.clear();error="Invalid or duplicate language catalog record.";return false;}
        listings.push_back({f[1],f[2],f[3]});
    }
    if(!header||!gameIdentity){listings.clear();error="Language catalog header or game identity is missing.";return false;}return true;
}
inline bool parseLanguagePackages(const std::string& text,const std::string& folder,std::vector<LanguagePackage>& packages,std::string& error){
    packages.clear();error.clear();bool header=false,identity=false,gameIdentity=false;std::map<std::string,LanguagePackage> all;std::set<std::string> defined;std::istringstream rows(text);std::string line;
    const auto fail=[&](){packages.clear();error="Invalid language package manifest for "+folder+".";return false;};
    while(std::getline(rows,line)){
        if(line.rfind("\xef\xbb\xbf",0)==0)line.erase(0,3);
        line=trim(line);
        if(line=="# UNBOUND_LANGUAGE_PACKAGES_V1")header=true;
        if(line.empty()||line[0]=='#')continue;
        const auto f=packFields(line);
        if(f.size()==2&&f[0]=="GAME"){
            if(gameIdentity||f[1]!=(config::ghostsMode()?"ghosts":"bo2"))return fail();
            gameIdentity=true;continue;
        }
        if(f.size()==2&&f[0]=="LANGUAGE"){if(identity||f[1]!=folder||!languageFolderKey(f[1]))return fail();identity=true;continue;}
        if(f.size()<2||!packId(f[1])||f[1].size()>36||(!all.count(f[1])&&all.size()>=256))return fail();
        if(f[0]=="PACKAGE"){
            if(f.size()!=7||f[2].empty()||f[2].size()>120||!languagePublisherUrl(f[4])||!defined.insert(f[1]).second)return fail();
            std::vector<std::string> errors;const auto parsed=parseReleases("UNIVERSAL|FULL|-|"+f[3]+"|"+f[4]+"|"+f[5]+"|"+f[6],&errors);
            if(!errors.empty()||parsed.size()!=1||parsed[0].compressedBytes>config::MaxArchiveBytes)return fail();
            auto& p=all[f[1]];p.id=f[1];p.name=f[2];p.release=parsed[0];
        }else if(f[0]=="REQUIRES"){
            if(f.size()!=5||!languageDependencyId(f[2])||(f[3]!="-"&&!languageVersion(f[3]))||(f[4]!="-"&&!languageVersion(f[4]))||(f[3]!="-"&&f[4]!="-"&&compareVersions(f[3],f[4])>0))return fail();
            auto& p=all[f[1]];if(p.requiresContent.size()>=8)return fail();
            for(const auto& r:p.requiresContent)if(r.id==f[2])return fail();
            p.requiresContent.push_back({f[2],f[3],f[4]});
        }else return fail();
    }
    if(!header||!identity||!gameIdentity)return fail();
    for(auto& [id,p]:all){if(!defined.count(id)||p.requiresContent.empty())return fail();std::sort(p.requiresContent.begin(),p.requiresContent.end(),[](const auto& a,const auto& b){return a.id<b.id;});packages.push_back(std::move(p));}
    return true;
}
inline bool languagePackageEligible(const LanguagePackage& package,const LanguageInventory& inventory){
    const auto core=inventory.find("core");if(core==inventory.end()||!languageVersion(core->second))return false;
    for(const auto& r:package.requiresContent){const auto i=inventory.find(r.id);if(i==inventory.end()||!languageVersion(i->second))return false;
        if(r.minimum!="-"&&compareVersions(i->second,r.minimum)<0)return false;
        if(r.maximum!="-"&&compareVersions(i->second,r.maximum)>0)return false;}
    return true;
}
inline std::string languageManagedId(const std::string& folder,const LanguagePackage& p){return "lang-"+folder+"-"+p.id;}
inline bool languageManagedId(const std::string& id){return id.rfind("lang-",0)==0&&packId(id);}
inline std::string languageAppliedStamp(const LanguagePackage& p,const GameInstall& install,const LanguageInventory& inventory){
    std::string text="LANGUAGE_APPLIED|"+p.id+"|"+p.release.version+"|"+p.release.sha256+"\n"+install.update.root+"|"+install.languageFolder+"|"+mapStorageTag(install.update.device)+"\n";
    for(const auto& r:p.requiresContent){const auto i=inventory.find(r.id);if(i!=inventory.end())text+=r.id+"|"+i->second+"\n";}return text;
}
inline bool languageNeedsApply(const LanguagePackage& p,const GameInstall& install,const LanguageInventory& inventory,const std::string& installed,const std::string& stamp,const std::set<std::string>& changed,std::string& error){
    error.clear();if(!languagePackageEligible(p,inventory))return false;
    if(!installed.empty()&&compareVersions(installed,p.release.version)>0)return false;
    const auto first=packFields(trim(stamp.substr(0,stamp.find('\n'))));
    if(first.size()==4&&first[0]=="LANGUAGE_APPLIED"&&first[1]==p.id&&first[2]==p.release.version&&first[3]!=p.release.sha256){error="Language publisher changed "+p.name+" without increasing its version.";return false;}
    for(const auto& requirement:p.requiresContent)if(changed.count(requirement.id))return true;
    return installed!=p.release.version||stamp!=languageAppliedStamp(p,install,inventory);
}
inline bool languagePayloadRelative(const std::string& name,const std::string& folder,std::string& relative){
    if(!mapPackRelativePath(name,folder,relative))return false;
    return relative==folder||relative.rfind(folder+"/",0)==0;
}
// A failed same-version repair must still reapply translations on the next run.
// Keep the original version/hash in the stamp so changed-hash reuse is rejected.
inline bool languageStampNeedsReapply(const std::string& stamp,const GameInstall& install,const std::string& contentId){
    std::istringstream rows(stamp);std::string line;
    if(!std::getline(rows,line)||packFields(trim(line)).size()!=4)return false;
    if(!std::getline(rows,line)||trim(line)!=install.update.root+"|"+install.languageFolder+"|"+mapStorageTag(install.update.device))return false;
    if(stamp.ends_with("REAPPLY\n"))return false;
    if(contentId=="core")return true;
    while(std::getline(rows,line)){const auto f=packFields(trim(line));if(f.size()==2&&f[0]==contentId)return true;}
    return false;
}
inline std::string languageStatePath(const GameInstall& install,const std::string& id,const std::string& suffix){
    return std::string(config::gameStateRoot())+"/languages/"+id+"-"+install.languageFolder+"-"+mapStorageTag(install.update.device)+suffix;
}
inline bool languageIntentMatches(const std::string& text,const GameInstall& install,const std::string& id,const std::string& version,const std::string& marker,const std::string& archiveSha){
    std::istringstream rows(text);std::string line;if(!std::getline(rows,line))return false;
    const auto h=packFields(trim(line));if(h.size()!=4||h[0]!="LANGUAGE_APPLIED"||!packId(h[1])||h[2]!=version||h[3].size()!=64||h[3]!=archiveSha)return false;
    LanguagePackage p;p.id=h[1];if(languageManagedId(install.languageFolder,p)!=id)return false;
    if(!std::all_of(h[3].begin(),h[3].end(),[](unsigned char c){return std::isxdigit(c);}))return false;
    if(!std::getline(rows,line)||trim(line)!=install.update.root+"|"+install.languageFolder+"|"+mapStorageTag(install.update.device))return false;
    unsigned count=0;std::set<std::string> seen;
    while(std::getline(rows,line)){
        const auto f=packFields(trim(line));if(f.size()!=2||!languageDependencyId(f[0])||!languageVersion(f[1])||!seen.insert(f[0]).second)return false;
        const auto actual=f[0]=="core"?coreMarkerVersion(marker):packVersion(marker,f[0],install.languageFolder,install.update.device);
        if(actual!=f[1])return false;
        ++count;
    }
    return count>0&&languageVersion(coreMarkerVersion(marker));
}

}
