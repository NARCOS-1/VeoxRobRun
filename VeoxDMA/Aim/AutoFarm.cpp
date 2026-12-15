#include "pch.h"
#include "AutoFarm.h"
#include "RobRunReader.h"
#include "RobRunSDK.h"
#include "RobRunMemory.h"
#include "Memory.h"
#include "ConfigInstance.h"
#include "Overlay.h"

namespace rr = RobRunSDK;

namespace AutoFarm {

// ---------------------------------------------------------------------------
// Internal state
// ---------------------------------------------------------------------------

struct GrowTableTarget {
    Vector3 position{};
    int entityId = -1;
};

struct StorageTarget {
    Vector3 position{};
    int entityId = -1;
};

static Status g_status;
static std::mutex g_statusMutex;

static std::vector<GrowTableTarget> g_tables;
static StorageTarget g_storage;
static int g_tableIdx = 0;
static std::uint64_t g_phaseEnteredMs = 0;

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------

static void SetPhase(Phase p, const char* note = "")
{
    std::lock_guard<std::mutex> lk(g_statusMutex);
    g_status.phase = p;
    g_status.note = note;
    g_phaseEnteredMs = GetTickCount64();
}

static void SetRunning(bool running)
{
    std::lock_guard<std::mutex> lk(g_statusMutex);
    g_status.running = running;
    if (!running) {
        g_status.phase = Phase::Idle;
        g_status.tableIndex = 0;
        g_status.tablesToVisit = 0;
    }
}

static bool WriteCharacterPosition(const RobRunReader::SnapshotPtr& snap, const Vector3& pos)
{
    if (!snap || snap->localCharacter <= 0x10000) return false;
    const std::uintptr_t transformModel = RobRunMemory::ReadPtr(
        snap->localCharacter + rr::BattleCharacterModel::CharacterTransformModel);
    if (transformModel <= 0x10000) return false;

    bool ok = TargetProcess.Write(transformModel + rr::CharacterTransformModel::X, pos.x);
    ok = TargetProcess.Write(transformModel + rr::CharacterTransformModel::Y, pos.y) && ok;
    ok = TargetProcess.Write(transformModel + rr::CharacterTransformModel::Z, pos.z) && ok;
    return ok;
}

// ---------------------------------------------------------------------------
// Collect grow tables that have ready plants from the plot/world snapshot
// ---------------------------------------------------------------------------

static std::vector<GrowTableTarget> CollectReadyTables(const RobRunReader::SnapshotPtr& snap)
{
    std::vector<GrowTableTarget> tables;
    if (!snap) return tables;

    // Collect from plots (house grow rooms)
    const auto plots = snap->plots;
    if (plots && plots->valid) {
        for (const auto& plot : plots->plots) {
            const auto scanBuilding = [&](const RobRunWorld::BuildingInfo& building) {
                for (const auto& bench : building.workbenches) {
                    if (bench.kind != RobRunWorld::WorkbenchKind::GrowthTable) continue;
                    bool anyReady = false;
                    for (const auto& plant : bench.plants) {
                        if (plant.ready) { anyReady = true; break; }
                    }
                    if (!anyReady && bench.plants.empty()) continue; // nothing growing
                    if (!bench.hasPosition) continue;
                    GrowTableTarget t;
                    t.position = bench.position;
                    t.entityId = bench.entityId;
                    tables.push_back(t);
                }
            };

            if (plot.mainBuildingAvailable)
                scanBuilding(plot.mainBuilding);
            if (plot.outbuildingsAvailable) {
                for (const auto& ob : plot.outbuildings)
                    scanBuilding(ob);
            }
        }
    }

    return tables;
}

// Find the nearest storage box from the world entity list
static bool FindNearestStorage(const RobRunReader::SnapshotPtr& snap,
    const Vector3& from, StorageTarget& out)
{
    if (!snap || !snap->world || !snap->world->valid) return false;

    float bestDist = FLT_MAX;
    bool found = false;
    for (const auto& ent : snap->world->entities) {
        if (ent.kind != RobRunWorld::Kind::StorageBox) continue;
        const float d = Distance(ent.position, from);
        if (d < bestDist) {
            bestDist = d;
            out.position = ent.position;
            out.entityId = ent.id;
            found = true;
        }
    }
    return found;
}

// ---------------------------------------------------------------------------
// Main tick – called from the aim worker at ~50 ms cadence
// ---------------------------------------------------------------------------

void Tick()
{
    if (!ConfigInstance.World.AutoFarm) {
        if (g_status.running) {
            SetRunning(false);
            g_tables.clear();
        }
        return;
    }

    if (!ConfigInstance.Overlay.MemWriteMaster) return;

    const auto snap = RobRunReader::GetSnapshot();
    if (!snap || snap->localCharacter <= 0x10000 || snap->localPosition.IsZero()) return;

    const std::uint64_t now = GetTickCount64();

    // If not running yet, start a new run
    if (!g_status.running) {
        g_tables = CollectReadyTables(snap);
        if (g_tables.empty()) return; // nothing to do

        // Find storage
        if (!FindNearestStorage(snap, snap->localPosition, g_storage)) return;

        g_tableIdx = 0;
        g_status.plantsHarvested = 0;
        g_status.tablesToVisit = static_cast<int>(g_tables.size());
        SetRunning(true);
        SetPhase(Phase::MovingToTable, "Heading to grow table");
        Overlay::Notify("AutoFarm: starting run", IM_COL32(130, 230, 100, 255), 2.f);
        return;
    }

    const Phase phase = g_status.phase;

    // Timeout guard: if stuck in a phase for >4 s, advance
    const bool timedOut = (now - g_phaseEnteredMs) > 4000;

    if (phase == Phase::MovingToTable) {
        if (g_tableIdx >= static_cast<int>(g_tables.size())) {
            // All tables visited – go to storage
            SetPhase(Phase::MovingToStorage, "Heading to storage");
            WriteCharacterPosition(snap, g_storage.position);
            return;
        }

        const auto& tgt = g_tables[g_tableIdx];
        // Teleport the character onto the grow table
        Vector3 dest = tgt.position;
        dest.y += 0.5f; // slight upward offset to land on top
        WriteCharacterPosition(snap, dest);

        {
            std::lock_guard<std::mutex> lk(g_statusMutex);
            g_status.tableIndex = g_tableIdx + 1;
        }

        SetPhase(Phase::HarvestingTable, "Harvesting plants");
        return;
    }

    if (phase == Phase::HarvestingTable) {
        // Stay near the table for 800 ms so the game's proximity harvest triggers,
        // then move to the next table
        if (!timedOut && (now - g_phaseEnteredMs) < 800) return;

        {
            std::lock_guard<std::mutex> lk(g_statusMutex);
            if (g_tableIdx < static_cast<int>(g_tables.size())) {
                // Count ready plants for the status display
                const auto& tgt = g_tables[g_tableIdx];
                (void)tgt;
                g_status.plantsHarvested++; // increment per table visited
            }
        }

        ++g_tableIdx;
        if (g_tableIdx < static_cast<int>(g_tables.size())) {
            SetPhase(Phase::MovingToTable, "Heading to next grow table");
        } else {
            SetPhase(Phase::MovingToStorage, "All tables harvested – heading to storage");
            WriteCharacterPosition(snap, g_storage.position);
        }
        return;
    }

    if (phase == Phase::MovingToStorage) {
        // Brief delay for travel, then trigger storage transfer
        if (!timedOut && (now - g_phaseEnteredMs) < 1000) return;
        // Teleport onto the storage box
        Vector3 dest = g_storage.position;
        dest.y += 0.5f;
        WriteCharacterPosition(snap, dest);
        SetPhase(Phase::TransferringStorage, "Transferring to storage");
        return;
    }

    if (phase == Phase::TransferringStorage) {
        // Stay near storage for 1 s, then finish
        if (!timedOut && (now - g_phaseEnteredMs) < 1000) return;
        SetPhase(Phase::Done, "Run complete");
        Overlay::Notify("AutoFarm: run complete", IM_COL32(130, 230, 100, 255), 3.f);
        // Reset so the next tick can start a fresh run if the toggle is still on
        SetRunning(false);
        g_tables.clear();
        return;
    }
}

Status GetStatus()
{
    std::lock_guard<std::mutex> lk(g_statusMutex);
    return g_status;
}

void Stop()
{
    SetRunning(false);
    g_tables.clear();
}

} // namespace AutoFarm
