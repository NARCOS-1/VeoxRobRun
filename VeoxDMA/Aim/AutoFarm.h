#pragma once
#include <string>

namespace AutoFarm {

enum class Phase {
    Idle,
    MovingToTable,
    HarvestingTable,
    MovingToStorage,
    TransferringStorage,
    Done,
};

struct Status {
    bool running = false;
    Phase phase = Phase::Idle;
    int tableIndex = 0;
    int tablesToVisit = 0;
    int plantsHarvested = 0;
    std::string note;
};

void Tick();
Status GetStatus();
void Stop();

} // namespace AutoFarm
