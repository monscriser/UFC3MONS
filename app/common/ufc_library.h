#pragma once
#ifndef _WIN32
#include "ufc_save_editor.h"
#endif
#include "session_recorder.h"
#include "ufc_build_identity.h"
#include <filesystem>
#include <fstream>
#include <sstream>
#include <map>
#include <string>
#include <vector>
#include <array>
#include <iomanip>
#include <cstdlib>
#include <stdexcept>
#include <charconv>
#include <cmath>
#include <limits>
#include <locale>
#include <string_view>
#include "ufc_text_encoding.h"
#include "ufc_settings_io.h"
#ifdef _WIN32
#include <bcrypt.h>
#endif
namespace ufc {
namespace fs=std::filesystem;
inline constexpr const char* Version="UFC3MONS";
inline constexpr const char* OriginalSHA="39fb34cb7c42526469e85e2a1068a34eeddcb82abcd85e0937fc35b8b363d8e8";
inline constexpr const char* GuestSHA="1af0740ac854705aac209405129af6917efb03276330376b93350cfb220782e1";
inline constexpr const char* Reborn12SHA="6a8cdf67d72a81a1c8ff5548bf58e47841a8ec8a2f993187cbb6a3cfaeef22d4";
inline bool IsRebornHash(std::string_view hash){return hash==GuestSHA||hash==Reborn12SHA;}
inline std::string U8(const fs::path& path){auto s=path.u8string();return {reinterpret_cast<const char*>(s.data()),s.size()};}
inline fs::path Path(const std::string& s){return fs::u8path(s);}
inline std::string Trim(std::string s){auto a=s.find_first_not_of(" \t\r\n");if(a==std::string::npos)return {};return s.substr(a,s.find_last_not_of(" \t\r\n")-a+1);}
inline std::string DecodeText(std::string s){
 if(s.size()>=2&&uint8_t(s[0])==255&&uint8_t(s[1])==254)return DecodeUtf16LE(s);
 if(s.starts_with("\xef\xbb\xbf"))s.erase(0,3);return s;}
inline std::string ReadText(const fs::path& p){std::ifstream in(p,std::ios::binary);return DecodeText(std::string((std::istreambuf_iterator<char>(in)),{}));}
inline std::map<std::string,std::string> ReadIni(const fs::path& p){std::map<std::string,std::string> values;std::istringstream text(ReadText(p));std::string line;while(std::getline(text,line)){auto pos=line.find('=');if(pos!=std::string::npos)values[Trim(line.substr(0,pos))]=Trim(line.substr(pos+1));}return values;}
inline bool ManagedByRecompLauncher(){
 const auto* value=std::getenv("RECOMPLAUNCHER");
 return value&&std::string_view(value)=="1";
}
#ifdef _WIN32
inline fs::path EnvPath(const wchar_t* name){if(const auto* v=_wgetenv(name);v&&*v)return fs::path(v);return {};}
#else
inline fs::path EnvPath(const char* name){if(const auto* v=std::getenv(name);v&&*v)return Path(v);return {};}
#endif
inline fs::path RecompLauncherData(){
 if(!ManagedByRecompLauncher())return {};
#ifdef _WIN32
 const auto path=EnvPath(L"RECOMPLAUNCHER_DATA");
#else
 const auto path=EnvPath("RECOMPLAUNCHER_DATA");
#endif
 if(!path.is_absolute())throw std::runtime_error("RecompLauncher: RECOMPLAUNCHER_DATA must be an absolute path.");
 return fs::weakly_canonical(path);
}
inline fs::path& InstallRootStorage(){static fs::path root;return root;}
inline void SetInstallRoot(const fs::path& root){
 std::error_code e;
#ifndef _WIN32
 if(const auto appimage=EnvPath("APPIMAGE");!appimage.empty()){
  InstallRootStorage()=fs::weakly_canonical(appimage,e).parent_path();
  return;
 }
#endif
 if(!root.empty())InstallRootStorage()=fs::weakly_canonical(root,e);
}
inline fs::path InstallRoot(){return InstallRootStorage();}
inline bool PortableMode(){
 if(ManagedByRecompLauncher())return false;
 const auto root=InstallRoot();if(root.empty())return false;
 std::error_code e;
 return fs::is_regular_file(root/"portable.txt",e)||fs::is_directory(root/"portable",e);
}
inline std::string StorePortablePath(const fs::path& target,const fs::path& base,bool prefer_relative=false){
 if(target.empty())return {};
 std::error_code e;
 const auto canon_target=fs::weakly_canonical(target,e);
 const auto& t=e?target:canon_target;
 if(!base.empty()){
  std::error_code be;
  const auto canon_base=fs::weakly_canonical(base,be);
  const auto& b=be?base:canon_base;
  if(t.root_name()==b.root_name()&&t.root_directory()==b.root_directory()){
   const auto rel=t.lexically_relative(b);
   if(!rel.empty()){
    int ups=0;
    for(const auto& part:rel){if(part=="..")++ups;else break;}
    const bool inside=(ups==0);
    const bool portable_ok=PortableMode()&&ups<=3;
    const bool nearby_ok=prefer_relative&&ups<=2;
    if(inside||portable_ok||nearby_ok){
     auto s=U8(rel);std::replace(s.begin(),s.end(),'\\','/');return s;
    }
   }
  }
 }
 return U8(t);
}
inline fs::path ResolveStoredPath(const std::string& raw,const fs::path& base){
 const auto trimmed=Trim(raw);
 if(trimmed.empty())return {};
 const auto p=Path(trimmed);
 if(p.is_relative()&&!base.empty()){
  std::error_code e;
  auto resolved=fs::weakly_canonical(base/p,e);
  return e?(base/p).lexically_normal():resolved;
 }
 return p;
}
inline fs::path RegistryDirectory(){
 if(auto portable=RecompLauncherData();!portable.empty())return portable;
#ifdef _WIN32
 if(auto p=EnvPath(L"UFC3_SETTINGS_ROOT");!p.empty())return p;
 if(PortableMode())return InstallRoot()/"portable";
 if(auto p=EnvPath(L"LOCALAPPDATA");!p.empty())return p/"UFC3MONS-P11-Camisas";
#else
 if(auto p=EnvPath("UFC3_SETTINGS_ROOT");!p.empty())return p;
 if(PortableMode())return InstallRoot()/"portable";
 if(auto p=EnvPath("XDG_CONFIG_HOME");!p.empty())return p/"ufc3mons-p11-camisas";
 if(auto p=EnvPath("HOME");!p.empty())return p/".config/ufc3mons-p11-camisas";
#endif
 throw std::runtime_error("Pasta de preferências do usuário indisponível.");}
inline std::string Hash(const fs::path& p);
inline fs::path Storage(const fs::path& game){
 const auto portable=RecompLauncherData();
 if(portable.empty())return game/".ufc3mons-p11-camisas";
 if(game.lexically_normal()==portable/"iso-source")return portable/"original-iso";
 // The frontdoor validates the source again before starting a game. Cache the
 // edition for this process so UI drawing does not rehash the XEX every frame.
 const auto executable=game/"default.xex";
 const auto modified=fs::last_write_time(executable);
 static thread_local fs::path previous_game;
 static thread_local fs::file_time_type previous_modified{};
 static thread_local std::string previous_edition;
 if(previous_edition.empty()||game!=previous_game||modified!=previous_modified){
  const auto hash=Hash(executable);
  if(!IsRebornHash(hash)&&hash!=OriginalSHA)throw std::runtime_error("RecompLauncher: unsupported game executable.");
  previous_edition=hash==OriginalSHA?"original":hash==Reborn12SHA?"reborn12":"reborn";
  previous_game=game;
  previous_modified=modified;
 }
 return portable/previous_edition;
}
inline void PrepareTestSaves(const fs::path& game){
 const auto source=game/".ufc-reborn/user",dest=Storage(game)/"user";
 if(fs::exists(dest)||!fs::is_directory(source))return;
 // Copy once into a private staging directory. No overwrite or mutation of P7 saves.
 fs::create_directories(Storage(game));const auto staging=Storage(game)/"saves-initial-copy";
 if(fs::exists(staging))throw std::runtime_error("Cópia de saves P11 incompleta. Preserve esta pasta e verifique antes de continuar.");
 fs::copy(source,staging,fs::copy_options::recursive);
 // Windows copies the read-only attribute. Only the newly staged save must be writable.
 for(const auto& entry:fs::recursive_directory_iterator(staging)){
  const auto status=entry.symlink_status();
  if(fs::is_regular_file(status)&&(status.permissions()&fs::perms::owner_write)==fs::perms::none)
   fs::permissions(entry.path(),fs::perms::owner_write,fs::perm_options::add);
 }
 fs::rename(staging,dest);
}

inline bool HasGame(const fs::path& game){return !game.empty()&&fs::is_regular_file(game/"default.xex");}
// An ISO is mounted in place. The source marker lives beside it for standalone
// installs and under the managed data directory for RecompLauncher.
inline constexpr const char* IsoMarker=".ufc3mons-iso";
inline fs::path IsoShell(const fs::path& iso) {
  if(auto portable=RecompLauncherData();!portable.empty())return portable/"iso-source";
  auto name = iso.stem();
  name += "-UFC3MONS";
  return iso.parent_path() / name;
}
inline fs::path IsoOf(const fs::path& shell){if(shell.empty())return {};auto text=Trim(ReadText(shell/IsoMarker));return text.empty()?fs::path{}:ResolveStoredPath(text,shell);}
inline std::string Hash(const fs::path& p){
#ifdef _WIN32
 BCRYPT_ALG_HANDLE alg{};BCRYPT_HASH_HANDLE hash{};if(BCryptOpenAlgorithmProvider(&alg,BCRYPT_SHA256_ALGORITHM,nullptr,0)<0)return {};
 if(BCryptCreateHash(alg,&hash,nullptr,0,nullptr,0,0)<0){BCryptCloseAlgorithmProvider(alg,0);return {};}
 std::ifstream in(p,std::ios::binary);std::array<char,65536> buffer;bool good=in.is_open();while(in&&good){in.read(buffer.data(),buffer.size());auto n=in.gcount();if(n&&BCryptHashData(hash,reinterpret_cast<PUCHAR>(buffer.data()),ULONG(n),0)<0)good=false;}
 good=good&&in.eof();std::array<unsigned char,32> value{};if(BCryptFinishHash(hash,value.data(),value.size(),0)<0)good=false;BCryptDestroyHash(hash);BCryptCloseAlgorithmProvider(alg,0);if(!good)return {};
 std::string result;for(auto v:value){result+="0123456789abcdef"[v>>4];result+="0123456789abcdef"[v&15];}return result;
#else
 // ROG Ally, 11/12/2026: this ran the sha256sum program once per file, and the Reborn checks dozens of text tables
 // when it starts: each run forked the game process (gigabytes of reserved memory) and the screen stayed black ~10 s.
 // The same SHA-256 as the save editor, in this process.
 std::ifstream in(p,std::ios::binary);if(!in)return {};
 ufc::save_editor::Sha256 sha;std::array<char,65536> buffer;
 while(in){in.read(buffer.data(),buffer.size());if(const auto n=in.gcount())sha.Update(reinterpret_cast<const uint8_t*>(buffer.data()),size_t(n));}
 if(!in.eof())return {};
 std::string result;for(auto v:sha.Final()){result+="0123456789abcdef"[v>>4];result+="0123456789abcdef"[v&15];}return result;
#endif
}
inline void AtomicText(const fs::path& target,const std::string& value){fs::create_directories(target.parent_path());auto temp=target;temp+=".new";{std::ofstream out(temp,std::ios::binary|std::ios::trunc);out<<value;out.close();if(!out)throw std::runtime_error("Não foi possível salvar as preferências.");}
#ifdef _WIN32
 if(!MoveFileExW(temp.c_str(),target.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))throw std::runtime_error("Não foi possível concluir o arquivo de preferências.");
#else
 fs::rename(temp,target);
#endif
}
struct Installation{fs::path game,legacy_data,iso;};
inline bool Ready(const Installation& i){return i.iso.empty()?HasGame(i.game):(fs::is_regular_file(i.iso)&&fs::is_directory(i.game));}
inline Installation Discover(const fs::path& binary){
 if(InstallRoot().empty()&&!binary.empty())SetInstallRoot(binary.filename()=="data"?binary.parent_path():binary);
 const auto base_root=InstallRoot().empty()?binary.parent_path():InstallRoot();
 auto remembered_raw=Trim(ReadText(RegistryDirectory()/"installation.txt"));
 auto remembered=ResolveStoredPath(remembered_raw,base_root);
 if(HasGame(remembered))return {remembered,{}};
 {auto iso=IsoOf(remembered);if(!remembered.empty()&&fs::is_regular_file(iso))return {remembered,{},iso};}
 std::vector<fs::path> bases={binary,binary.parent_path(),binary.parent_path().parent_path()};
 if(!base_root.empty())bases.insert(bases.begin(),base_root);
#ifdef _WIN32
 if(auto p=EnvPath(L"USERPROFILE");!p.empty()){bases.push_back(p/"Downloads");bases.push_back(p/"Desktop");}
#else
 if(auto p=EnvPath("HOME");!p.empty()){bases.push_back(p/"Downloads");bases.push_back(p/"Desktop");}
#endif
 auto candidates=bases;
 // Direct subfolders of the install root (portable layouts: e.g. UFC3MONS/game or UFC3MONS/Reborn).
 if(!base_root.empty()){
  std::error_code error;unsigned count=0;
  for(fs::directory_iterator it(base_root,error),end;!error&&it!=end&&count++<64;it.increment(error)){
   if(!it->is_directory(error))continue;
   if(HasGame(it->path()))return {it->path(),{}};
   if(auto iso=IsoOf(it->path());!iso.empty()&&fs::is_regular_file(iso,error))return {it->path(),{},iso};
  }
 }
 for(auto& base:bases){std::error_code error;unsigned count=0;for(fs::directory_iterator it(base,error),end;!error&&it!=end&&count++<256;it.increment(error)){if(!it->is_directory(error))continue;auto name=U8(it->path().filename());if(name.starts_with("UFC")||name.starts_with("ufc")||name.starts_with("linux-v"))candidates.push_back(it->path());}}
 for(auto& base:candidates){if(HasGame(base))return {base,{}};for(auto& data:{base/"data",base}){
  auto ini=ReadIni(data/"launcher.ini");auto game=ResolveStoredPath(ini["game"],data);if(HasGame(game))return {game,data};
  game=ResolveStoredPath(Trim(ReadText(data/"game-path.txt")),data);if(HasGame(game))return {game,data};
 }}return {};
}
inline void Register(const Installation& installation){
 const bool managed=ManagedByRecompLauncher();
 const auto base_root=InstallRoot();
 if(!managed)PrepareTestSaves(installation.game);
 if(!installation.iso.empty()){
  // The ISO itself is validated when it is selected (default.xex read in place).
  if(!fs::is_regular_file(installation.iso))throw std::runtime_error("A ISO escolhida não foi encontrada.");
  fs::create_directories(Storage(installation.game));
  AtomicText(installation.game/IsoMarker,StorePortablePath(installation.iso,installation.game,true)+"\n");
  AtomicText(RegistryDirectory()/"installation.txt",StorePortablePath(installation.game,base_root)+"\n");
  return;
 }
 if(!HasGame(installation.game))throw std::runtime_error("Escolha a pasta que contem default.xex.");auto guest_hash=Hash(installation.game/"default.xex");if(!IsRebornHash(guest_hash)&&guest_hash!=OriginalSHA)throw std::runtime_error("Este default.xex não corresponde ao UFC3 Original ou Reborn suportado.");
 auto root=Storage(installation.game);fs::create_directories(root);
 if(!managed&&guest_hash==GuestSHA&&!installation.legacy_data.empty()&&fs::is_directory(installation.legacy_data/"user")&&!fs::exists(root/"user"))fs::copy(installation.legacy_data/"user",root/"user",fs::copy_options::recursive);
 if(!managed&&guest_hash==GuestSHA&&!installation.legacy_data.empty()&&fs::is_regular_file(installation.legacy_data/"launcher.ini")&&!fs::exists(root/"config/launcher.ini")&&!fs::exists(root/"config/legacy-v29.ini"))AtomicText(root/"config/legacy-v29.ini",ReadText(installation.legacy_data/"launcher.ini"));
 // Remember the selected source in the active registry (relative when inside install root or portable mode).
 AtomicText(RegistryDirectory()/"installation.txt",StorePortablePath(installation.game,base_root)+"\n");
}
inline constexpr std::array<const char*,24> BindNames={"a","b","x","y","left_trigger","right_trigger","left_shoulder","right_shoulder","lstick_up","lstick_down","lstick_left","lstick_right","lstick_press","rstick_press","rstick_up","rstick_down","rstick_left","rstick_right","dpad_up","dpad_down","dpad_left","dpad_right","back","start"};
inline constexpr std::array<const char*,24> BindDefaults={"Semicolon,Space","Quote,Backspace","L","P","Q,I","E,O","1","3","W","S","A","D","F","K","Up","Down","Left","Right","Shift+Up","Shift+Down","Shift+Left","Shift+Right","Z,Tab","X,Return"};
// Launcher interface language (item 7). Game language is a separate setting.
inline bool& UiEnglish(){static bool value=false;return value;}
inline const char* T(const char* pt,const char* en){return UiEnglish()?en:pt;}
inline constexpr int AutomaticGameLanguage = 6;
inline constexpr std::array<std::string_view, AutomaticGameLanguage> GameLanguageCodes = {
 "en", "pt", "es", "fr", "it", "de"
};
inline int ResolveGameLanguage(int preference, std::string_view system_language) {
 if (preference >= 0 && preference < AutomaticGameLanguage) return preference;
 system_language = system_language.substr(0, system_language.find_first_of("-_.@:"));
 for (size_t i = 0; i < GameLanguageCodes.size(); ++i)
  if (GameLanguageCodes[i] == system_language) return static_cast<int>(i);
 return 0;
}
inline int EffectiveGameLanguage(int preference) {
 if (preference != AutomaticGameLanguage) return ResolveGameLanguage(preference, {});
#ifdef _WIN32
 char language[16]{};
 GetLocaleInfoA(MAKELCID(GetUserDefaultUILanguage(), SORT_DEFAULT), LOCALE_SISO639LANGNAME,
                language, static_cast<int>(std::size(language)));
 return ResolveGameLanguage(preference, language);
#else
 for (const char* key : {"LC_ALL", "LC_MESSAGES", "LANGUAGE", "LANG"})
  if (const auto* language = std::getenv(key); language && *language)
   return ResolveGameLanguage(preference, language);
 return 0;
#endif
}
struct Settings{
 bool fullscreen=true,fps=false,keyboard=true,mouse=true,controller_vibration=true,vsync=true,write_logs=false,full_training_rewards=false,full_technique_rewards=false,max_skill_training=false,multi_skill_training=false,double_creds=false,skip_intro=false,early_submit=true,memory_watch_blocks=true,gpu_timing_diag=false,gym_layout_fix=true,performance_diag=false,diagnostics=false,async_shaders=false,fsr1=false,steady_skin_light=false,trophy_notice=true,trophy_sound=true,trophy_xbox=false;int output=0,game_language=AutomaticGameLanguage,ui_language=0,launcher_background=0,texture_filter=3,present_mode=0;float sensitivity=1.f;
 bool moved_to_native=false;  // this load replaced a saved Vulkan Legacy: tell the player once
 int game_build=0;  // 1.15.2: 0 PGO, 1 STANDARD (ufc_session.h SelectedGameBinary)
 int native_internal=1,native_present_mode=0,antialiasing=2,upscaling=0,frame_generation=0,generation_by=0,shadows=0,button_icons=0,native_aspect_ratio=1,native_aspect_width=2560,native_aspect_height=1080;
 bool native_fsr1=false,native_fullscreen=true,exclusive_fullscreen=false;
 std::array<std::string,24> binds;
 Settings(){for(size_t i=0;i<binds.size();++i)binds[i]=BindDefaults[i];}

