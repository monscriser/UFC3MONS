#pragma once
// Graphics options shown by both the launcher and the in-game menu (F1). L picks the text of the interface's language,
// Muted writes the note under an option.
#include <algorithm>
#include <filesystem>
#include <iterator>
#include <string>
#include <imgui.h>
#include "ufc_library.h"
#include "ufc_upscalers.h"

namespace graphics_options {
// 11/12/2026: some combo boxes cut their choice at the arrow (Spanish, the larger letter sizes, a narrow window).
// ComboWidth is what a closed box needs to show a text whole at the current letter size: the text, the two paddings
// and the square arrow button. The open list sizes itself to its longest item (ImGui 1.92.5 popups auto-fit), so
// only the closed box needs this.
inline float ComboWidth(const char* text) {
  return ImGui::CalcTextSize(text, nullptr, true).x + 2 * ImGui::GetStyle().FramePadding.x + ImGui::GetFrameHeight();
}
inline float ComboWidth(const char* const* items, int count) {
  float width = 0;
  for (int i = 0; i < count; ++i)
    if (items[i]) width = std::max(width, ComboWidth(items[i]));
  return width;
}
// The text a closed box of this width shows: whole when it fits, else cut at a character boundary with "..." (only
// where the layout leaves no more room; the full text then shows on hover, see BeginFit).
inline std::string Preview(const char* text, float width) {
  const float room = width - 2 * ImGui::GetStyle().FramePadding.x - ImGui::GetFrameHeight();
  std::string shown = text ? text : "";
  if (ImGui::CalcTextSize(shown.c_str()).x <= room) return shown;
  const float dots = ImGui::CalcTextSize("...").x;
  while (!shown.empty()) {
    size_t end = shown.size() - 1;
    while (end > 0 && (static_cast<unsigned char>(shown[end]) & 0xC0) == 0x80) --end;  // UTF-8: whole characters
    shown.resize(end);
    while (!shown.empty() && shown.back() == ' ') shown.pop_back();
    if (ImGui::CalcTextSize(shown.c_str()).x + dots <= room) break;
  }
  return shown + "...";
}
// BeginCombo for the width set right before it (Field or SetNextItemWidth), with the choice whole when it fits.
// The open list's own padding: the launcher and F1 windows set WindowPadding to 0, and a list opened in them took
// it, so its first and last choices were cut top and bottom (seen on the ROG Ally, 11/12/2026). Begin reads the padding
// once, so it is set only around BeginCombo.
inline bool BeginList(const char* id, const char* preview, ImGuiComboFlags flags = 0) {
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(ImGui::GetStyle().FramePadding.x, 8.f));
  const bool open = ImGui::BeginCombo(id, preview, flags);
  ImGui::PopStyleVar();
  return open;
}
inline bool BeginFit(const char* id, const char* text) {
  const std::string shown = Preview(text, ImGui::CalcItemWidth());
  const bool open = BeginList(id, shown.c_str());
  if (!open && text && shown != text) ImGui::SetItemTooltip("%s", text);
  return open;
}
// ImGui::Combo with BeginFit: same IDs, same keyboard and controller behavior, the open list starts on the choice.
inline bool Pick(const char* id, int* value, const char* const* items, int count) {
  bool changed = false;
  if (BeginFit(id, *value >= 0 && *value < count ? items[*value] : "")) {
    for (int i = 0; i < count; ++i) {
      const bool selected = i == *value;
      ImGui::PushID(i);
      if (ImGui::Selectable(items[i], selected) && !selected) {
        *value = i;
        changed = true;
      }
      ImGui::PopID();
      if (selected) ImGui::SetItemDefaultFocus();
    }
    ImGui::EndCombo();
  }
  return changed;
}
// One option per row, in the layout the user chose (05/12/2026): the name on the left, the control on the right.
// Call Field right before a control whose label starts with "##". `need` (ComboWidth) widens the control past its
// usual size so the longest choice is not cut: up to what the name on the left leaves free on its line, at least 62%
// of the row (the name then wraps) and at most 80% (the name always keeps a fifth).
inline void Field(const char* label, float control = 300.f, float need = 0.f) {
  const float start = ImGui::GetCursorPosX(), room = ImGui::GetContentRegionAvail().x;
  float width = std::min(control, std::max(60.f, room * .5f));
  if (need > width) {
    const float beside = room - ImGui::CalcTextSize(label, nullptr, true).x - 16.f;
    width = std::min(need, std::max(width, std::min(room * .8f, std::max(room * .62f, beside))));
  }
  const float x = start + std::max(0.f, room - width);
  ImGui::AlignTextToFramePadding();
  ImGui::PushTextWrapPos(std::max(start + 40.f, x - 12.f));
  ImGui::TextWrapped("%s", label);
  ImGui::PopTextWrapPos();
  ImGui::SameLine(x);
  ImGui::SetNextItemWidth(width);
}
inline bool Toggle(const char* label, bool* value) {
  Field(label, ImGui::GetFrameHeight());
  ImGui::PushID(value);
  const bool changed = ImGui::Checkbox("##toggle", value);
  ImGui::PopID();
  return changed;
}
inline bool Choice(const char* label, int* value, const char* const* items, int count, float width = 300.f) {
  Field(label, width, ComboWidth(items, count));
  ImGui::PushID(value);
  const bool changed = Pick("##choice", value, items, count);
  ImGui::PopID();
  return changed;
}
// What each quality profile sets. Custom is what matches none of them, so a profile never overwrites a choice by itself.
struct Profile { int internal, antialiasing, texture_filter, shadows; bool fsr1; };
inline constexpr Profile kProfiles[] = {
  {0, 0, 2, 0, true},                   // performance: 540p
  {1, 2, 3, 0, false},                  // portable: 720p, SMAA, the default
  {3, 2, 4, 0, false},                  // balanced: 1080p, SMAA
  {4, 2, 5, 1, false},                  // quality: 1440p, SMAA
  {5, upscalers::kMsaa4, 5, 2, false},  // ultra: 2160p, MSAA 4x
  {1, 0, 0, 0, false},                  // original: 720p, as the game asks
};

