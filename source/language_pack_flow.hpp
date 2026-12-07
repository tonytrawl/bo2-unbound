std::string languagePackageStatus;
// Automatic translations use the existing verified package downloader and map
// transaction, with locale-only payload routing and separate completion stamps.
bool readLanguageCached(const std::string& url,const std::string& path,std::string& text,
                        const std::function<bool(const std::string&,std::string&)>& parse,std::string& notice){
    std::string error,remote;
    if(downloadText(url,remote,error)&&parse(remote,error)){
        std::string saved;
        if(!readTextFile(path,saved,config::MaxManifestBytes)||saved!=remote){std::string cacheError;if(!writeTextFileAtomic(path,remote,cacheError))appendWarning(notice,"Language catalog could not be cached: "+cacheError);}
        text=std::move(remote);return true;
    }
    if(readTextFile(path,text,config::MaxManifestBytes)&&parse(text,error)){
        appendWarning(notice,"Using saved language package information.");return true;
    }
    appendWarning(notice,"Language package check unavailable: "+error);return false;
}

bool syncLanguagePacks(Ui& ui,const GameInstall& install,const std::set<std::string>& changed,std::string& notice){
    notice.clear();
    if(!mapPackTargetReady(install)||repairNeeded())return true;
    std::string marker,error;
    if(!readInstallState(install.update.root+"/"+config::VersionRelativePath,marker,error)){
        notice="Language check: "+error;return true;
    }
    const auto core=coreMarkerVersion(marker);if(!languageVersion(core))return true;
    const auto cacheRoot=std::string(config::gameCacheRoot());
    std::vector<LanguageListing> languages;std::string catalog;
    ui.loading("Checking language packages","Looking for "+install.languageFolder+" translations...",-1);
    if(!readLanguageCached(config::gameLanguageCatalogUrl(),cacheRoot+"/languages.txt",catalog,
        [&](const std::string& t,std::string& e){return parseLanguageCatalog(t,languages,e);},notice))return true;
    const auto language=std::find_if(languages.begin(),languages.end(),[&](const auto& l){return l.folder==install.languageFolder;});
    if(language==languages.end())return true;
    std::vector<LanguagePackage> packages;std::string manifest;
    if(!readLanguageCached(language->url,cacheRoot+"/language-"+language->folder+".txt",manifest,
        [&](const std::string& t,std::string& e){return parseLanguagePackages(t,language->folder,packages,e);},notice))return true;
    LanguageInventory inventory{{"core",core}};
    std::set<std::string> dependencies;
    for(const auto& package:packages)for(const auto& requirement:package.requiresContent)if(requirement.id!="core")dependencies.insert(requirement.id);
    for(const auto& id:dependencies){
        error.clear();const auto version=installedMapVersion(install,marker,id,error);
        if(!error.empty()){notice="Language check: "+error;return true;}
        if(!version.empty())inventory[id]=version;
    }
    std::vector<MapJob> jobs;
    std::vector<std::pair<std::string,std::string>> intents;
    for(const auto& package:packages){
        const auto id=languageManagedId(install.languageFolder,package);
        if(!languagePackageEligible(package,inventory))continue;
        error.clear();const auto version=installedMapVersion(install,marker,id,error);
        if(!error.empty()){notice="Language check: "+error;return true;}
        std::string stamp;
        if(!readInstallState(languageStatePath(install,id,".applied.txt"),stamp,error)){notice="Language check: "+error;return true;}
        if(!languageNeedsApply(package,install,inventory,version,stamp,changed,error)){
            if(!error.empty())appendWarning(notice,error);
            continue;
        }
        jobs.push_back({id,language->name+": "+package.name,package.release});
        intents.push_back({languageStatePath(install,id,".intent.txt"),languageAppliedStamp(package,install,inventory)});
    }
    if(jobs.empty())return true;
    for(const auto& intent:intents)if(!writeTextFileAtomic(intent.first,intent.second,error)){notice="Language update could not be prepared: "+error;return true;}
    downloadWasCancelled=false;
    if(!installMapJobs(ui,install,jobs,error,true)){
        notice=downloadWasCancelled?"Language download paused. HQ will check again next time.":"Language installation stopped: "+error;
        lastSessionError=notice;return false;
    }
    appendWarning(notice,language->name+" language packages are up to date.");
    return true;
}
std::set<std::string> changedContentIds(const std::vector<MapJob>& jobs,bool coreChanged=false){
    std::set<std::string> ids;if(coreChanged)ids.insert("core");for(const auto& job:jobs)if(!languageManagedId(job.id))ids.insert(job.id);return ids;
}