 static constexpr int SchemaVersion = 3;

 void Load(const fs::path& game) {
  writable_ = false;
  Settings loaded;
  const auto fixed = RegistryDirectory() / "config/launcher.ini";
  loaded.revision_ = settings_io::Read(fixed);
  if (!loaded.revision_ && !game.empty()) {
   for (const auto* name : {"launcher.ini", "legacy-v29.ini"}) {
    const auto source = Storage(game) / "config" / name;
    loaded.legacy_revision_ = settings_io::Read(source);
    if (loaded.legacy_revision_) {
     loaded.legacy_file_ = source;
     break;
    }
   }
  }
  const auto& bytes = loaded.revision_ ? loaded.revision_ : loaded.legacy_revision_;
  if (bytes) {
   loaded.values_ = Parse(*bytes);
   loaded.source_version_ = Migrate(loaded.values_);
   loaded.Apply();
  }
  loaded.base_ = loaded.Text();
  *this = std::move(loaded);
 }

 // Reload when another process (the in-game menu, or the launcher) saved since our last load or save, as long as
 // nothing here is waiting to be saved. Cheap: reads one small file. Returns true when the values changed.
 bool Refresh(const fs::path& game) {
  if (!writable_ || Text() != base_) return false;
  const auto current = settings_io::Read(RegistryDirectory() / "config/launcher.ini");
  if (!current || current == revision_) return false;
  Settings disk;
  try { disk.Load(game); } catch (...) { return false; }
  const bool changed = disk.Text() != Text();
  *this = std::move(disk);
  return changed;
 }