inline int Current(const ufc::Settings& s) {
  for (int i = 0; i < int(std::size(kProfiles)); ++i) {
    const Profile& p = kProfiles[i];
    if (s.native_internal == p.internal && s.antialiasing == p.antialiasing && s.texture_filter == p.texture_filter &&
        s.shadows == p.shadows && s.native_fsr1 == p.fsr1) return i;
  }
  return int(std::size(kProfiles));
}

template <class Text, class Note>
void Quality(ufc::Settings& settings, const std::filesystem::path&, const Text& L, const Note& Muted) {
  const char* names[] = {L("Desempenho", "Performance", "Rendimiento"), L("Portátil", "Portable", "Portátil"),
                         L("Equilibrado", "Balanced", "Equilibrado"), L("Qualidade", "Quality", "Calidad"), "Ultra",
                         "Original", L("Personalizado", "Custom", "Personalizado")};
  const int current = Current(settings);
  Field(L("Qualidade gráfica", "Graphics quality", "Calidad gráfica"), 300.f, ComboWidth(names, int(std::size(names))));
  if (BeginFit("##quality", names[current])) {
    for (int i = 0; i < int(std::size(kProfiles)); ++i) {
      const bool picked = ImGui::Selectable(names[i], i == current);
      if (i == current) ImGui::SetItemDefaultFocus();
      if (!picked) continue;
      const Profile& p = kProfiles[i];
      settings.native_internal = p.internal;
      settings.antialiasing = settings.frame_generation && p.antialiasing >= upscalers::kMsaa2 ? 2 : p.antialiasing;
      settings.texture_filter = p.texture_filter;
      settings.shadows = p.shadows;
      settings.native_fsr1 = p.fsr1;
    }
    ImGui::EndCombo();
  }
  Muted(L("Ajusta de uma vez resolução, bordas, texturas e sombras. Você ainda pode mudar cada item.",
          "Sets resolution, edges, textures and shadows at once. You can still change each item.",
          "Ajusta a la vez resolución, bordes, texturas y sombras. Aún puedes cambiar cada elemento."));
}

