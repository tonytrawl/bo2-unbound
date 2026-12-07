#pragma once
#include "map_packs.hpp"
#include <algorithm>
#include <cctype>
#include <string>
#include <vector>
namespace unbound {
enum class WorkshopFilter { All, Installed, Updates };
inline std::string workshopFold(std::string s){
    std::transform(s.begin(),s.end(),s.begin(),[](unsigned char c){return char(std::tolower(c));});
    return s;
}
inline bool workshopMatches(const std::string& name,const std::string& detail,const std::string& query,bool installed,bool updates,WorkshopFilter filter){
    if(filter==WorkshopFilter::Installed&&!installed)return false;
    if(filter==WorkshopFilter::Updates&&!updates)return false;
    return query.empty()||workshopFold(name+" "+detail).find(workshopFold(query))!=std::string::npos;
}
template<class Match,class Name> std::vector<std::size_t> workshopIndices(std::size_t count,Match match,Name name){
    std::vector<std::size_t> result;
    for(std::size_t i=0;i<count;++i)if(match(i))result.push_back(i);
    std::stable_sort(result.begin(),result.end(),[&](auto a,auto b){return workshopFold(name(a))<workshopFold(name(b));});
    return result;
}
inline std::vector<std::size_t> workshopMaps(const std::vector<MapPack>& maps,const std::vector<std::string>& versions,const std::string& query,WorkshopFilter filter){
    return workshopIndices(maps.size(),[&](auto i){
        const auto version=i<versions.size()?versions[i]:std::string{};
        return workshopMatches(maps[i].name,maps[i].description,query,!version.empty(),!version.empty()&&compareVersions(version,maps[i].full.version)<0,filter);
    },[&](auto i){return maps[i].name;});
}
inline std::vector<std::size_t> workshopPlugins(const std::vector<WorkshopPlugin>& plugins,const std::vector<PluginInstallStatus>& statuses,const std::vector<bool>& checked,const std::vector<bool>& ready,const std::string& query,WorkshopFilter filter){
    return workshopIndices(plugins.size(),[&](auto i){
        const bool known=i<checked.size()&&checked[i]&&i<statuses.size();
        const bool installed=known&&(statuses[i].presence==PluginPresence::Managed||statuses[i].presence==PluginPresence::Unmanaged||
            (statuses[i].presence==PluginPresence::Damaged&&(statuses[i].installedRevision>0||statuses[i].repairable)));
        const bool updates=known&&i<ready.size()&&ready[i]&&statuses[i].updateAvailable;
        return workshopMatches(plugins[i].name,plugins[i].description+" "+plugins[i].creator,query,installed,updates,filter);
    },[&](auto i){return plugins[i].name;});
}
inline std::size_t workshopMove(const std::vector<std::size_t>& visible,std::size_t selected,int delta){
    if(visible.empty())return 0;
    auto i=std::find(visible.begin(),visible.end(),selected);
    if(i==visible.end())return visible.front();
    const auto n=std::clamp(int(i-visible.begin())+delta,0,int(visible.size())-1);
    return visible[std::size_t(n)];
}
inline std::pair<std::string,std::string> mapPackPreviewLines(std::string description){
    if(description.rfind("Adds ",0)==0)description.erase(0,5);
    const auto trimEnd=[](std::string text,const std::string& suffix){
        if(text.ends_with(suffix))text.resize(text.size()-suffix.size());
        return text;
    };
    const std::string mp=" for Multiplayer, plus ",zm=" for Zombies, plus ";
    const auto multiplayer=description.find(mp),zombies=description.find(zm);
    if(multiplayer!=std::string::npos)return {trimEnd(description.substr(multiplayer+mp.size()),"."),description.substr(0,multiplayer)};
    if(zombies!=std::string::npos)return {description.substr(0,zombies),trimEnd(description.substr(zombies+zm.size())," for Multiplayer.")};
    return {description,{}};
}
inline int mapGridFocus(int current,int count,int dx,int dy){
    if(!count)return 0;
    current=std::clamp(current,0,count);
    if(current==count)return dy<0?count-1:count;
    if(dy>0){const auto next=current+2;return next<count?next:count;}
    if(dy<0)return current>=2?current-2:current;
    if(dx<0&&current%2)return current-1;
    if(dx>0&&current%2==0&&current+1<count)return current+1;
    return current;
}
inline const std::vector<std::vector<std::string>>& workshopKeys(){
    static const std::vector<std::vector<std::string>> keys={
        {"1","2","3","4","5","6","7","8","9","0"},
        {"Q","W","E","R","T","Y","U","I","O","P"},
        {"A","S","D","F","G","H","J","K","L"},
        {"Z","X","C","V","B","N","M"},
        {"SPACE","DELETE","CLEAR","DONE"}};
    return keys;
}
}
