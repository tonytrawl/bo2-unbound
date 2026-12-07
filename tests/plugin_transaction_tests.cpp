#include "config.hpp"
#include "model.hpp"
#include "workshop_bundle.hpp"
#include "plugin_staging.hpp"
#include "plugin_recovery_phase.hpp"
#include <algorithm>
#include <cassert>
#include <cerrno>
#include <cctype>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <limits>
#include <sstream>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unordered_map>
#include <unordered_set>
#include <unistd.h>
using namespace unbound;
namespace fs=std::filesystem;
using ProgressCallback=std::function<void(const std::string&,const std::string&,int)>;
using FSAClientHandle=int;
constexpr int FS_ERROR_OK=0;
unsigned flushes=0,failFlush=0;bool batchSupported=true;int clients=0;
int FSAInit(){return 0;} int FSAAddClient(void*){return ++clients;}
int FSADelClient(int){--clients;return 0;} int Mocha_UnlockFSClientEx(int){return 0;}
int FSAFlushVolume(int,const char*){++flushes;return (!batchSupported||flushes==failFlush)?-1:0;}
struct EtaState {void reset(){}void observe(unsigned long long,unsigned){}bool shouldRender(int,unsigned){return true;}std::string remaining(unsigned long long,unsigned long long,unsigned){return "Test ETA";}};
struct FileIoContext {
    bool ready()const{return true;}
    bool prepareDirectory(const std::string& path){std::error_code error;fs::create_directories(path,error);return !error;}
    std::string directoryError()const{return "Fixture directory preparation failed";}
};
std::string read(const std::string& path){std::ifstream f(path,std::ios::binary);assert(f);return {std::istreambuf_iterator<char>(f),{}};}
bool exists(const std::string& path){struct stat st{};return stat(path.c_str(),&st)==0;}
std::string lowerValue(std::string value){std::transform(value.begin(),value.end(),value.begin(),[](unsigned char c){return std::tolower(c);});return value;}
std::string parentPath(const std::string& path){return fs::path(path).parent_path().string();}
bool readTextFile(const std::string& path,std::string& output,std::size_t maximum){
    if(!exists(path)||fs::file_size(path)>maximum)return false;
    output=read(path);return true;
}
bool writeTextFileAtomic(const std::string& path,const std::string& text,std::string& error){
    fs::create_directories(fs::path(path).parent_path());auto* f=std::fopen((path+".unbound-new").c_str(),"wb");
    if(!f){error="Fixture open failure";return false;}
    bool ok=std::fwrite(text.data(),1,text.size(),f)==text.size();if(std::fflush(f)!=0)ok=false;if(fsync(fileno(f))!=0)ok=false;if(std::fclose(f)!=0)ok=false;
    if(!ok||std::rename((path+".unbound-new").c_str(),path.c_str())!=0){error="Fixture atomic commit failure";return false;}return true;
}
bool recoverAtomicTextFile(const std::string& path){
    if(!exists(path)&&exists(path+".unbound-old"))if(std::rename((path+".unbound-old").c_str(),path.c_str())!=0)return false;
    if(exists(path)&&exists(path+".unbound-old"))std::remove((path+".unbound-old").c_str());
    if(exists(path+".unbound-new"))std::remove((path+".unbound-new").c_str());
    return true;
}
bool hasSpaceFor(const std::string&,unsigned long long,std::string&){return true;}
void appendPerformanceLog(const char*,bool,const std::string&){}
#include "plugin_transaction_impl.inc"
struct Fixture {
    fs::path original=fs::current_path(),root;
    WorkshopPlugin plugin;PluginRelease latest,old;
    Fixture(){
        char name[]="/tmp/hq-plugin-fixture-XXXXXX";auto* path=mkdtemp(name);assert(path);root=path;fs::current_path(root);
        plugin.key="STARPAD";plugin.name="Fixture";plugin.appBundle=true;
        plugin.managedPaths={"wiiu/apps/AchievementCentreGX2.wuhb","wiiu/environments/aroma/plugins/AchievementPlugin.wps","wiiu/achievements/lists/game.txt","wiiu/achievements/popup/icons/test.tex"};
        latest.pluginKey=plugin.key;latest.revision=8;latest.version="0.2.0";latest.downloadUrl="https://example.test/plugin.zip";
        int code=0;auto* zip=zip_open("package.zip",ZIP_CREATE|ZIP_TRUNCATE,&code);assert(zip);
        const std::string payload="new verified payload";
        for(const auto& path:plugin.managedPaths){
            auto* source=zip_source_buffer(zip,payload.data(),payload.size(),0);assert(source);const auto index=zip_file_add(zip,path.c_str(),source,0);assert(index>=0&&zip_set_file_compression(zip,index,ZIP_CM_STORE,0)==0);
            Sha256 hash;hash.update(payload.data(),payload.size());latest.files.push_back({path,hash.finish(),payload.size()});
        }
        assert(zip_close(zip)==0);latest.compressedBytes=fs::file_size("package.zip");assert(sha256File("package.zip",latest.sha256));
        std::sort(latest.files.begin(),latest.files.end(),[](const auto& a,const auto& b){return a.archivePath<b.archivePath;});
        old=latest;old.revision=7;old.version="0.1.0";
        for(auto& file:old.files){const std::string data="old";Sha256 hash;hash.update(data.data(),data.size());file.sha256=hash.finish();file.bytes=data.size();}
        for(const auto& path:plugin.managedPaths){auto target=pluginTargetPath(path);fs::create_directories(fs::path(target).parent_path());std::ofstream(target)<<"old";}
        std::string error;assert(writeTextFileAtomic(pluginReceiptPath(plugin),serializePluginRelease(old),error));
        std::ofstream("fs:/vol/external01/wiiu/achievements/user-progress.txt")<<"DO NOT TOUCH";
        flushes=0;failFlush=0;batchSupported=true;
    }
    void allOld(){for(const auto& path:plugin.managedPaths)assert(read(pluginTargetPath(path))=="old");}
    void allNew(){for(const auto& path:plugin.managedPaths)assert(read(pluginTargetPath(path))=="new verified payload");}
    void clean(){for(const auto& path:plugin.managedPaths){assert(!exists(pluginTargetPath(path)+".unbound-old"));assert(!exists(pluginTargetPath(path)+".unbound-new"));}assert(!exists(pluginTransactionPath(plugin)));assert(read("fs:/vol/external01/wiiu/achievements/user-progress.txt")=="DO NOT TOUCH");assert(clients==0&&fake_sdl::noHandles());}
    ~Fixture(){fs::current_path(original);fs::remove_all(root);}
};
void regressions(){
    {Fixture f;std::string error;std::vector<std::string> stages;
        assert(installPluginArchiveImpl("package.zip",f.plugin,f.latest,true,error,[&](const auto& stage,const auto&,int){stages.push_back(stage);}));
        f.allNew();f.clean();assert(std::find(stages.begin(),stages.end(),"Activating verified files")!=stages.end());
        PluginInstallStatus status;std::string warning;assert(inspectPluginInstallImpl(f.plugin,&f.latest,status,warning,true,{}));assert(status.presence==PluginPresence::Managed&&status.installedRevision==8);
    }
    {Fixture f;std::string error;std::remove(pluginReceiptPath(f.plugin).c_str());assert(!installPluginArchiveImpl("package.zip",f.plugin,f.latest,false,error,{}));f.allOld();f.clean();}
    {Fixture f;std::string error;std::fstream archive("package.zip",std::ios::in|std::ios::out|std::ios::binary);
        unsigned char header[30]{};archive.read(reinterpret_cast<char*>(header),30);assert(archive&&header[0]=='P'&&header[1]=='K');
        const auto offset=30+unsigned(header[26])+(unsigned(header[27])<<8)+unsigned(header[28])+(unsigned(header[29])<<8);
        archive.seekg(offset);char byte=0;archive.get(byte);archive.seekp(offset);archive.put(char(byte^0x10));archive.close();
        assert(sha256File("package.zip",f.latest.sha256));
        assert(!installPluginArchiveImpl("package.zip",f.plugin,f.latest,true,error,{}));f.allOld();f.clean();}
    {Fixture f;std::string error;f.latest.files[2].sha256=std::string(64,'a');assert(!installPluginArchiveImpl("package.zip",f.plugin,f.latest,true,error,{}));f.allOld();f.clean();}
    {Fixture f;std::string error;failFlush=2;assert(!installPluginArchiveImpl("package.zip",f.plugin,f.latest,true,error,{}));f.allOld();f.clean();}
    {Fixture f;std::string error;failFlush=5;assert(!installPluginArchiveImpl("package.zip",f.plugin,f.latest,true,error,{}));f.allNew();assert(exists(pluginTransactionPath(f.plugin)));
        PluginInstallStatus status;std::string warning;assert(!inspectPluginInstallImpl(f.plugin,&f.latest,status,warning,false,{}));assert(exists(pluginTransactionPath(f.plugin)));
        failFlush=0;assert(recoverPluginTransaction(f.plugin,error));f.allNew();f.clean();}
    {Fixture f;std::string error;batchSupported=false;assert(installPluginArchiveImpl("package.zip",f.plugin,f.latest,true,error,{}));f.allNew();f.clean();}
    for(const auto& crash:std::vector<std::pair<std::string,int>>{{"Saving staged files",-1},{"Preserving previous files",1},{"Activating verified files",1},{"Verifying installed files",-1},{"Cleaning up installation",1}}){
        Fixture f;auto child=fork();assert(child>=0);
        if(!child){std::string error;installPluginArchiveImpl("package.zip",f.plugin,f.latest,true,error,[&](const std::string& stage,const std::string& detail,int){
            if(stage==crash.first&&(crash.second<0||std::stoi(detail)==crash.second))_exit(77);
        });_exit(1);}
        int status=0;assert(waitpid(child,&status,0)==child&&WIFEXITED(status)&&WEXITSTATUS(status)==77);
        std::string error;assert(recoverPluginTransaction(f.plugin,error));
        if(crash.first=="Cleaning up installation")f.allNew();else f.allOld();f.clean();
    }
    {Fixture f;std::string error;std::string journal="# UNBOUND_PLUGIN_TRANSACTION_V1\nREVISION|8\n";
        assert(writeTextFileAtomic(pluginPreinstallReceiptPath(f.plugin),serializePluginRelease(f.old),error));
        for(std::size_t i=0;i<f.plugin.managedPaths.size();++i){const auto& path=f.plugin.managedPaths[i];journal+="FILE|"+path+"|1\n";const auto target=pluginTargetPath(path);std::ofstream(target+".unbound-new")<<"new verified payload";if(i<2)assert(std::rename(target.c_str(),(target+".unbound-old").c_str())==0);}
        assert(writeTextFileAtomic(pluginTransactionPath(f.plugin),journal,error));assert(recoverPluginTransaction(f.plugin,error));f.allOld();f.clean();}
    {Fixture f;std::string error;std::unordered_map<std::string,bool> existed;std::uint64_t revision=0;std::string journal="# UNBOUND_PLUGIN_TRANSACTION_V2\nREVISION|8\n";for(const auto& path:f.plugin.managedPaths)journal+="FILE|"+path+"|1\n";
        assert(!parsePluginJournal(f.plugin,journal,revision,existed,error));f.allOld();f.clean();}
    {Fixture f;std::string error;std::string journal="# UNBOUND_PLUGIN_TRANSACTION_V2\nREVISION|8\nPHASE|ACTIVATING\n";
        for(const auto& path:f.plugin.managedPaths)journal+="FILE|"+path+"|1\n";
        assert(writeTextFileAtomic(pluginTransactionPath(f.plugin),journal,error));
        assert(!recoverPluginTransaction(f.plugin,error));f.allOld();assert(exists(pluginTransactionPath(f.plugin)));
        std::remove(pluginTransactionPath(f.plugin).c_str());f.clean();}
    std::cout<<"Production plugin transaction: two-worker staging/readback, activation progress, hash failure, flush failure, receipt checkpoint, readonly failure inspection, fallback sync, power loss at every phase, legacy r68 journals and unrelated-user-file preservation passed\n";
}
void changingStarPadFiles(){
    Fixture f;f.plugin.releaseFeedUrl="https://raw.githubusercontent.com/tonytrawl/bo2-unbound/main/workshop-starpad-release.txt";
    const auto oldPaths=f.plugin.managedPaths;
    // The bundled catalog can be older than both installed and incoming files.
    f.plugin.managedPaths.resize(2);
    const auto update=[&](const std::vector<std::string>& paths,std::uint64_t revision){
        int code=0;auto* archive=zip_open("dynamic.zip",ZIP_CREATE|ZIP_TRUNCATE,&code);assert(archive);
        PluginRelease release=f.latest;release.revision=revision;release.files.clear();
        const std::string payload="release "+std::to_string(revision);
        for(const auto& path:paths){
            auto* input=zip_source_buffer(archive,payload.data(),payload.size(),0);assert(input);
            assert(zip_file_add(archive,path.c_str(),input,0)>=0);
            Sha256 hash;hash.update(payload.data(),payload.size());release.files.push_back({path,hash.finish(),payload.size()});
        }
        assert(zip_close(archive)==0);release.compressedBytes=fs::file_size("dynamic.zip");assert(sha256File("dynamic.zip",release.sha256));
        std::sort(release.files.begin(),release.files.end(),[](const auto& a,const auto& b){return a.archivePath<b.archivePath;});
        std::string error;assert(installPluginArchiveImpl("dynamic.zip",f.plugin,release,false,error,{}));
        PluginInstallStatus status;std::string warning;assert(inspectPluginInstallImpl(f.plugin,&release,status,warning,true,{}));
        assert(status.presence==PluginPresence::Managed&&status.installedRevision==revision);
        for(const auto& file:release.files)assert(read(pluginTargetPath(file.archivePath))==payload);
        assert(read("fs:/vol/external01/wiiu/achievements/user-progress.txt")=="DO NOT TOUCH");
    };
    auto paths=f.plugin.managedPaths;paths.push_back("wiiu/achievements/lists/achievements.json");
    paths.push_back("wiiu/achievements/popup/icons/game.pak");update(paths,8);
    paths.push_back("wiiu/achievements/popup/extra.tex");update(paths,9);
    paths.resize(3);update(paths,10);
    for(const auto& path:oldPaths)if(std::find(paths.begin(),paths.end(),path)==paths.end())assert(read(pluginTargetPath(path))=="old");
    assert(!exists(pluginTransactionPath(f.plugin)));f.clean();
    std::cout<<"StarPad release-driven grow/shrink/file-format upgrades preserve old assets and user progress\n";
}
void changingStarPadRecovery(){
    Fixture f;f.plugin.releaseFeedUrl="https://raw.githubusercontent.com/tonytrawl/bo2-unbound/main/workshop-starpad-release.txt";
    std::string error;
    assert(writeTextFileAtomic(pluginPreinstallReceiptPath(f.plugin),serializePluginRelease(f.old),error));
    std::string journal="# UNBOUND_PLUGIN_TRANSACTION_V2\nREVISION|8\nPHASE|STAGING\n";
    for(const auto& path:f.plugin.managedPaths){journal+="FILE|"+path+"|1\n";std::ofstream(pluginTargetPath(path)+".unbound-new")<<"partial";}
    assert(writeTextFileAtomic(pluginTransactionPath(f.plugin),journal,error));
    f.plugin.managedPaths.resize(2);assert(recoverPluginTransaction(f.plugin,error));
    for(const auto& file:f.old.files){assert(read(pluginTargetPath(file.archivePath))=="old");assert(!exists(pluginTargetPath(file.archivePath)+".unbound-new"));}
    assert(!exists(pluginTransactionPath(f.plugin)));f.clean();
    std::cout<<"StarPad recovery follows saved journal paths after catalog counts change\n";
}
void catalogPresence(){
    {Fixture f;PluginInstallStatus status;std::string warning;
        assert(inspectWorkshopPluginPresence(f.plugin,status,warning));
        assert(status.presence==PluginPresence::Managed&&status.installedVersion=="0.1.0"&&status.installedRevision==7);
        // Overview stays bounded to launch files instead of reading thousands of assets.
        std::remove(pluginTargetPath("wiiu/achievements/popup/icons/test.tex").c_str());
        assert(inspectWorkshopPluginPresence(f.plugin,status,warning)&&status.presence==PluginPresence::Managed);
        assert(inspectPluginInstallImpl(f.plugin,nullptr,status,warning,false,{})&&status.presence==PluginPresence::Damaged);
    }
    {Fixture f;PluginInstallStatus status;std::string warning;
        std::remove(pluginReceiptPath(f.plugin).c_str());
        assert(inspectWorkshopPluginPresence(f.plugin,status,warning)&&status.presence==PluginPresence::Unmanaged);
        std::remove(pluginTargetPath("wiiu/apps/AchievementCentreGX2.wuhb").c_str());
        std::remove(pluginTargetPath("wiiu/environments/aroma/plugins/AchievementPlugin.wps").c_str());
        assert(inspectWorkshopPluginPresence(f.plugin,status,warning)&&status.presence==PluginPresence::NotInstalled);
    }
    {Fixture f;PluginInstallStatus status;std::string warning;
        std::remove(pluginTargetPath("wiiu/environments/aroma/plugins/AchievementPlugin.wps").c_str());
        assert(inspectWorkshopPluginPresence(f.plugin,status,warning)&&status.presence==PluginPresence::Damaged&&status.repairable);
    }
    {Fixture f;PluginInstallStatus status;std::string warning,error;
        assert(writeTextFileAtomic(pluginTransactionPath(f.plugin),"unfinished transaction",error));
        const auto stage=pluginTargetPath(f.plugin.managedPaths.front())+".unbound-new";std::ofstream(stage)<<"saved partial";
        assert(!inspectWorkshopPluginPresence(f.plugin,status,warning)&&status.presence==PluginPresence::Damaged&&status.installedRevision==7);
        assert(read(pluginTransactionPath(f.plugin))=="unfinished transaction"&&read(stage)=="saved partial");f.allOld();
    }
    {Fixture f;PluginInstallStatus status;std::string warning;
        f.plugin.appBundle=false;f.plugin.key="PLUGIN";f.plugin.managedPaths={"wiiu/environments/aroma/plugins/AchievementPlugin.wps"};
        assert(inspectWorkshopPluginPresence(f.plugin,status,warning)&&status.presence==PluginPresence::Unmanaged);
    }
    std::cout<<"Workshop presence: installed apps/plugins visible without opening details, manual installs, missing launch files, bounded asset IO and read-only recovery states passed\n";
}
int main(int argc,char** argv){
    assert(argc==1||argc==2);
    if(argc==1){catalogPresence();regressions();changingStarPadFiles();changingStarPadRecovery();return 0;}
    const auto archive=fs::absolute(argv[1]);const auto catalog=read("content/catalogs/starpad-catalog.txt"),feed=read("content/catalogs/starpad-release.txt");
    auto plugins=parsePluginCatalog(catalog);assert(plugins.size()==1);PluginRelease release;assert(parsePluginRelease(feed,plugins[0],release));
    char name[]="/tmp/hq-starpad-real-XXXXXX";auto* temp=mkdtemp(name);assert(temp);const auto original=fs::current_path();
    fs::path backing;
    if(const char* storage=std::getenv("STARPAD_TEST_STORAGE")){
        std::string pattern=std::string(storage)+"/starpad-payload-XXXXXX";std::vector<char> writable(pattern.begin(),pattern.end());writable.push_back(0);
        auto* made=mkdtemp(writable.data());assert(made);backing=fs::absolute(made);
        assert(backing.parent_path()==fs::canonical(storage));fs::create_directory_symlink(backing,fs::path(temp)/"fs:");
    }
    fs::current_path(temp);
    const auto start=SDL_GetTicks64();std::string error;
    assert(installPluginArchiveImpl(archive.string(),plugins[0],release,false,error,{}));
    PluginInstallStatus status;std::string warning;assert(inspectPluginInstallImpl(plugins[0],&release,status,warning,true,{}));assert(status.presence==PluginPresence::Managed&&status.installedRevision==release.revision);
    std::cout<<"Real StarPad ZIP: all "<<release.files.size()<<" files installed and readback-verified by production transaction in "<<(SDL_GetTicks64()-start)<<" ms on the native test host; unrelated game paths were not used\n";
    fs::current_path(original);fs::remove_all(temp);if(!backing.empty())fs::remove_all(backing);assert(clients==0&&fake_sdl::noHandles());
}