 std::string Text() const {
  std::ostringstream text;
  text.imbue(std::locale::classic());
  text << "[Launcher]\n" << VersionKey << '=' << SchemaVersion << '\n';
  for (const auto& field : BoolFields) text << field.key << '=' << (this->*field.member) << '\n';
  for (const auto& field : IntFields)
   text << field.key << '=' << std::clamp(this->*field.member, 0, field.maximum) << '\n';
  text << "sensitivity=" << std::setprecision(std::numeric_limits<float>::max_digits10)
       << (std::isfinite(sensitivity) ? std::clamp(sensitivity, 0.01f, 20.f) : 1.f)
       << "\nrenderer=native\nnative_default=1\n";  // the only renderer; 1.15 and earlier read it
  for (size_t i = 0; i < binds.size(); ++i)
   text << "keybind_" << BindNames[i] << '=' << (ValidBind(binds[i]) ? binds[i] : BindDefaults[i]) << '\n';
  for (const auto& [key, value] : values_) text << key << '=' << value << '\n';
  return text.str();
 }

 void Save(const fs::path&) {
  if (!writable_)
   throw std::runtime_error("Reabra o launcher após corrigir o arquivo de preferências.");
  const auto root = RegistryDirectory();
  const auto fixed = root / "config/launcher.ini";
  fs::create_directories(fixed.parent_path());
  const settings_io::WriteLock lock(fixed.parent_path() / "launcher.ini.lock");
  const auto current = settings_io::Read(fixed);
  if (legacy_revision_ && settings_io::Read(legacy_file_) != legacy_revision_)
   throw std::runtime_error("As preferências mudaram no disco. Reabra o launcher antes de salvar.");
  // Rog Ally test, 10/12/2026: the launcher and the in-game menu (another process) write this same file. When one
  // of them had saved, the other's next save was refused as a conflict, so options changed in the launcher, or in
  // F1, were lost without notice. Now the save keeps what the other process wrote and puts on top only the keys
  // that changed here since our last load or save.
  if (current != revision_ && current) {
   Values theirs = Parse(*current);
   Migrate(theirs);
   const Values mine = Parse(Text()), base = Parse(base_);
   for (const auto& [key, value] : mine)
    if (const auto old = base.find(key); old == base.end() || old->second != value) theirs[key] = value;
   Settings merged;
   merged.values_ = std::move(theirs);
   merged.Apply();
   merged.moved_to_native = moved_to_native;
   merged.writable_ = writable_;
   merged.source_version_ = SchemaVersion;
   merged.revision_ = current;
   *this = std::move(merged);
  }

  auto text = Text();
  if (current && *current == text) { revision_ = current; base_ = std::move(text); return; }
  if (current && source_version_ < SchemaVersion) {
   const auto directory = root / "migration";
   fs::create_directories(directory);
   const auto prefix = "launcher-before-schema-" + std::to_string(SchemaVersion);
   auto backup = directory / (prefix + ".ini");
   const auto previous = settings_io::Read(backup);
   if (previous && *previous != *current)
    backup = directory / (prefix + "-" + NewLogSessionId() + ".ini");
   if (!previous || *previous != *current) settings_io::Replace(backup, *current);
  }
  settings_io::Replace(fixed, text);
  base_ = text;
  revision_ = std::move(text);
  source_version_ = SchemaVersion;
  legacy_revision_.reset();
  legacy_file_.clear();
 }

