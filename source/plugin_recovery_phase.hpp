#pragma once
#include <cstddef>
#include <string>
namespace unbound {
inline bool validPluginPhase(const std::string& phase){
    return phase=="STAGING"||phase=="PRESERVING"||phase=="ACTIVATING";
}
inline bool pluginOriginalUntouched(const std::string& phase,bool targetExists,
                                    std::size_t index,bool anyRenamed,std::size_t highestRenamed){
    if(!targetExists)return false;
    if(phase=="STAGING"||phase=="PRESERVING")return true;
    if(phase=="ACTIVATING")return false;
    return !anyRenamed||index>highestRenamed; // Legacy r68 and earlier journals.
}
}
