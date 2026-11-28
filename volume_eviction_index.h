#pragma once
#include <array>
#include <cstdint>
#include <cstddef>
#include <set>
#include <utility>

// Exact ordering of MapWorld's original linear eviction search:
// lowest last-use stamp, then lexicographically smallest tile key.
namespace lab {
class VolumeEvictionIndex {
public:
 using Key=std::array<int,3>;
 using Entry=std::pair<uint64_t,Key>;
 void clear(){entries.clear();}
 void remember(Key key,uint64_t used){entries.emplace(used,key);}
 void forget(Key key,uint64_t used){entries.erase({used,key});}
 void touch(Key key,uint64_t oldUsed,uint64_t newUsed){
  auto node=entries.extract({oldUsed,key});
  if(node.empty())entries.emplace(newUsed,key);
  else {node.value().first=newUsed;entries.insert(std::move(node));}
 }
 bool oldest(Key& key)const{
  if(entries.empty())return false;
  key=entries.begin()->second;return true;
 }
 std::size_t size()const{return entries.size();}
private:
 std::set<Entry> entries;
};
}