template <class Text, class Note>
void Shadows(ufc::Settings& settings, const Text& L, const Note& Muted) {
  const char* names[] = {"Original", L("Altas", "High", "Altas"), L("Muito altas", "Very high", "Muy altas")};
  Choice(L("Sombras", "Shadows", "Sombras"), &settings.shadows, names, 3);
  Muted(L("Sombras com mais resolução têm bordas mais definidas.", "Higher-resolution shadows have sharper edges.",
          "Las sombras con más resolución tienen bordes más definidos."));
}

// Anti-aliasing, with the upscalers this PC cannot use shown grayed out and why.
template <class Text, class Note>
void Smoothing(ufc::Settings& settings,const std::filesystem::path& bundle,const Text& L,const Note& Muted){
  const char* names[]={L("Desligada","Off","Desactivado"),"FXAA","SMAA","NVIDIA DLSS","AMD FSR 3.1","Intel XeSS","MSAA 2x","MSAA 4x"};
  int& choice=settings.antialiasing;
  choice=std::clamp(choice,0,upscalers::kCount-1);
  Field(L("Suavização de serrilhado","Anti-aliasing","Suavizado de bordes"),300.f,ComboWidth(names,int(std::size(names))));
  if(BeginFit("##antialiasing",names[choice])){
   for(int i:{0,1,2,int(upscalers::kMsaa2),int(upscalers::kMsaa4),int(upscalers::kDlss),int(upscalers::kFsr),int(upscalers::kXess)}){
    const bool generation=i>=upscalers::kMsaa2&&settings.frame_generation;  // it reads the screen's depth
    const auto support=upscalers::Check(bundle,i);
    std::string label=names[i];
    if(support==upscalers::Support::kNoRtx)label+=L(" (precisa de placa RTX)"," (needs an RTX card)"," (necesita una tarjeta RTX)");
    if(support==upscalers::Support::kNoLibrary)label+=L(" (arquivo não instalado)"," (file not installed)"," (archivo no instalado)");
    if(generation)label+=L(" (desligue a geração de quadros)"," (turn frame generation off)"," (desactiva la generación de cuadros)");
    ImGui::BeginDisabled(support!=upscalers::Support::kYes||generation);
    if(ImGui::Selectable(label.c_str(),i==choice))choice=i;
    if(i==choice)ImGui::SetItemDefaultFocus();
    ImGui::EndDisabled();
   }
   ImGui::EndCombo();
  }
  if(choice>=upscalers::kMsaa2){
   Muted(L("Desenha cada ponto da tela com mais amostras. As bordas ficam mais limpas, mas a placa de vídeo trabalha bem mais.","Draws each point of the screen with more samples. Edges are cleaner, but the graphics card works much harder.","Dibuja cada punto de la pantalla con más muestras. Los bordes quedan más limpios, pero la tarjeta gráfica trabaja mucho más."));
   return;
  }
  if(choice<upscalers::kDlss){
   Muted(L("Suaviza as bordas dos lutadores e do cenário. SMAA preserva mais detalhes, e FXAA pesa menos.","Smooths the edges of fighters and the arena. SMAA keeps more detail, and FXAA costs less.","Suaviza los bordes de los luchadores y del escenario. SMAA conserva más detalles y FXAA cuesta menos."));
   return;
  }
  const char* modes[]={L("Nativo (melhor imagem)","Native (best picture)","Nativo (mejor imagen)"),L("Qualidade","Quality","Calidad"),
                       L("Equilibrado","Balanced","Equilibrado"),L("Desempenho","Performance","Rendimiento"),
                       L("Ultra desempenho","Ultra performance","Ultra rendimiento")};
  Choice(L("Modo da ampliação","Upscaling mode","Modo de escalado"),&settings.upscaling,modes,5);
  Muted(L("No Nativo, o jogo desenha na resolução escolhida. Nos outros modos, desenha em uma resolução menor e amplia a imagem.","Native draws the game at the chosen resolution. The other modes draw at a lower resolution and enlarge the picture.","En Nativo, el juego dibuja a la resolución elegida. Los demás modos dibujan a una resolución menor y amplían la imagen."));
 }

