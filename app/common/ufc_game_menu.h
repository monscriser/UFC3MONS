// In-game menu (F1, or Start + Select held). Included inside class Launcher (ufc_launcher_ui.cpp): the same pages and
// the same preferences as the launcher, drawn over the paused game. ufc_quit_panel.cpp opens, closes and pauses.
 std::optional<GameMenuHost> game_;
 bool game_visible_=false,game_wait_release_=true,game_focus_=true;
 std::array<float,8> page_height_{};  // of the last frame
 int game_icons_=-1;
 button_icons::Kind game_buttons_=button_icons::Xbox;
 uint16_t game_pad_=0;
 std::string game_started_,game_confirm_;
 // What the running game already follows, or never reads: a change in anything else needs a restart.
 static std::string RestartText(const std::string& text){
  static constexpr const char* live[]={"fps=","ui_language=","launcher_background=","full_training_rewards=",
                                       "full_technique_rewards=","max_skill_training=","multi_skill_training=","double_creds=","skip_intro=","write_logs=","trophy_notice=","trophy_sound=","trophy_xbox=","controller_vibration="};
  std::istringstream lines(text);std::string result;
  for(std::string line;std::getline(lines,line);)
   if(std::none_of(std::begin(live),std::end(live),[&](const char* key){return line.rfind(key,0)==0;}))result+=line+'\n';
  return result;
 }
 void GamePad(ImGuiIO& io,bool& back,int& turn){
  struct Mapping{uint16_t mask;ImGuiKey key;};
  static constexpr Mapping keys[]={{0x0001,ImGuiKey_GamepadDpadUp},{0x0002,ImGuiKey_GamepadDpadDown},
   {0x0004,ImGuiKey_GamepadDpadLeft},{0x0008,ImGuiKey_GamepadDpadRight},
   {0x1000,ImGuiKey_GamepadFaceDown},{0x2000,ImGuiKey_GamepadFaceRight}};
  uint16_t now=game_->pad();
  // The buttons that opened the menu act on nothing.
  if(game_wait_release_){if(now)now=0;else game_wait_release_=false;}
  const uint16_t pressed=now&~game_pad_;
  // The buttons shown follow the choice made in the launcher or here; Automatic follows what the player touches.
  if(game_icons_!=settings_.button_icons){
   game_icons_=settings_.button_icons;game_buttons_=button_icons::Selected(settings_);
   rex::cvar::SetFlagByName("ufc_switch_controller",game_buttons_==button_icons::Nintendo?"true":"false");
  }
  rex::cvar::SetFlagByName("ufc_controller_vibration",settings_.controller_vibration?"true":"false");
  if(pressed&&game_icons_==button_icons::Automatic&&game_buttons_==button_icons::Keyboard)game_buttons_=button_icons::Connected(false);
  io.BackendFlags|=ImGuiBackendFlags_HasGamepad;
  for(const auto& item:keys)if((now^game_pad_)&item.mask)io.AddKeyEvent(item.key,(now&item.mask)!=0);
  game_pad_=now;
  if(pressed&0x0100)--turn;
  if(pressed&0x0200)++turn;
  if(!io.WantTextInput)turn+=int(ImGui::IsKeyPressed(ImGuiKey_E,false))-int(ImGui::IsKeyPressed(ImGuiKey_Q,false));
  back=(pressed&0x2000)||ImGui::IsKeyPressed(ImGuiKey_Escape,false);
 }
 // One of the buttons that drive the menu, as the player's device shows it. Returns its width.
 enum GameButton{ConfirmButton,BackButton,PreviousButton,NextButton};
 float GameButtonIcon(ImDrawList* draw,float x,float y,GameButton button){
  const float size=26*ImGui::GetStyle().FontScaleMain,half=size/2;
  const bool sony=game_buttons_==button_icons::PlayStation,keyboard=game_buttons_==button_icons::Keyboard,nintendo=game_buttons_==button_icons::Nintendo;
  const ImU32 ink=IM_COL32(18,19,23,255),light=IM_COL32(240,241,245,255);
  if(!keyboard&&button<=BackButton){
   const ImVec2 c(x+half,y);
   const bool a=button==ConfirmButton;
   draw->AddCircleFilled(c,half,sony||nintendo?ink:a?IM_COL32(46,139,74,255):IM_COL32(196,43,48,255),32);
   const float r=half*.42f,line=std::max(2.f,size*.09f);
   if(sony&&a){draw->AddLine(ImVec2(c.x-r,c.y-r),ImVec2(c.x+r,c.y+r),IM_COL32(125,171,242,255),line);draw->AddLine(ImVec2(c.x-r,c.y+r),ImVec2(c.x+r,c.y-r),IM_COL32(125,171,242,255),line);}
   else if(sony)draw->AddCircle(c,r*1.15f,IM_COL32(255,107,107,255),32,line);
   else{
    const char* text=a?"A":"B";const ImVec2 t=ImGui::CalcTextSize(text);
    draw->AddText(ImVec2(c.x-t.x/2,c.y-t.y/2),light,text);
   }
   return size;
  }
  static const char* const keys[]={"Enter","Esc","Q","E"};
  const char* text=keyboard?keys[button]:button==PreviousButton?sony?"L1":nintendo?"L":"LB":sony?"R1":nintendo?"R":"RB";
  const ImVec2 t=ImGui::CalcTextSize(text);
  const float width=std::max(size,t.x+size*.6f);
  draw->AddRectFilled(ImVec2(x,y-half),ImVec2(x+width,y+half),light,5);
  draw->AddText(ImVec2(x+(width-t.x)/2,y-t.y/2),ink,text);
  return width;
 }
 static float CentreText(const char* text){
  const float width=ImGui::CalcTextSize(text).x;
  ImGui::SetCursorPosX(std::max(ImGui::GetStyle().WindowPadding.x,(ImGui::GetWindowWidth()-width)*.5f));
  ImGui::TextUnformatted(text);
  return width;
 }
 void PausePage(){
  const float scale=ImGui::GetStyle().FontScaleMain,button=46*scale;
  const bool restart=std::getenv("UFC3MONS_LAUNCHER")!=nullptr;
  const float width=std::min(420*scale,ImGui::GetContentRegionAvail().x);
  static float height=240;  // of the last frame
  ImGui::SetCursorPos(ImVec2((ImGui::GetWindowWidth()-width)*.5f,std::max(0.f,(ImGui::GetWindowHeight()-height)*.5f)));
  BeginCard("PauseCard",ImVec2(width,0));
  PushSize(2);CentreText(L("Jogo pausado","Game paused","Juego en pausa"));ImGui::PopFont();
  ImGui::Dummy(ImVec2(0,4));
  PushSize(1);
  if(StyledButton(L("Voltar ao jogo","Back to the game","Volver al juego"),ImVec2(-1,button),true))game_->close();
  if(restart&&StyledButton(L("Reiniciar o jogo","Restart the game","Reiniciar el juego"),ImVec2(-1,button),false))game_confirm_="restart";
  if(StyledButton(L("Sair do jogo","Quit the game","Salir del juego"),ImVec2(-1,button),false))game_confirm_="quit";
  ImGui::PopFont();
  ImGui::Dummy(ImVec2(0,2));
  height=ImGui::GetWindowHeight();
  EndCard();
 }
 void GameConfirm(){
  if(!game_confirm_.empty()&&!ImGui::IsPopupOpen("###game-confirm"))ImGui::OpenPopup("###game-confirm");
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,ImVec2(22,18));ImGui::PushStyleVar(ImGuiStyleVar_WindowTitleAlign,ImVec2(.5f,.5f));
  ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(),ImGuiCond_Always,ImVec2(.5f,.5f));
  const bool restart=game_confirm_=="restart";
  const std::string title=std::string(restart?L("Reiniciar o jogo?","Restart the game?","¿Reiniciar el juego?"):
                                              L("Sair do jogo?","Quit the game?","¿Salir del juego?"))+"###game-confirm";
  if(ImGui::BeginPopupModal(title.c_str(),nullptr,ImGuiWindowFlags_AlwaysAutoResize)){
   const float scale=ImGui::GetStyle().FontScaleMain;const ImVec2 choice(170*scale,42*scale);
   CentreText(L("O que não foi salvo será perdido.","Anything not saved will be lost.","Se perderá lo que no se haya guardado."));
   ImGui::Dummy(ImVec2(0,6));
   if(StyledButton(restart?L("Reiniciar","Restart","Reiniciar"):L("Sair","Quit","Salir"),choice,true)){
    Guard([&]{if(restart)AtomicText(RestartFile(),"1\n");});
    ImGui::CloseCurrentPopup();game_confirm_.clear();game_->quit();
   }
   ImGui::SameLine();
   if(StyledButton(L("Cancelar","Cancel","Cancelar"),choice,false)){ImGui::CloseCurrentPopup();game_confirm_.clear();}
   ImGui::SetItemDefaultFocus();
   ImGui::EndPopup();
  }else game_confirm_.clear();  // closed with B or Esc
  ImGui::PopStyleVar(2);
 }
 void HdSwitch(){
  if(!hd_textures::Installed(bundle_))return;
  BeginCard("HdSwitch",ImVec2(0,0));
  bool on=hd_textures::Enabled(bundle_);
  if(ImGui::Checkbox(L("Usar texturas em HD","Use HD textures","Usar texturas en HD"),&on)){Guard([&]{hd_textures::Enable(bundle_,on);});game_hd_changed_=true;}
  EndCard();
 }
 bool game_hd_changed_=false;
 // Saves in the F1 (user decisions 11/12/2026, also for RecompLauncher players): a backup now, and a restore picked
 // from the backups folder with the controller, applied at the next game start (the running game holds the save).
 std::vector<fs::path> game_backups_;int game_backup_=0;std::string game_saves_note_;bool game_backups_read_=false;
 void GameSaves(){
  if(!Ready(installation_))return;
  if(!game_backups_read_){game_backups_=SaveBackups(installation_);game_backup_=0;game_backups_read_=true;}
  BeginCard("GameSaves",ImVec2(0,0));
  CardTitle(L("Saves","Saves","Partidas"),L("Backups do save (Carreira, lutadores criados, alterações e conquistas), sem os replays.","Save backups (Career, created fighters, edits and achievements), without the replays.","Copias de la partida (Carrera, luchadores creados, cambios y logros), sin las repeticiones."));
  ImGui::TextWrapped("%s",U8(SaveBackupFolder(installation_)).c_str());
  if(StyledButton(L("Criar backup agora","Back up now","Crear copia ahora"),ImVec2(0,34),false)){
   try{const auto zip=save_backup::Backup(Storage(installation_.game)/"user",SaveBackupFolder(installation_),"save-"+Stamp()+".zip");
    game_saves_note_=std::string(L("Backup criado: ","Backup created: ","Copia creada: "))+U8(zip.filename());}
   catch(const std::exception&){game_saves_note_=L("Não foi possível criar o backup.","The backup could not be created.","No se pudo crear la copia.");}
   game_backups_read_=false;}
  const auto pending=PendingRestoreFile(installation_.game);std::error_code e;
  if(fs::is_regular_file(pending,e)){
   ImGui::Spacing();
   ImGui::TextWrapped("%s%s",L("Será restaurado ao abrir o jogo de novo: ","Will be restored the next time the game starts: ","Se restaurará al abrir el juego de nuevo: "),U8(Path(Trim(ReadText(pending))).filename()).c_str());
   if(StyledButton(L("Cancelar restauração","Cancel restore","Cancelar restauración"),ImVec2(0,34),false))fs::remove(pending,e);
  }else if(!game_backups_.empty()){
   ImGui::Spacing();
   game_backup_=std::clamp(game_backup_,0,int(game_backups_.size())-1);
   const auto preview=U8(game_backups_[size_t(game_backup_)].filename());
   graphics_options::Field(L("Backup","Backup","Copia"),300.f,ImGui::CalcTextSize(preview.c_str()).x+ImGui::GetFrameHeight()+ImGui::GetStyle().FramePadding.x*4);
   if(graphics_options::BeginList("##game-backup",preview.c_str())){
    for(int i=0;i<int(game_backups_.size());++i){const auto name=U8(game_backups_[size_t(i)].filename());if(ImGui::Selectable(name.c_str(),i==game_backup_))game_backup_=i;if(i==game_backup_)ImGui::SetItemDefaultFocus();}
    ImGui::EndCombo();}
   if(StyledButton(L("Restaurar ao abrir o jogo de novo","Restore at the next game start","Restaurar al abrir el juego de nuevo"),ImVec2(0,34),false)){
    try{const auto zip=game_backups_[size_t(game_backup_)];save_backup::Read(save_backup::ReadAll(zip));AtomicText(pending,U8(zip)+"\n");
     game_saves_note_=L("Feche o jogo e abra de novo para restaurar. O save atual fica guardado num backup antes.","Close the game and start it again to restore. The current save is kept in a backup first.","Cierra el juego y ábrelo de nuevo para restaurar. La partida actual se guarda antes en una copia.");}
    catch(const std::exception&){game_saves_note_=L("Este ZIP não é um backup de save do UFC3MONS ou está corrompido.","This ZIP is not a UFC3MONS save backup or it is damaged.","Este ZIP no es una copia de partida de UFC3MONS o está dañado.");}}
  }
  if(!game_saves_note_.empty()){ImGui::Spacing();Muted(game_saves_note_.c_str());}
  EndCard();
 }
 void GameMenu(ImGuiIO& io){
  if(!game_visible_)return;
  const ImGuiStyle previous=ImGui::GetStyle();
  LauncherStyle(ImGui::GetStyle());
  ImGui::GetStyle().ScrollbarSize=10;
  ImGui::GetStyle().FontScaleMain=std::clamp(std::min(io.DisplaySize.x/1100.f,io.DisplaySize.y/720.f),.82f,1.35f);
  ImGui::PushFont(FindLauncherFont("UFC3MONS Body"),20.f);
  io.ConfigFlags|=ImGuiConfigFlags_NavEnableKeyboard|ImGuiConfigFlags_NavEnableGamepad;
  static constexpr LauncherTabLabel tabs[]={
   {LauncherTab::Home,"Pausa","Pause","Pausa"},{LauncherTab::Graphics,"Gráficos","Graphics","Gráficos"},
   {LauncherTab::Cheats,"Cheats","Cheats","Trucos"},{LauncherTab::Trophies,"Troféus","Trophies","Trofeos"},
   {LauncherTab::Settings,"Controles","Controls","Controles"},{LauncherTab::Diagnostic,"Diagnóstico","Diagnostics","Diagnóstico"}};
  constexpr int count=int(std::size(tabs));
  bool back=false;int turn=0;
  const bool popup=ImGui::IsPopupOpen("",ImGuiPopupFlags_AnyPopupId|ImGuiPopupFlags_AnyPopupLevel);
  GamePad(io,back,turn);
  int current=0;for(int i=0;i<count;++i)if(tabs[i].tab==tab_)current=i;
  if(turn&&!popup){SelectTab(tabs[(current+turn+count)%count].tab);game_focus_=true;}
  SyncLanguage();
  SyncBinds();
  if(auto now=settings_.Text();now!=saved_){
   Guard([&]{settings_.Save(installation_.game);if(settings_.Text()!=now)CopySettings();saved_=settings_.Text();});
   rex::cvar::SetFlagByName("ufc_show_fps",settings_.fps?"true":"false");
   rex::cvar::SetFlagByName("ufc_trophy_notice",settings_.trophy_notice?"true":"false");
   rex::cvar::SetFlagByName("ufc_trophy_sound",settings_.trophy_sound?"true":"false");
   rex::cvar::SetFlagByName("ufc_trophy_xbox",settings_.trophy_xbox?"true":"false");
  }
  if(auto cheats=CheatsText(settings_);cheats!=saved_cheats_)Guard([&]{AtomicText(CheatsFile(),cheats);saved_cheats_=cheats;});

  ImGui::SetNextWindowPos(ImVec2(0,0),ImGuiCond_Always);ImGui::SetNextWindowSize(io.DisplaySize,ImGuiCond_Always);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding,0);ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,ImVec2(0,0));
  ImGui::PushStyleColor(ImGuiCol_WindowBg,ImVec4(.030f,.033f,.041f,.74f));
  ImGui::Begin("###ufc_game_menu",nullptr,ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoSavedSettings|ImGuiWindowFlags_NoScrollWithMouse);
  ImGui::PopStyleVar(2);
  auto* draw=ImGui::GetWindowDrawList();
  const float scale=ImGui::GetStyle().FontScaleMain,margin=16,gap=6,row=40*scale,bar=row+16,hints=46*scale,head=84*scale;
  const ImU32 text_colour=ImGui::GetColorU32(ImGuiCol_Text);

  LoadHeaderArt();
  if(logo_&&logo_h_>0&&logo_w_>0){
   const float h=56*scale,w=logo_w_*h/logo_h_,x=(io.DisplaySize.x-w)*.5f,y=(head-h)*.5f+4;
   draw->AddImage(reinterpret_cast<ImTextureID>(logo_.get()),ImVec2(x,y),ImVec2(x+w,y+h));
  }else{
   PushSize(2);const ImVec2 t=ImGui::CalcTextSize("UFC3MONS");
   draw->AddText(ImVec2((io.DisplaySize.x-t.x)*.5f,(head-t.y)*.5f),text_colour,"UFC3MONS");ImGui::PopFont();
  }

  const float panel=std::min(io.DisplaySize.x-2*margin,980*scale);
  const float bottom=io.DisplaySize.y-bar-hints;
  ImGui::SetCursorPos(ImVec2((io.DisplaySize.x-panel)*.5f,head));
  ImGui::BeginChild("GameMenuBody",ImVec2(panel,std::max(1.f,bottom-head)),ImGuiChildFlags_NavFlattened,ImGuiWindowFlags_NoBackground);
  // The page stays in the centre: across, also with a scrollbar, and down when it is shorter than the screen.
  const float page=page_height_[size_t(tab_)],room=ImGui::GetWindowHeight();
  if(ImGui::GetScrollMaxY()>0)ImGui::Indent(ImGui::GetStyle().ScrollbarSize);
  if(tab_!=LauncherTab::Home&&page<room)ImGui::SetCursorPosY((room-page)*.5f);
  const float top=ImGui::GetCursorPosY();
  ImGui::PushID(int(tab_));
  if(std::exchange(game_focus_,false)){ImGui::SetKeyboardFocusHere();ImGui::SetNavCursorVisible(true);}
  switch(tab_){
   case LauncherTab::Graphics:Video();HdSwitch();break;
   case LauncherTab::Cheats:Cheats();break;
   case LauncherTab::Trophies:Trophies();break;
   case LauncherTab::Settings:GameLanguage();BeginCard("InputCard",ImVec2(0,0));CardTitle(L("Teclado e controle","Keyboard and controller","Teclado y mando"),nullptr);Keyboard();EndCard();break;
   case LauncherTab::Diagnostic:GameSaves();Registro();break;
   default:PausePage();break;
  }
  page_height_[size_t(tab_)]=ImGui::GetCursorPosY()-top-ImGui::GetStyle().ItemSpacing.y;
  ImGui::PopID();
  ImGui::EndChild();

  // Under the page: what the buttons do, or what the player needs to know about a change.
  {
   const bool pending=game_hd_changed_||RestartText(settings_.Text())!=game_started_;
   const char* note=status_error_?status_.c_str():pending?L("Algumas mudanças só valem quando o jogo abrir de novo.","Some changes apply when the game opens again.","Algunos cambios valen cuando el juego se abra de nuevo."):nullptr;
   const char* confirm=L("Confirmar","Confirm","Confirmar");const char* leave=L("Voltar ao jogo","Back to the game","Volver al juego");
   const float y=bottom+hints*.5f,space=8*scale,apart=28*scale,high=ImGui::GetFontSize()*.5f;
   static float total=0;  // of the last frame
   float x=(io.DisplaySize.x-total)*.5f;const float start=x;
   const auto item=[&](GameButton button,const char* label){
    x+=GameButtonIcon(draw,x,y,button)+space;
    draw->AddText(ImVec2(x,y-high),text_colour,label);x+=ImGui::CalcTextSize(label).x+apart;
   };
   item(ConfirmButton,confirm);item(BackButton,leave);
   if(note){draw->AddText(ImVec2(x,y-high),IM_COL32(255,196,92,255),note);x+=ImGui::CalcTextSize(note).x+apart;}
   total=x-start-apart;
  }

  const float y=io.DisplaySize.y-bar;
  draw->AddRectFilled(ImVec2(0,y),io.DisplaySize,IM_COL32(16,17,21,255));
  draw->AddLine(ImVec2(0,y),ImVec2(io.DisplaySize.x,y),IM_COL32(40,43,50,255));
  const float edge=std::max(GameButtonIcon(draw,margin,y+8+row*.5f,PreviousButton),34*scale)+10;
  GameButtonIcon(draw,io.DisplaySize.x-margin-edge+10,y+8+row*.5f,NextButton);
  const float width=std::max(1.f,(io.DisplaySize.x-2*(margin+edge)-(count-1)*gap)/count);
  ImGui::PushItemFlag(ImGuiItemFlags_NoNav,true);  // the controller changes tabs with LB and RB
  for(int i=0;i<count;++i){
   ImGui::SetCursorScreenPos(ImVec2(margin+edge+i*(width+gap),y+8));ImGui::PushID(i);
   if(StyledButton(L(tabs[i].pt,tabs[i].en,tabs[i].es),ImVec2(width,row),tab_==tabs[i].tab)){SelectTab(tabs[i].tab);game_focus_=true;}
   ImGui::PopID();
  }
  ImGui::PopItemFlag();
  GameConfirm();
  ImGui::End();ImGui::PopStyleColor();
  ImGui::GetStyle()=previous;
  ImGui::PopFont();
  if(back&&!popup&&!ImGui::IsAnyItemActive())game_->close();
 }
 public:
 void OpenAsGameMenu(GameMenuHost host){
  game_=std::move(host);setup_open_=false;setup_first_=false;
  game_started_=RestartText(settings_.Text());
  tab_=LauncherTab::Home;
 }
 void ShowGameMenu(bool visible){
  game_visible_=visible;game_wait_release_=true;game_confirm_.clear();
  if(!visible)return;
  tab_=LauncherTab::Home;game_focus_=true;
  if(const char* test=std::getenv("UFC_TEST_MENU_TAB"))SelectTab(LauncherTab(std::clamp(std::atoi(test),0,7)));
  try{settings_.Load(installation_.game);CopySettings();saved_=settings_.Text();}catch(const std::exception& e){ShowError(e);status_error_=true;}
  game_icons_=-1;game_backups_read_=false;game_saves_note_.clear();
 }
 private:
