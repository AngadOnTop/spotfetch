#include "command_queue.hpp"

void CommandQueue::push(PlayerCommand command) {
    {
        std::scoped_lock lock(mutex_);
        queue_.push(std::move(command));
    }

    available_.notify_one();
}

std::optional<PlayerCommand> CommandQueue::try_pop() {
    std::scoped_lock lock(mutex_);

    if (queue_.empty()) {
        return std::nullopt;
    }

    PlayerCommand command = std::move(queue_.front());
    queue_.pop();

    return command;
}

std::optional<PlayerCommand> CommandQueue::wait_pop() {
    std::unique_lock lock(mutex_);

    available_.wait(
        lock,
        [&] {
            return !queue_.empty();
        }
    );

    PlayerCommand command = std::move(queue_.front());
    queue_.pop();

    return command;
}

void CommandQueue::wake_all() {
    available_.notify_all();
}
