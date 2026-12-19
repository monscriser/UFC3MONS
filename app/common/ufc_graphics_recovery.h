#pragma once

#include "ufc_library.h"
#include "ufc_resolution.h"

namespace ufc {
// Persist only graphical settings for the backend that actually initialized.
struct GraphicsRecovery {
 int failures=0;
 bool has_last_good=false, fullscreen=true, fsr1=false;
 int output=0, native_internal=1, present_mode=0;

 static fs::path File(const fs::path& game,bool native) {
  return Storage(game)/"config"/(native?"graphics-native.ini":"graphics-xenos.ini");
 }
 static GraphicsRecovery Load(const fs::path& file) {
  const auto values=ReadIni(file);
  auto number=[&](const char* key,int fallback,int maximum){
   const auto value=values.find(key);
   if(value==values.end()) return fallback;
   try{return std::clamp(std::stoi(value->second),0,maximum);}catch(...){return fallback;}
  };
  GraphicsRecovery state;
  state.failures=number("failed_startups",0,1000);
  state.has_last_good=number("has_last_good",0,1)==1;
  state.fullscreen=number("fullscreen",1,1)==1;
  state.fsr1=number("fsr1",0,1)==1;
  state.output=number("output",0,3);
  state.native_internal=number("native_internal",1,NativeInternalCount-1);
  state.present_mode=number("present_mode",0,2);
  return state;
 }
 void Save(const fs::path& file)const{
  std::ostringstream data;
  data<<"failed_startups="<<failures<<"\nhas_last_good="<<has_last_good<<"\nfullscreen="<<fullscreen
      <<"\nfsr1="<<fsr1<<"\noutput="<<output<<"\nnative_internal="<<native_internal
      <<"\npresent_mode="<<present_mode<<'\n';
  AtomicText(file,data.str());
 }
 void Restore(Settings& settings,bool native)const{
  if(native){
   settings.native_fullscreen=fullscreen;
   settings.native_internal=native_internal;
   settings.native_fsr1=fsr1;
   settings.native_present_mode=present_mode;
  }else{
   settings.fullscreen=fullscreen;
   settings.output=output;
   settings.fsr1=fsr1;
   settings.present_mode=present_mode;
  }
 }
 static void SafeMode(Settings& settings){
  settings.native_fullscreen=settings.exclusive_fullscreen=false;
  settings.native_internal=1;
  settings.native_fsr1=false;
  settings.native_present_mode=1;
  settings.antialiasing=settings.upscaling=settings.frame_generation=settings.shadows=0;
 }
 static void RecordFailure(const fs::path& recovery) {
  auto saved=Load(recovery);
  saved.failures=std::min(saved.failures+1,1000);
  saved.Save(recovery);
 }
 static bool OfferOnDirectPlay(const fs::path& game,const Settings& settings) {
  return !game.empty()&&Load(File(game,true)).failures>0;
 }
};

struct GraphicsLaunch {
 fs::path recovery, marker;
 GraphicsRecovery requested;
 void Finish(int code, bool cancelled)const{
  if(marker.empty())return;
  const bool ready=Trim(ReadText(marker))=="native";
  std::error_code error;
  fs::remove(marker,error);
  if(cancelled||recovery.empty())return;
  if(ready&&code==0)requested.Save(recovery);
  else GraphicsRecovery::RecordFailure(recovery);
 }
};

}  // namespace ufc
