#pragma once
namespace ufc_gym_patch {
inline bool Decode(const unsigned char* data,size_t size,std::string& result,size_t expected){
 result.clear();result.reserve(expected);size_t pos=0;
 auto extend=[&](size_t& n){unsigned char x;do{if(pos>=size)return false;x=data[pos++];if(n>expected||x>expected-n)return false;n+=x;}while(x==255);return true;};
 while(pos<size){
  const unsigned token=data[pos++];size_t literal=token>>4;
  if(literal==15&&!extend(literal))return false;
  if(literal>size-pos||result.size()>expected||literal>expected-result.size())return false;
  result.append(reinterpret_cast<const char*>(data+pos),literal);pos+=literal;
  if(pos==size)return result.size()==expected;
  if(size-pos<2)return false;
  const size_t distance=size_t(data[pos])|(size_t(data[pos+1])<<8);pos+=2;
  if(!distance||distance>result.size())return false;
  size_t match=(token&15)+4;
  if((token&15)==15&&!extend(match))return false;
  if(result.size()>expected||match>expected-result.size())return false;
  for(size_t i=0;i<match;++i)result.push_back(result[result.size()-distance]);
 }
 return result.size()==expected;
}
inline constexpr char SourceSha12[]="2d9580ae49ec99511f9f4e282bc3256b6d90438ab3f727754e94f11786d17c49";
inline bool Apply(std::string& bytes,bool positive=false){
 const bool r12=(bytes.size()==669632);
 if(!r12&&bytes.size()!=627464)return false;
 const unsigned char first=SourcePrefix[0]^(positive?1:0);
 if(static_cast<unsigned char>(bytes[0])!=first)return false;
 if(!r12){
  if(std::memcmp(bytes.data()+1,SourcePrefix+1,sizeof(SourcePrefix)-1))return false;
  if(std::memcmp(bytes.data()+77472,SourceDirectory,sizeof(SourceDirectory)))return false;
 }else{
  // Reborn 1.2 EXH_stgref.pac: same inner layout except 5 text-style tags and +42144 byte shift in .tex after btn36000/genbtn_r.
  if(std::memcmp(bytes.data()+1,SourcePrefix+1,68))return false;
  struct Tag{size_t off;const char* val;size_t len;};
  constexpr Tag tags[]={{52587,":S01",4},{56468,"S03:F02",7},{59555,":S01",4},{63476,"S03:F02",7},{72935,":S01",4}};
  for(const auto& t:tags)std::memcpy(bytes.data()+t.off,t.val,t.len);
 }
 std::string literals;if(!Decode(Compressed,sizeof(Compressed),literals,LiteralBytes))return false;
 std::string result;result.reserve(TargetBytes);
 for(const auto& op:Operations){
  const auto& input=op.literal?literals:bytes;
  const size_t offset=(!op.literal&&r12&&op.offset>=291264)?(op.offset+42144):op.offset;
  if(offset>input.size()||op.length>input.size()-offset||result.size()>TargetBytes||op.length>TargetBytes-result.size())return false;
  result.append(input.data()+offset,op.length);
 }
 if(result.size()!=TargetBytes)return false;
 bytes=std::move(result);return true;
}
}
