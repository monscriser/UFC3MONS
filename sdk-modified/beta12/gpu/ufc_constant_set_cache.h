#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <limits>

// Bounded frame-local cache of descriptors ALREADY written to the driver.
// Hash chooses a slot; explicit equality, never the hash, authorizes reuse.
template<size_t N,class Info,class Set,size_t Capacity=32>
struct UfcConstantSetCache {
 static_assert(Capacity && !(Capacity&(Capacity-1)));
 using Key=std::array<Info,N>;
 struct Entry{Key key{};Set set{};bool valid=false;};
 std::array<Entry,Capacity> entries{};
 uint64_t frame=std::numeric_limits<uint64_t>::max(),lookups=0,hits=0,publishes=0,collisions=0;
 static bool Equal(const Key& a,const Key& b){
  for(size_t i=0;i<N;++i)if(a[i].buffer!=b[i].buffer||a[i].offset!=b[i].offset||a[i].range!=b[i].range)return false;
  return true;
 }
 static size_t Slot(const Key& key){
  size_t h=0x9e3779b9;
  for(const auto& i:key){
   for(size_t v:{std::hash<decltype(i.buffer)>{}(i.buffer),std::hash<decltype(i.offset)>{}(i.offset),std::hash<decltype(i.range)>{}(i.range)})
    h^=v+size_t(0x9e3779b97f4a7c15ULL)+(h<<6)+(h>>2);
  }
  return h&(Capacity-1);
 }
 void Reset(){for(auto& e:entries)e.valid=false;frame=std::numeric_limits<uint64_t>::max();}
 void Advance(uint64_t f){if(frame!=f){Reset();frame=f;}}
 const Entry* Find(uint64_t f,const Key& key){
  Advance(f);++lookups;const auto& e=entries[Slot(key)];
  if(e.valid&&Equal(e.key,key)){++hits;return &e;}return nullptr;
 }
 Set Lookup(uint64_t f,const Key& key){const auto* e=Find(f,key);return e?e->set:Set{};}
 void Publish(uint64_t f,const Key& key,Set set){
  if(set==Set{})return;Advance(f);auto& e=entries[Slot(key)];
  collisions+=e.valid&&!Equal(e.key,key);e.key=key;e.set=set;e.valid=true;++publishes;
 }
};
