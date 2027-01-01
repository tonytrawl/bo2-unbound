// Included after the normal installer; the browser owns its controller/touch loop.
struct LocalPackageBrowserResult { int tab=-1,section=-1;bool exit=false;std::uint32_t held=0; };
LocalPackageBrowserResult openLocalPackages(Ui& ui,const GameInstall& install,bool contentAllowed){
 TouchBoundary boundary(ui);std::vector<SdPackageEntry> entries;std::string folder,notice;BatchSelection basket;
 std::size_t selected=0;int scroll=0;bool redraw=true;NavigationRepeat repeat;
 const ProgressCallback checking=[&](const std::string& title,const std::string& detail,int percent){ui.loading(title,detail,percent);};
 const auto browse=[&](const std::string& path){std::vector<SdPackageEntry> found;std::string error;if(!listSdPackages(path,found,error)){notice=error;redraw=true;return false;}folder=path;entries=std::move(found);selected=0;scroll=0;notice.clear();redraw=true;return true;};
 refreshLocalPackageRecovery();
 std::string initial=std::string(SdBrowseRoot)+(config::ghostsMode()?"/unbound-ghosts/packages":"/unbound/packages");
 if(localPackageRepairPending&&localPackageWarning.empty()){initial=localPackagePending.package.path.substr(0,localPackagePending.package.path.find_last_of('/'));basket.toggle(localPackagePending.package.path);}
 if(!browse(initial)&&!browse(SdBrowseRoot))notice="SD card unavailable. Insert it, then choose Refresh.";
 while(WHBProcIsRunning()){
  if(redraw){ui.localPackages(folder.empty()?SdBrowseRoot:folder,entries,selected,scroll,notice,localPackageRepairPending,basket.keys());redraw=false;}
  std::optional<TouchAction> touch;const auto input=readUiInput(ui,&touch);auto buttons=input.buttons|repeat.update(input.buttons,input.held,SDL_GetTicks());
  if(buttons&button::Plus)return {-1,-1,true};
  if(touch&&touch->kind==TouchActionKind::Sidebar)return {-1,touch->value,false};
  if(touch&&touch->kind==TouchActionKind::WorkshopTab&&touch->value>=0&&touch->value<int(WorkshopTab::CustomPackages))return {touch->value,-1,false};
  if(buttons&button::L)return {-1,2,false};
  if(buttons&button::Left)return {-1,2,false,input.held|button::Left};
  if(buttons&(button::B|button::Y)){
   if(!folder.empty()&&folder!=SdBrowseRoot)browse(folder.substr(0,folder.find_last_of('/')));else if(buttons&button::B)return {-1,2,false};continue;
  }
  if(buttons&button::X){browse(folder.empty()?SdBrowseRoot:folder);continue;}
  if(touch&&touch->kind==TouchActionKind::PackageEntry&&touch->value>=0&&std::size_t(touch->value)<entries.size()){selected=std::size_t(touch->value);buttons=button::A;redraw=true;}
  if(touch&&touch->kind==TouchActionKind::BatchReview)buttons=button::Minus;
  if(touch&&touch->kind==TouchActionKind::BatchClear){basket.clear();redraw=true;}
  if((buttons&button::Down)&&selected+1<entries.size()){++selected;redraw=true;}if((buttons&button::Up)&&selected){--selected;redraw=true;}
  const int top=234+int(selected)*66-scroll;if(top<234){scroll=std::max(0,scroll-(234-top));redraw=true;}if(top>576){scroll=std::min(std::max(0,int(entries.size())*66-408),scroll+top-576);redraw=true;}
  if((buttons&button::A)&&selected<entries.size()){
   const auto& entry=entries[selected];if(entry.directory){browse(entry.path);continue;}
   if(!basket.toggle(entry.path))notice="Select up to 64 ZIPs per batch.";else notice=std::to_string(basket.size())+" ZIPs selected. Press - to review.";redraw=true;
  }
  if((buttons&button::Minus)&&!basket.empty()){
   if(!contentAllowed||mapRepairPending||inheritedRepairGate.blocked()||recoveryStatus!=CoreRecoveryLoadStatus::Missing){waitModal(ui,"Finish the current installation","Update HQ or finish the existing game installation before starting a local ZIP batch.",true);redraw=true;continue;}
   if(localPackageRepairPending&&!localPackageWarning.empty()){waitModal(ui,"Local package recovery needs attention",localPackageWarning,true);redraw=true;continue;}
   std::vector<LocalPackageInfo> packages;std::vector<QuickUpdateRow> rows;std::vector<std::string> targets;std::string error;
   const auto paths=basket.keys();
   if(!runBackgroundOperation("Inspect selected ZIPs",checking,[&](const ProgressCallback& progress){
    for(std::size_t i=0;i<paths.size();++i){LocalPackageInfo info;if(progress)progress("Checking ZIP "+std::to_string(i+1)+" of "+std::to_string(paths.size()),paths[i],-1);if(!inspectLocalPackage(paths[i],install,info,error,progress))return false;targets.insert(targets.end(),info.destinations.begin(),info.destinations.end());info.destinations.clear();packages.push_back(std::move(info));}
    return validBatchDestinations(paths,targets,error);
   })){waitModal(ui,"ZIP batch could not be reviewed",error+"\n\nNo packages were installed.",true);redraw=true;continue;}
   if(localPackageRepairPending&&(packages.empty()||!sameLocalPackageTarget(localPackagePending,install)||!sameLocalPackageSource(localPackagePending,packages.front()))){waitModal(ui,"Resume the original package first","The first selected ZIP must be "+localPackagePending.package.path+" using the original game, storage and language.",true);redraw=true;continue;}
   for(std::size_t i=0;i<packages.size();++i){const auto& p=packages[i];const auto name=p.path.substr(p.path.find_last_of('/')+1);QuickUpdateRow row{std::to_string(i+1)+". "+name,std::to_string(p.updateFiles)+" game files",std::to_string(p.sdFiles)+" SD files","SD ZIP",p.compressedBytes};row.networkBytes=0;row.installSeconds=UpdateTimingHistory::seconds(p.updateBytes+p.sdBytes,0,2*1024*1024);rows.push_back(row);}
   if(!reviewBatch(ui,install,rows,"Install selected SD packages","ZIPs run in the order selected. Later ZIPs replace matching files. Source ZIPs and official release version numbers are kept.")){redraw=true;continue;}
   std::size_t completed=0;bool armed=false;
   for(const auto& info:packages){
    error.clear();armed=false;const auto journal=localPackageJournal(info,install);LocalPackagePending checked;if(!parseLocalPackageJournal(journal,checked,error))break;
    const auto beforeMutation=[&](std::string& failure){if(armed)return true;armed=writeTextFileAtomic(localPackageStatePath(),journal,failure);return armed;};
    const ProgressCallback installing=[&](const std::string& title,const std::string& detail,int percent){ui.installLoading("ZIP "+std::to_string(completed+1)+" of "+std::to_string(packages.size())+": "+title,detail,percent);};
    bool ok=installLocalPackage(info,install,error,installing,beforeMutation);if(ok)ok=writeTextFileAtomic(localPackageStatePath(),"",error);refreshLocalPackageRecovery();if(!ok)break;basket.erase(info.path);++completed;
   }
   if(completed==packages.size()){notice=std::to_string(completed)+" ZIPs installed.";waitModal(ui,"Custom packages installed",notice+"\n\nYour source ZIPs were kept on the SD card.");}
   else{lastSessionError=error;waitModal(ui,"ZIP batch stopped",std::to_string(completed)+" completed. Remaining ZIPs stay selected.\n\n"+error+(armed?"\n\nRetry the exact unfinished ZIP first before launching the game.":""),true);}
   redraw=true;
  }
  waitFrame(ui);
 }
 return {-1,-1,true};
}
