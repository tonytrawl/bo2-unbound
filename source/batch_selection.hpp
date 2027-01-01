#pragma once
#include <algorithm>
#include <cctype>
#include <string>
#include <vector>
#include <set>
namespace unbound {
// Stable identities survive filtering, sorting, category changes and refreshes.
// Insertion order is the explicit install order, including across SD folders.
class BatchSelection {
public:
 static constexpr std::size_t Limit=64;
 bool contains(const std::string& key) const{return std::find(keys_.begin(),keys_.end(),key)!=keys_.end();}
 bool toggle(const std::string& key){if(contains(key)){erase(key);return true;}if(key.empty()||keys_.size()>=Limit)return false;keys_.push_back(key);return true;}
 void erase(const std::string& key){keys_.erase(std::remove(keys_.begin(),keys_.end(),key),keys_.end());}
 void clear(){keys_.clear();}
 bool empty() const{return keys_.empty();}
 std::size_t size() const{return keys_.size();}
 const std::vector<std::string>& keys() const{return keys_;}
private:std::vector<std::string> keys_;
};
// A ZIP may patch a previous ZIP, but may never overwrite ANY queued source.
// File/directory conflicts cannot be resolved by install order and are rejected.
inline bool validBatchDestinations(const std::vector<std::string>& sources,const std::vector<std::string>& targets,std::string& error){
 const auto folded=[](std::string s){std::transform(s.begin(),s.end(),s.begin(),[](unsigned char c){return char(std::tolower(c));});return s;};
 std::set<std::string> all;for(const auto& p:targets)all.insert(folded(p));
 for(const auto& p:sources){const auto source=folded(p);for(const auto& target:all)if(target==source||target.rfind(source+"/",0)==0||source.rfind(target+"/",0)==0){error="A ZIP would replace one of the selected source ZIPs or its folder. Move the source ZIPs to another SD folder.";return false;}}
 for(const auto& p:all){
  for(std::size_t slash=p.find('/');slash!=std::string::npos;slash=p.find('/',slash+1))if(all.count(p.substr(0,slash))){error="Selected ZIPs use the same path as both a file and a folder. Install compatible packages instead.";return false;}
 }
 return true;
}
}
