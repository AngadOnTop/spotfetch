#pragma once

#include <condition_variable>
#include <mutex>
#include <optional>
#include <queue>
#include <string>

enum class PlayerCommandType {
    TogglePlayback,
    Next,
    Previous,
    SeekRelative,
    SetVolume,
    ToggleShuffle,
    CycleRepeat,
    TransferDevice,
    Search,
    PlayTrack
};

struct PlayerCommand {
    PlayerCommandType type;
    int value = 0;
    std::string text;
};

class CommandQueue {
public:
    void push(PlayerCommand command);
    std::optional<PlayerCommand> try_pop();
    std::optional<PlayerCommand> wait_pop();
    void wake_all();

private:
    std::mutex mutex_;
    std::condition_variable available_;
    std::queue<PlayerCommand> queue_;
};