// Frame generation, with what this PC cannot use grayed out and why.
template <class Text, class Note>
void Generation(ufc::Settings& settings,const std::filesystem::path& bundle,const Text& L,const Note& Muted){
  const char* names[]={L("Desligado","Off","Desactivado"),L("Econômico: 30 para 60 FPS","Saver: 30 to 60 FPS","Económico: 30 a 60 FPS"),
                       L("Fluidez: 60 para 120 FPS","Smooth: 60 to 120 FPS","Fluidez: 60 a 120 FPS")};
  int& choice=settings.frame_generation;
  choice=std::clamp(choice,0,2);
  int& by=settings.generation_by;
  by=std::clamp(by,0,1);
  auto usable=[&bundle](int i){return upscalers::CheckGeneration(bundle,i)==upscalers::Support::kYes;};
  const bool library=usable(0)||usable(1);
  if(library&&!usable(by))by=1-by;
  static const int refresh=upscalers::RefreshRate();
  Field(L("Geração de quadros (experimental)","Frame generation (experimental)","Generación de cuadros (experimental)"),300.f,ComboWidth(names,3));
  if(BeginFit("##generation",names[choice])){
   for(int i=0;i<3;++i){
    std::string label=names[i];
    const bool slow=i==2&&refresh<118;
    if(i&&!library)label+=L(" (arquivo não instalado)"," (file not installed)"," (archivo no instalado)");
    else if(slow)label+=L(" (precisa de tela de 120 Hz)"," (needs a 120 Hz display)"," (necesita una pantalla de 120 Hz)");
    ImGui::BeginDisabled(i&&(!library||slow));
    if(ImGui::Selectable(label.c_str(),i==choice))choice=i;
    if(i==choice)ImGui::SetItemDefaultFocus();
    ImGui::EndDisabled();
   }
   ImGui::EndCombo();
  }
  if(choice){
   const char* makers[]={"AMD FSR","NVIDIA DLSS"};
   Field(L("Tecnologia da geração","Generation technology","Tecnología de generación"),300.f,ComboWidth(makers,2));
   if(BeginFit("##generation-by",makers[by])){
    for(int i=0;i<2;++i){
     const auto support=upscalers::CheckGeneration(bundle,i);
     std::string label=makers[i];
     if(support==upscalers::Support::kNoRtx)label+=L(" (precisa de placa RTX 40 ou mais nova)"," (needs an RTX 40 card or newer)"," (necesita una tarjeta RTX 40 o más nueva)");
     if(support==upscalers::Support::kNoLibrary)label+=L(" (arquivo não instalado)"," (file not installed)"," (archivo no instalado)");
     ImGui::BeginDisabled(support!=upscalers::Support::kYes);
     if(ImGui::Selectable(label.c_str(),i==by))by=i;
     if(i==by)ImGui::SetItemDefaultFocus();
     ImGui::EndDisabled();
    }
    ImGui::EndCombo();
   }
  }
  Muted(L("Cria quadros entre os desenhados pelo jogo. A velocidade da luta não muda, mas os comandos demoram um pouco mais a aparecer na tela.","Creates frames between the ones the game draws. The fight keeps its speed, but your inputs take slightly longer to show on screen.","Crea cuadros entre los que dibuja el juego. La velocidad de la pelea no cambia, pero los comandos tardan un poco más en verse en pantalla."));
 }
}  // namespace graphics_options
