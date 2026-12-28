#pragma once
#include <array>
#include <condition_variable>
#include <deque>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <thread>
#include <vector>
#if defined(_WIN32)
#include <windows.h>
#endif

namespace idas3 {
// Reads files once, quietly, before they are needed, so that the real load finds
// them in Windows' own file memory instead of waiting for the disk in mid-frame.
// It keeps nothing and changes nothing; a file it cannot read is simply skipped.
class FileWarmer {
public:
    ~FileWarmer(){{std::lock_guard lock(mutex_);stop_=true;}wake_.notify_all();if(worker_.joinable())worker_.join();}
    void add(std::vector<std::filesystem::path> paths){
        try{
            {std::lock_guard lock(mutex_);for(auto& path:paths)queue_.push_back(std::move(path));}
            if(!worker_.joinable())worker_=std::thread([this]{run();});
        }catch(const std::exception&){return;} // Only a head start: the game loads the files itself anyway.
        wake_.notify_all();
    }
private:
    std::mutex mutex_;std::condition_variable wake_;std::deque<std::filesystem::path> queue_;std::thread worker_;bool stop_=false;
    bool stopping(){std::lock_guard lock(mutex_);return stop_;}
    void read(const std::filesystem::path& path){
        std::ifstream file(path,std::ios::binary);std::array<char,65536> bytes;
        while(file.read(bytes.data(),bytes.size())||file.gcount())if(stopping())return;
    }
    void run(){
#if defined(_WIN32)
        SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_BELOW_NORMAL);
#endif
        for(;;){
            std::filesystem::path path;
            {std::unique_lock lock(mutex_);wake_.wait(lock,[&]{return stop_||!queue_.empty();});if(stop_)return;path=std::move(queue_.front());queue_.pop_front();}
            try{
                if(std::filesystem::is_directory(path)){
                    for(const auto& entry:std::filesystem::recursive_directory_iterator(path)){if(stopping())return;if(entry.is_regular_file())read(entry.path());}
                }else read(path);
            }catch(const std::exception&){}
        }
    }
};
}
