#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <cstddef>
// Descriptors are immutable after publication. Epoch is the CURRENT SUBMISSION,
// not the frame: samplers/images may be retired between submissions of a frame.
template<class Info,class Layout,class Set,size_t MaxImages=64,size_t MaxSamplers=64,size_t Capacity=64>
class UfcTextureSetCacheP10 {
 static_assert(Capacity&&!(Capacity&(Capacity-1)));
 using View=decltype(Info{}.imageView);using ImageLayout=decltype(Info{}.imageLayout);using Sampler=decltype(Info{}.sampler);
 struct Image{View view{};ImageLayout layout{};};
 struct Entry{bool valid=false,vertex=false;Layout layout{};Set set{};uint32_t images=0,samplers=0;std::array<Image,MaxImages> image;std::array<Sampler,MaxSamplers> sampler;};
 std::array<Entry,Capacity> entries_{};bool epoch_valid_=false;uint64_t epoch_=0;
 static void Mix(size_t& h,size_t v){h^=v+size_t(0x9e3779b97f4a7c15ull)+(h<<6)+(h>>2);}
 static size_t Hash(bool vertex,Layout layout,uint32_t ni,uint32_t ns,const Info* images,const Info* samplers){
  size_t h=std::hash<Layout>{}(layout);Mix(h,vertex);Mix(h,ni);Mix(h,ns);
  for(uint32_t i=0;i<ni;++i){Mix(h,std::hash<View>{}(images[i].imageView));Mix(h,size_t(images[i].imageLayout));}
  for(uint32_t i=0;i<ns;++i)Mix(h,std::hash<Sampler>{}(samplers[i].sampler));
  return h&(Capacity-1);
 }
 void Advance(uint64_t epoch){if(!epoch_valid_||epoch_!=epoch){Reset();epoch_=epoch;epoch_valid_=true;}}
public:
 uint64_t lookups=0,hits=0,publications=0,collisions=0,fallbacks=0;
 void Reset(){for(auto& e:entries_)e.valid=false;epoch_valid_=false;}
 static bool Eligible(Layout l,uint32_t ni,uint32_t ns,const Info* images,const Info* samplers){return l!=Layout{}&&(ni||ns)&&ni<=MaxImages&&ns<=MaxSamplers&&(!ni||images)&&(!ns||samplers);}
 Set Find(uint64_t epoch,bool vertex,Layout layout,uint32_t ni,uint32_t ns,const Info* images,const Info* samplers){
  Advance(epoch);++lookups;
  if(!Eligible(layout,ni,ns,images,samplers)){++fallbacks;return Set{};}
  const auto& e=entries_[Hash(vertex,layout,ni,ns,images,samplers)];
  if(!e.valid||e.vertex!=vertex||e.layout!=layout||e.images!=ni||e.samplers!=ns)return Set{};
  for(uint32_t i=0;i<ni;++i)if(e.image[i].view!=images[i].imageView||e.image[i].layout!=images[i].imageLayout)return Set{};
  for(uint32_t i=0;i<ns;++i)if(e.sampler[i]!=samplers[i].sampler)return Set{};
  ++hits;return e.set;
 }
 void PublishWritten(uint64_t epoch,bool vertex,Layout layout,uint32_t ni,uint32_t ns,const Info* images,const Info* samplers,Set set){
  if(set==Set{}||!Eligible(layout,ni,ns,images,samplers))return;
  Advance(epoch);auto& e=entries_[Hash(vertex,layout,ni,ns,images,samplers)];collisions+=e.valid;
  e.valid=false;e.vertex=vertex;e.layout=layout;e.images=ni;e.samplers=ns;e.set=set;
  for(uint32_t i=0;i<ni;++i)e.image[i]={images[i].imageView,images[i].imageLayout};
  for(uint32_t i=0;i<ns;++i)e.sampler[i]=samplers[i].sampler;
  e.valid=true;++publications;
 }
};
