#include "Puzzle/Checkpoint.hpp"
#include <fstream>
#include <cstdio>
#include <windows.h>
namespace rs {
CheckpointFile::CheckpointFile(std::filesystem::path path):file(std::move(path)),writer(&CheckpointFile::run,this){}
CheckpointFile::~CheckpointFile(){
    {std::lock_guard lock(mutex);stop=true;}ready.notify_one();writer.join();
}
Checkpoint CheckpointFile::read()const{
    std::ifstream input(file);Checkpoint p;std::string magic;
    if(input>>magic>>p.room>>p.step>>p.end){
        if(magic=="REALITY_SHIFT_G5E_1")return p;
        if(magic=="REALITY_SHIFT_G7_1" && input>>p.stats.seconds>>p.stats.hints>>p.stats.reshapes && p.stats.seconds>=0)return p;
    }
    return {};
}
void CheckpointFile::save(Checkpoint p){
    {std::lock_guard lock(mutex);latest=p;pending=true;}ready.notify_one();
}
void CheckpointFile::run(){
    auto tmp=file;tmp+=L".tmp";
    for(;;){
        Checkpoint p;
        {std::unique_lock lock(mutex);ready.wait(lock,[&]{return stop||pending;});
         if(!pending && stop)return;
         p=latest;pending=false;}
        std::ofstream out(tmp,std::ios::trunc);
        out<<"REALITY_SHIFT_G7_1 "<<p.room<<" "<<p.step<<" "<<p.end<<" "<<p.stats.seconds<<" "<<p.stats.hints<<" "<<p.stats.reshapes<<'\n';out.close();
        if(!out || !MoveFileExW(tmp.c_str(),file.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))
            std::fprintf(stderr,"Campaign autosave failed (%lu)\n",GetLastError());
    }
}
}
