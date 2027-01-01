// Included after the normal installers. Reuses their integrity checks, recovery
// journals and bounded prefetch; only one package writes game files at a time.
#ifndef HQ_BATCH_FLOW_TEST
bool reviewBatch(Ui& ui,const GameInstall& install,const std::vector<QuickUpdateRow>& rows,const std::string& title,const std::string& note){
 TouchBoundary boundary(ui);int scroll=0;bool redraw=true;TouchScroll swipe;NavigationRepeat nav;
 while(WHBProcIsRunning()){
  if(redraw){ui.batchReview(install,rows,title,note,scroll);redraw=false;}
  const auto input=readUiInput(ui);const auto b=input.buttons|nav.update(input.buttons,input.held,SDL_GetTicks());
  if(b&(button::B|button::Plus))return false;
  if(b&button::A)return true;
  if(input.buttons||input.held)swipe.reset();else if(swipe.update(input.touch,SDL_GetTicks(),quickUpdateMaximumScroll(rows.size()),scroll,{164,247,952,229})){ui.cancelTouchGesture();redraw=true;}
  const int next=std::clamp(scroll+((b&button::Down)?88:(b&button::Up)?-88:0),0,quickUpdateMaximumScroll(rows.size()));
  if(next!=scroll){scroll=next;redraw=true;}waitFrame(ui);
 }return false;
}
#endif
bool runWorkshopBatch(Ui& ui,GameInstall& install,std::vector<PluginRuntime>& plugins,BatchSelection& selected,bool contentAllowed){
 if(selected.empty())return false;
 if(!contentAllowed||repairNeeded()||recoveryStatus!=CoreRecoveryLoadStatus::Missing){waitModal(ui,"Finish the current installation","Update HQ or finish the saved installation before starting the selected items.",true);return false;}
 std::vector<MapJob> maps;std::vector<std::size_t> apps;std::vector<QuickUpdateRow> rows;std::string error;
 bool replaceManual=false;
 for(const auto& key:selected.keys()){
  if(key.rfind("plugin:",0)==0){
   auto found=std::find_if(plugins.begin(),plugins.end(),[&](const auto& p){return "plugin:"+p.plugin.key==key;});
   if(found==plugins.end()){error="A selected app is no longer in the catalog. Clear or refresh the selection.";break;}
   refreshPluginRuntime(ui,*found,-1,true);
   if(!found->releaseReady||(found->status.presence==PluginPresence::Damaged&&!found->status.repairable)){error=found->plugin.name+": "+found->feedStatus;break;}
   if(found->status.presence==PluginPresence::Managed&&found->status.installedRevision>found->release.revision){error=found->plugin.name+" has a newer version installed. HQ will keep it.";break;}
   replaceManual=replaceManual||found->status.presence==PluginPresence::Unmanaged;
   apps.push_back(std::size_t(found-plugins.begin()));
   rows.push_back({found->plugin.name,found->status.installedVersion,found->release.version,"App / plugin",found->release.compressedBytes});
  }else{
   const auto tab=key.rfind("mod-",0)==0?WorkshopTab::Mods:WorkshopTab::CustomMaps;loadWorkshopContent(ui,tab);refreshWorkshopContentVersions(install,tab);auto& c=workshopContentCatalog(tab);
   auto found=std::find_if(c.items.begin(),c.items.end(),[&](const auto& p){return p.id==key;});
   if(found==c.items.end()){error="A selected item is no longer in the catalog. Clear or refresh the selection.";break;}
   const auto index=std::size_t(found-c.items.begin());const auto version=c.versions[index];const auto* release=mapPackRelease(*found,version,version==found->full.version);
   if(!release){error=found->name+" has a newer version installed. HQ will keep it.";break;}
   maps.push_back({found->id,found->name,*release});
   rows.push_back({found->name,version.empty()?"Not installed":version,release->version,version==found->full.version?"Reinstall":"Verified package",release->compressedBytes});
  }
 }
 if(!maps.empty()&&(!mapPackTargetReady(install)||install.modVersion.empty()||install.modVersion=="Not installed"||(!sdCoreVersion.empty()&&compareVersions(install.modVersion,sdCoreVersion)<0)))error="Install the compatible Core on your game's USB / internal update before adding maps or mods.";
 if(!error.empty()){waitModal(ui,"Selection needs attention",error+"\n\nNothing in this batch was installed.",true);return false;}
 for(auto& row:rows){row.networkBytes=row.bytes;row.downloadSeconds=UpdateTimingHistory::seconds(row.bytes,0,1024*1024);row.installSeconds=UpdateTimingHistory::seconds(row.bytes,0,2*1024*1024);}
 const auto note=replaceManual?std::string("Manual app/plugin files will be backed up, replaced and managed by HQ. Maps/mods install first; language files follow. Restart Aroma after apps/plugins."):std::string("Maps and mods install first; language files follow.")+(apps.empty()?"":" Apps/plugins require a full console restart.");
 if(!reviewBatch(ui,install,rows,"Install selected Workshop items",note))return false;
 downloadWasCancelled=false;std::set<std::string> changed;
 {ContentPrefetchScope prefetch(ui,{},maps,false);
  for(std::size_t i=0;i<maps.size();++i){const auto& job=maps[i];if(!installMapJobs(ui,install,{job},error,true)){if(error.empty())error=downloadWasCancelled?"Download paused safely.":"Installation stopped.";break;}selected.erase(job.id);changed.insert(job.id);}
 }
 if(error.empty()&&!changed.empty()){std::string languageNotice;if(!syncLanguagePacks(ui,install,changed,languageNotice))error=languageNotice.empty()?"Language installation did not finish. Resume it before continuing.":languageNotice;}
 if(error.empty())for(const auto index:apps){auto& app=plugins[index];if(!downloadAndInstallPlugin(ui,app,app.status.presence==PluginPresence::Unmanaged,error))break;selected.erase("plugin:"+app.plugin.key);}
 if(!error.empty()||downloadWasCancelled){lastSessionError=error;waitModal(ui,downloadWasCancelled?"Batch paused":"Batch stopped",(error.empty()?"Download paused safely.":error)+"\n\nCompleted items were kept. Remaining items stay selected. Finish any saved repair before continuing.",!downloadWasCancelled);return false;}
 waitModal(ui,"Selected items installed",std::to_string(rows.size())+" items installed. Your other content was kept."+(apps.empty()?std::string{}:"\n\nFully restart the console/Aroma before using the updated apps/plugins."));return true;
}
