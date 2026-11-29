#pragma once
#include <filesystem>
#include <mutex>
#include <condition_variable>
#include <thread>
namespace rs {
struct Checkpoint {int room=0,step=0;bool end=false;};
class CheckpointFile {
    std::filesystem::path file;
    std::mutex mutex;
    std::condition_variable ready;
    Checkpoint latest{};
    bool pending=false,stop=false;
    std::thread writer;
    void run();
public:
    explicit CheckpointFile(std::filesystem::path path);
    ~CheckpointFile();
    Checkpoint read()const;
    void save(Checkpoint value);
};
}