 private:
 using Values = std::map<std::string, std::string>;
 static constexpr const char* VersionKey = "settings_schema_version";
 static constexpr struct BoolField { const char* key; bool Settings::*member; bool load; } BoolFields[] = {
  {"fullscreen", &Settings::fullscreen, true}, {"fps", &Settings::fps, true},
  {"keyboard", &Settings::keyboard, true}, {"mouse", &Settings::mouse, true},
  {"vsync", &Settings::vsync, true}, {"write_logs", &Settings::write_logs, true},
  {"full_training_rewards", &Settings::full_training_rewards, true},
  {"full_technique_rewards", &Settings::full_technique_rewards, true},
  {"max_skill_training", &Settings::max_skill_training, true},
  {"multi_skill_training", &Settings::multi_skill_training, true},
  {"double_creds", &Settings::double_creds, true}, {"skip_intro", &Settings::skip_intro, true}, {"async_shaders", &Settings::async_shaders, true},
  {"fsr1", &Settings::fsr1, true}, {"steady_skin_light", &Settings::steady_skin_light, true},
  {"trophy_notice", &Settings::trophy_notice, true}, {"trophy_sound", &Settings::trophy_sound, true},
  {"trophy_xbox", &Settings::trophy_xbox, true},
  {"controller_vibration", &Settings::controller_vibration, true},
  {"native_fsr1", &Settings::native_fsr1, true}, {"native_fullscreen", &Settings::native_fullscreen, true},
  {"exclusive_fullscreen", &Settings::exclusive_fullscreen, true},
  {"early_submit", &Settings::early_submit, false}, {"memory_watch_blocks", &Settings::memory_watch_blocks, false},
  {"gpu_timing_diag", &Settings::gpu_timing_diag, false}, {"gym_layout_fix", &Settings::gym_layout_fix, false},
  {"performance_diag", &Settings::performance_diag, false}, {"diagnostics", &Settings::diagnostics, false},
 };
 static constexpr struct IntField { const char* key; int Settings::*member; int maximum; } IntFields[] = {
  {"output", &Settings::output, 3}, {"game_language", &Settings::game_language, AutomaticGameLanguage},
  {"ui_language", &Settings::ui_language, 1}, {"launcher_background", &Settings::launcher_background, 2}, {"texture_filter", &Settings::texture_filter, 5}, {"antialiasing", &Settings::antialiasing, 7}, {"shadows", &Settings::shadows, 2}, {"upscaling", &Settings::upscaling, 4}, {"frame_generation", &Settings::frame_generation, 2}, {"generation_by", &Settings::generation_by, 1}, {"button_icons", &Settings::button_icons, 4},
  {"present_mode", &Settings::present_mode, 2}, {"game_build", &Settings::game_build, 1},
  {"native_internal", &Settings::native_internal, 5}, {"native_present_mode", &Settings::native_present_mode, 2},
  {"native_aspect_ratio", &Settings::native_aspect_ratio, 7},
  {"native_aspect_width", &Settings::native_aspect_width, 15360},
  {"native_aspect_height", &Settings::native_aspect_height, 15360},
 };
 Values values_;
 int source_version_ = 0;
 bool writable_ = true;
 std::optional<std::string> revision_, legacy_revision_;
 std::string base_;  // Text() at the last load or save: what this process changed since is base_ vs Text()
 fs::path legacy_file_;

