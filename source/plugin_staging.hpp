#pragma once
#include "bounded_file_work.hpp"
#include "io_buffer.hpp"
#include "sha256.hpp"
#include <zip.h>
#include <array>
#include <cstdio>
#include <functional>
#include <memory>
#include <string>
#include <unistd.h>
#include <vector>

namespace unbound {
struct PluginStageFile { std::string path,target,sha256;std::uint64_t bytes=0; };
using PluginFilesProgress=std::function<void(std::size_t,std::size_t)>;
struct PluginStageWorker {
    zip_t* zip=nullptr;AlignedIoBuffer transfer{128*1024},output{64*1024};
    explicit PluginStageWorker(const std::string& archive){int code=0;zip=zip_open(archive.c_str(),ZIP_RDONLY,&code);}
    ~PluginStageWorker(){if(zip)zip_discard(zip);}
    bool ready()const{return zip&&transfer&&output;}
};
// Parent directories and the durable transaction journal must already exist.
// Before activation, callers flush all closed files together, or ask for the
// compatibility path's individual fsync calls here. Never share a zip_t.
inline bool stagePluginFiles(const std::string& archive,const std::vector<PluginStageFile>& files,
                            bool flushEachFile,const PluginFilesProgress& progress,
                            std::string& error,unsigned* workers=nullptr){
    std::array<std::unique_ptr<PluginStageWorker>,2> slots;
    slots[0]=std::make_unique<PluginStageWorker>(archive);
    if(!slots[0]->ready()){error="Could not allocate the ZIP staging worker";return false;}
    slots[1]=std::make_unique<PluginStageWorker>(archive);
    const unsigned requested=slots[1]->ready()?2:1;
    const auto work=[&](std::size_t index,unsigned slot,std::string& failure){
        const auto& file=files[index];auto& io=*slots[slot];
        auto* input=zip_fopen(io.zip,file.path.c_str(),ZIP_FL_UNCHANGED);
        if(!input){failure="Could not open "+file.path+" in the verified ZIP";return false;}
        auto* output=std::fopen((file.target+".unbound-new").c_str(),"wb");
        if(!output){zip_fclose(input);failure="Could not stage "+file.path;return false;}
        bool ok=std::setvbuf(output,io.output.data(),_IOFBF,io.output.size())==0;
        Sha256 hash;std::uint64_t written=0;
        while(ok){
            const auto count=zip_fread(input,io.transfer.data(),io.transfer.size());
            if(count<0){ok=false;break;}
            if(!count)break;
            const auto bytes=static_cast<std::size_t>(count);
            if(written>file.bytes||bytes>file.bytes-written||std::fwrite(io.transfer.data(),1,bytes,output)!=bytes){ok=false;break;}
            hash.update(io.transfer.data(),bytes);written+=bytes;
        }
        if(zip_fclose(input)!=0)ok=false;
        if(ok&&std::fflush(output)!=0)ok=false;
        if(ok&&flushEachFile&&fsync(fileno(output))!=0)ok=false;
        if(std::fclose(output)!=0)ok=false;
        if(!ok||written!=file.bytes||hash.finish()!=file.sha256){failure="Could not safely stage "+file.path;return false;}
        return true;
    };
    const auto pulse=[&](std::size_t done,std::size_t total){if(progress)progress(done,total);};
    return boundedFileWork(files.size(),requested,work,pulse,error,workers);
}
inline bool verifyPluginFiles(const std::vector<PluginStageFile>& files,
                              const PluginFilesProgress& progress,std::string& error){
    const auto work=[&](std::size_t index,unsigned,std::string& failure){
        const auto& file=files[index];std::string hash;
        FileHashOptions options;options.expectedBytes=file.bytes;
        const auto result=sha256FileDetailed(file.target,hash,options);
        if(!result.ok()||hash!=file.sha256){failure="Installed file failed verification: "+file.path;return false;}
        return true;
    };
    const auto pulse=[&](std::size_t done,std::size_t total){if(progress)progress(done,total);};
    return boundedFileWork(files.size(),2,work,pulse,error);
}
} // namespace unbound
