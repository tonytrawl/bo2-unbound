// Production map transaction and language invalidation, hosted with native IO.
// Volume mounting/link creation are console-only and intentionally stubbed.
#include "language_packs.hpp"
#include "package_layout.hpp"
#include "buffered_zip.hpp"
#include "install_stream.hpp"
#include <cassert>
#include <cerrno>
#include <cstdio>
#include <dirent.h>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <sys/stat.h>
#include <unordered_set>
#include <unistd.h>
using namespace unbound;
namespace fs=std::filesystem;
using ProgressCallback=std::function<void(const std::string&,const std::string&,int)>;
using InstallCommit=std::function<bool(std::string&)>;
using Mapper=bool(*)(const std::string&,std::string&,std::string&,void*);
std::string read(const std::string& path){std::ifstream in(path,std::ios::binary);return {std::istreambuf_iterator<char>(in),{}};}
bool readTextFile(const std::string& path,std::string& text,std::size_t maximum){if(!fs::is_regular_file(path)||fs::file_size(path)>maximum)return false;text=read(path);return true;}
bool readInstallState(const std::string& path,std::string& text,std::string&){text=read(path);return true;}
bool writeTextFileAtomic(const std::string& path,const std::string& text,std::string& error){
    if(!fs::path(path).parent_path().empty())fs::create_directories(fs::path(path).parent_path());
    std::ofstream out(path+".new",std::ios::binary);out<<text;out.close();
    if(!out||std::rename((path+".new").c_str(),path.c_str())){error="Fixture write failed";return false;}return true;
}
bool ensureDirectory(const std::string& path){std::error_code error;fs::create_directories(path,error);return !error;}
bool revalidateInstallDestination(const GameInstall& install,std::string&,bool){return install.destinationReady;}
std::string lowerValue(std::string value){std::transform(value.begin(),value.end(),value.begin(),[](unsigned char c){return char(std::tolower(c));});return value;}
bool coreMapper(const std::string& name,std::string& target,std::string& logical,void* opaque){
    const auto& install=*static_cast<GameInstall*>(opaque);const auto route=packageRoute(name,install.languageFolder);
    target=packageDestination(route,install,config::activeGame);logical=route.logical;return !target.empty();
}
bool extractArchive(const std::string& archive,Mapper mapper,void* context,std::string& error,const ProgressCallback&,
                    const InstallCommit& commit={},const InstallCommit& beforeWrite={},const InstallCommit& beforeMutation={},const GameInstall* =nullptr){
    BufferedZipReader reader;if(!reader.open(archive.c_str()))return false;auto* zip=reader.get();
    struct Entry{zip_uint64_t index,bytes;std::string target;bool directory;};std::vector<Entry> plan;
    for(zip_uint64_t i=0;i<static_cast<zip_uint64_t>(zip_get_num_entries(zip,0));++i){
        zip_stat_t entry{};if(zip_stat_index(zip,i,0,&entry))return false;std::string name=entry.name;
        const bool directory=name.ends_with('/');if(directory)name.pop_back();
        if(!safeRelativePath(name))return false;
        if(directory&&(name=="update"||name=="update/content"||name=="sd"))continue;
        std::string target,logical;if(!mapper(name,target,logical,context)){error="Unsupported path";return false;}
        plan.push_back({i,entry.size,target,directory});
    }
    if(beforeWrite&&!beforeWrite(error))return false;
    if(beforeMutation&&!beforeMutation(error))return false;
    AlignedIoBuffer buffer;
    for(const auto& entry:plan){
        if(entry.directory){fs::create_directories(entry.target);continue;}
        fs::create_directories(fs::path(entry.target).parent_path());auto* input=zip_fopen_index(zip,entry.index,0);assert(input);
        const auto stage=entry.target+".unbound-new";auto* output=std::fopen(stage.c_str(),"wb");assert(output);OperationMetrics metrics;
        const auto result=streamInstallEntry(entry.bytes,buffer.data(),buffer.size(),[&](char* data,std::size_t n){return zip_fread(input,data,n);},[&](const char* data,std::size_t n){return std::fwrite(data,1,n,output);},[](std::size_t){},metrics);
        const bool closed=zip_fclose(input)==0;const bool saved=std::fclose(output)==0;
        if(result!=InstallStreamResult::Success||!closed||!saved){error="CRC/read failure";std::remove(stage.c_str());return false;}
        if(!commitInstallReplacement(stage,entry.target,error))return false;
    }
    return reader.close()&&(!commit||commit(error));
}
#include "language_transaction_impl.inc"
void archive(const std::string& path,const std::vector<std::pair<std::string,std::string>>& payload){
    int error=0;auto* zip=zip_open(path.c_str(),ZIP_CREATE|ZIP_TRUNCATE,&error);assert(zip);
    for(const auto& [name,bytes]:payload){auto* source=zip_source_buffer(zip,bytes.data(),bytes.size(),0);assert(source);const auto index=zip_file_add(zip,name.c_str(),source,0);assert(index>=0);assert(zip_set_file_compression(zip,index,ZIP_CM_STORE,0)==0);}assert(zip_close(zip)==0);
}
int main(){
    const auto root=fs::temp_directory_path()/("hq-language-transaction-"+std::to_string(getpid()));fs::create_directories(root);fs::current_path(root);
    std::string error;unsigned mutations=0;const auto before=[&](std::string&){++mutations;return true;};const std::string hash(64,'a');
    for(const auto game:{Game::BlackOpsII,Game::Ghosts})for(const auto device:{Device::USB,Device::MLC}){
        config::activeGame=game;GameInstall install;install.game=game;install.sku=&gameSkus(game).front();install.languageFolder="spanish";install.destinationReady=true;install.modVersion="1.0.6";
        install.update={device,stockTitleRoot(device,install.sku->updateTitleId),128,true};
        const auto marker=install.update.root+"/"+config::VersionRelativePath;
        assert(writeTextFileAtomic(marker,"1.0.6\n",error));
        archive("base.zip",{{"update/content/@language/map.ff","base"}});
        assert(installMapArchive("base.zip",install,"pack-1","1.0.0",error,{},before,""));
        LanguagePackage package;package.id="map";package.release.version="1.0.0";package.release.sha256=hash;package.requiresContent={{"pack-1","-","-"}};
        const auto id=languageManagedId("spanish",package);LanguageInventory inventory{{"core","1.0.6"},{"pack-1","1.0.0"}};
        const auto intent=languageStatePath(install,id,".intent.txt"),applied=languageStatePath(install,id,".applied.txt");
        auto stamp=languageAppliedStamp(package,install,inventory);assert(writeTextFileAtomic(intent,stamp,error));
        archive("language.zip",{{"update/",""},{"update/content/",""},{"update/content/@language/",""},{"update/content/@language/map.ff","translated"}});
        assert(installMapArchive("language.zip",install,id,"1.0.0",error,{},before,hash));
        const auto payload=install.update.root+"/content/spanish/map.ff";
        assert(read(payload)=="translated"&&read(applied)==stamp);
        // A base update can replace its own translated file; another base pack cannot.
        assert(installMapArchive("base.zip",install,"pack-1","1.0.1",error,{},before,""));
        assert(read(payload)=="base"&&read(applied)==stamp+"REAPPLY\n");
        const auto beforeRejected=mutations;
        assert(!installMapArchive("base.zip",install,"pack-2","1.0.0",error,{},before,""));
        assert(mutations==beforeRejected&&read(payload)=="base");
        // Stale language intent is rejected when its base dependency changed.
        assert(!installMapArchive("language.zip",install,id,"1.0.0",error,{},before,hash));
        inventory["pack-1"]="1.0.1";stamp=languageAppliedStamp(package,install,inventory);assert(writeTextFileAtomic(intent,stamp,error));
        assert(installMapArchive("language.zip",install,id,"1.0.0",error,{},before,hash));
        auto other=package;other.id="overlap";const auto otherId=languageManagedId("spanish",other);
        assert(writeTextFileAtomic(languageStatePath(install,otherId,".intent.txt"),languageAppliedStamp(other,install,inventory),error));
        assert(!installMapArchive("language.zip",install,otherId,"1.0.0",error,{},before,hash));
        assert(!fs::exists(languageStatePath(install,otherId,".applied.txt")));
        for(const auto& name:{"update/code/game.rpl","sd/evil.ff","update/content/french/map.ff","update/content/global.ff"}){
            archive("bad-path.zip",{{name,"wrong"}});const auto count=mutations;
            assert(!installMapArchive("bad-path.zip",install,id,"1.0.0",error,{},before,hash)&&mutations==count&&read(applied)==stamp);
        }
        package.release.version="1.0.1";assert(writeTextFileAtomic(intent,languageAppliedStamp(package,install,inventory),error));
        archive("bad-crc.zip",{{"update/content/@language/map.ff","unique-corrupt-payload"}});
        auto corrupted=read("bad-crc.zip");const auto at=corrupted.find("unique-corrupt-payload");assert(at!=std::string::npos);corrupted[at]^=1;
        assert(writeTextFileAtomic("bad-crc.zip",corrupted,error));
        assert(!installMapArchive("bad-crc.zip",install,id,"1.0.1",error,{},before,hash));
        assert(read(applied)==stamp&&packVersion(read(marker),id,"spanish",device)=="1.0.0"&&read(payload)=="translated");
    }
    // The fixture owns this exact PID-specific directory; no user files enter it.
    fs::current_path(root.parent_path());assert(root.filename()=="hq-language-transaction-"+std::to_string(getpid()));fs::remove_all(root);
    std::cout<<"Production language transaction: BO2/Ghosts USB/NAND overlays, ownership boundaries, stale intents, replay invalidation, unsafe paths and corrupt ZIP completion checks passed\n";
}