 static std::string BindKey(size_t i) { return std::string("keybind_") + BindNames[i]; }
 static bool ValidBind(const std::string& value) {
  return value.size() < 240 && value.find_first_of("\r\n") == std::string::npos &&
         value.find('\0') == std::string::npos;
 }

 static Values Parse(const std::string& bytes) {
  Values values;
  std::istringstream text(DecodeText(bytes));
  std::string line;
  while (std::getline(text, line)) {
   line = Trim(line);
   if (line.empty() || line[0] == '[' || line[0] == ';' || line[0] == '#') continue;
   const auto equal = line.find('=');
   if (equal == std::string::npos) continue;
   auto key = Trim(line.substr(0, equal));
   if (key.empty()) continue;
   if (key == VersionKey && values.contains(key))
    throw std::runtime_error("Versão do esquema de preferências duplicada.");
   values[std::move(key)] = Trim(line.substr(equal + 1));
  }
  return values;
 }

 static std::optional<int> Integer(std::string_view text) {
  if (text.empty()) return std::nullopt;
  int value = 0;
  const auto result = std::from_chars(text.data(), text.data() + text.size(), value);
  if (result.ec != std::errc{} || result.ptr != text.data() + text.size()) return std::nullopt;
  return value;
 }

 static int Migrate(Values& values) {
  const auto key = values.find(VersionKey);
  const auto version = key == values.end() ? std::optional<int>{0} : Integer(key->second);
  if (!version || *version < 0 || (key != values.end() && *version == 0))
   throw std::runtime_error("Versão do esquema de preferências inválida.");
  if (*version > SchemaVersion)
   throw std::runtime_error("Estas preferências exigem uma versão mais nova do UFC3MONS.");
  for (int from = *version; from < SchemaVersion; ++from) {
   switch (from) {
    case 0:
     for (size_t i = 0; i < BindNames.size(); ++i) {
      const auto old = values.find(BindNames[i]);
      if (old != values.end()) values.try_emplace(BindKey(i), old->second);
     }
     break;
    case 1:  // 1.13: SMAA became the default (user, 05/12/2026); the old default, off, changes once
     if (const auto value = values.find("antialiasing"); value != values.end() && value->second == "0") value->second = "2";
     break;
    case 2:  // 1.13: the mouse on the right stick became the default (user, 05/12/2026), for players without a controller
     if (const auto value = values.find("mouse"); value != values.end() && value->second == "0") value->second = "1";
     break;
    default:
     throw std::runtime_error("Migração do esquema de preferências indisponível.");
   }
  }
  return *version;
 }

