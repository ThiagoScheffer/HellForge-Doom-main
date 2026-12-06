#pragma once
#include "../../solid_spatial_revision.h"
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
namespace doom_solid_ray {
template<size_t N> class EnvironmentCache {
 static_assert(N>0,"nonempty cache");
 using Key=std::array<uint32_t,6>;
 struct Entry {Key key{};uint64_t generation=0;float fraction=1;bool valid=false;};
 std::array<Entry,N> entries{};
public:
 template<class Query,class Validate> float querySpatial(uint64_t generation,const std::array<float,6>& input,Query trace,Validate validate,bool& hit,lab::DependencyStatus& status){
  status=lab::DependencyStatus::Current;
  hit=false;
  Key key{};uint64_t hash=14695981039346656037ULL;
  for(size_t i=0;i<input.size();++i){
   if(!std::isfinite(input[i]))return trace();
   static_assert(sizeof(float)==sizeof(uint32_t),"32-bit float required");
   std::memcpy(&key[i],&input[i],sizeof(float));hash=(hash^key[i])*1099511628211ULL;
  }
  // Grid-aligned floats share low mantissa bits. Mix high bits into the
  // index before reducing to the power-of-two table size.
  hash^=hash>>33;hash*=0xff51afd7ed558ccdULL;
  hash^=hash>>33;hash*=0xc4ceb9fe1a85ec53ULL;hash^=hash>>33;
  auto& e=entries[hash%N];
  if(e.valid&&e.key==key){
   status=validate(e.generation);
   if(lab::dependencyValid(status)){e.generation=generation;hit=true;return e.fraction;}
  }
  float result=trace();if(std::isfinite(result))e={key,generation,result,true};return result;
 }
 template<class Query> float query(uint64_t generation,const std::array<float,6>& input,Query trace,bool& hit){
  lab::DependencyStatus status;
  return querySpatial(generation,input,trace,[&](uint64_t old){return old==generation?lab::DependencyStatus::Current:lab::DependencyStatus::GlobalInvalid;},hit,status);
 }
};
}
