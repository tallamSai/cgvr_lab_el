#pragma once
#include <memory>
namespace rs {
class DoorAudio {
    struct Impl;
    std::unique_ptr<Impl> impl;
public:
    DoorAudio();
    ~DoorAudio();
    void volume(float gain) noexcept;
    void play() noexcept;
};
}