 void Apply() {
  const bool fresh = values_.empty();  // no preferences on disk: nothing changed for this player
  const bool before_native = !values_.contains("native_internal");
  for (const auto& field : BoolFields) {
   if (const auto value = values_.find(field.key); value != values_.end()) {
    if (field.load && (value->second == "0" || value->second == "1"))
     this->*field.member = value->second == "1";
    values_.erase(value);
   }
  }
  for (const auto& field : IntFields) {
   if (const auto value = values_.find(field.key); value != values_.end()) {
    if (const auto parsed = Integer(value->second))
     this->*field.member = std::clamp(*parsed, 0, field.maximum);
    values_.erase(value);
   }
  }
  if (const auto value = values_.find("sensitivity"); value != values_.end()) {
   std::istringstream number(value->second);
   number.imbue(std::locale::classic());
   float parsed;
   if (number >> parsed && number.eof() && std::isfinite(parsed))
    sensitivity = std::clamp(parsed, 0.01f, 20.f);
   values_.erase(value);
  }
  // 1.15.2: Vulkan Native is the only renderer the launcher offers; a saved Legacy becomes Native, with one notice.
  // RecompLauncher writes only the options the player changed, and its 1.15.2 profile has no renderer option: a file of
  // its own without that key is not an old Legacy choice.
  const bool native = values_.contains("renderer") ? values_.at("renderer") == "native" : ManagedByRecompLauncher();
  values_.erase("native_default");
  moved_to_native = !native && !fresh;
  values_.erase("renderer");
  if (moved_to_native && before_native) {  // keep the player's picture settings
   native_fullscreen = fullscreen;
   native_fsr1 = fsr1;
   native_present_mode = present_mode;
   native_internal = fsr1 ? 1 : std::array{1, 3, 4, 5}[output];
  }
  for (size_t i = 0; i < binds.size(); ++i) {
   if (const auto value = values_.find(BindKey(i)); value != values_.end()) {
    if (ValidBind(value->second)) binds[i] = value->second;
    values_.erase(value);
   }
  }
  values_.erase(VersionKey);
 }
};
// Cheats read by the running game (path passed as --ufc_cheats_file); one key per cheat.
inline fs::path CheatsFile(){return RegistryDirectory()/"config/cheats.ini";}
inline std::string CheatsText(const Settings& s){return std::string("full_training_rewards=")+(s.full_training_rewards?"1":"0")+"\nfull_technique_rewards="+(s.full_technique_rewards?"1":"0")+"\nmax_skill_training="+(s.max_skill_training?"1":"0")+"\nmulti_skill_training="+(s.multi_skill_training?"1":"0")+"\ndouble_career_creds="+(s.double_creds?"1":"0")+"\nskip_intro="+(s.skip_intro?"1":"0")+"\n";}

}


