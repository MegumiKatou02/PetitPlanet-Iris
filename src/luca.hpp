#pragma once
#include <algorithm>
#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

namespace gm {

// Category of a Luca fruit, matching the game's LukaCategoryCfgTable groups
// (Grassland / Coast / River / Cliff / Sky). The category is derived from the
// row's `effect` id in BLucaHeartCfg: 1 = grass colour, 12 = grass scenery,
// 2 = river, 3 = beach colour, 6 = reef/rock, 4 = cliff, 7/9/10 = sky deco.
enum class LucaCategory : uint8_t { Unknown = 0, Grassland, Coast, River, Cliff, Sky };
inline constexpr int LucaCategoryFilterCount = 6; // All + the five groups

inline LucaCategory LucaCategoryForEffect(uint32_t effect) {
    switch (effect) {
        case 1: case 12: return LucaCategory::Grassland;
        case 3: case 6: return LucaCategory::Coast;
        case 2: return LucaCategory::River;
        case 4: return LucaCategory::Cliff;
        case 7: case 9: case 10: return LucaCategory::Sky;
        default: return LucaCategory::Unknown;
    }
}

// Parses the decimal `effect` string of a BLucaHeartCfg row ("1", "12", ...).
inline bool ParseLucaEffect(const std::string& text, uint32_t& effect) {
    effect = 0;
    if (text.empty() || text.size() > 10) return false;
    uint64_t value = 0;
    for (char c : text) {
        if (c < '0' || c > '9') return false;
        value = value * 10 + unsigned(c - '0');
        if (value > 0xFFFFFFFFull) return false;
    }
    effect = static_cast<uint32_t>(value);
    return true;
}

// A row from the game's BLucaHeartCfg table (one Luca fruit / Luca heart type).
// Only the fields needed to build a browsable local list are retained; no
// managed object is referenced.
struct LucaEntry {
    uint32_t id{};
    std::string name;
    uint8_t category{}; // gm::LucaCategory; 0 = unknown / ungrouped
};

inline bool ValidLucaId(uint32_t id) { return id != 0; }

// Editing draft: empty or up to 10 decimal digits (leading zeros allowed while
// typing). ParseLucaId performs the stricter non-zero conversion.
inline bool LucaIdText(const std::string& text) {
    if (text.size() > 10) return false;
    for (char c : text) if (c < '0' || c > '9') return false;
    return true;
}

inline bool ParseLucaId(const std::string& text, uint32_t& id) {
    id = 0;
    if (text.empty() || text.size() > 10) return false;
    uint64_t value = 0;
    for (char c : text) {
        if (c < '0' || c > '9') return false;
        value = value * 10 + unsigned(c - '0');
        if (value > 0xFFFFFFFFull) return false;
    }
    if (!value) return false;
    id = static_cast<uint32_t>(value);
    return true;
}

// Comma-separated list of Luca ids (saved multi-selection). Empty is valid.
inline bool ParseLucaIdList(const std::string& text, std::vector<uint32_t>& ids, size_t limit = 16) {
    ids.clear();
    size_t start = 0;
    while (start <= text.size()) {
        const size_t comma = text.find(',', start);
        const std::string token = text.substr(start, comma == std::string::npos ? std::string::npos : comma - start);
        if (!token.empty()) {
            uint32_t id = 0;
            if (!ParseLucaId(token, id)) { ids.clear(); return false; }
            bool duplicate = false;
            for (uint32_t existing : ids) if (existing == id) duplicate = true;
            if (!duplicate) {
                if (ids.size() >= limit) { ids.clear(); return false; }
                ids.push_back(id);
            }
        }
        if (comma == std::string::npos) break;
        start = comma + 1;
    }
    return true;
}

inline std::string FormatLucaIdList(const std::vector<uint32_t>& ids) {
    std::string text;
    for (uint32_t id : ids) {
        if (!ValidLucaId(id)) continue;
        if (!text.empty()) text += ',';
        text += std::to_string(id);
    }
    return text;
}

// Checks whether the selected Luca can be placed on the planet tree without
// exceeding the unlocked slot count. Fruits already on the tree (equipped
// normally or by an earlier apply) occupy their slot and count toward the
// limit; only selected ids not already present need a free unlocked slot.
inline bool LucaSelectionFitsSlots(const std::vector<uint32_t>& layout, int32_t unlockedSlots,
    const std::vector<uint32_t>& selected, size_t& freeUnlocked, size_t& neededNew) {
    freeUnlocked = 0;
    neededNew = 0;
    if (layout.empty()) return true;
    const size_t capacity = unlockedSlots > 0
        ? std::min(layout.size(), static_cast<size_t>(unlockedSlots))
        : layout.size();
    for (size_t i = 0; i < capacity; ++i) if (layout[i] == 0) ++freeUnlocked;
    std::vector<uint32_t> seen;
    for (uint32_t id : selected) {
        if (!ValidLucaId(id)) continue;
        bool duplicate = false;
        for (uint32_t previous : seen) if (previous == id) { duplicate = true; break; }
        if (duplicate) continue;
        seen.push_back(id);
        bool onTree = false;
        for (uint32_t present : layout) if (present == id) { onTree = true; break; }
        if (!onTree) ++neededNew;
    }
    return neededNew <= freeUnlocked;
}

// Search matches the displayed name and the decimal config id. UTF-8 names are
// compared byte-wise after ASCII case folding; Chinese text is unaffected.
inline bool LucaMatches(const LucaEntry& entry, const std::string& query) {
    if (query.empty()) return true;
    std::string lowerQuery = query;
    for (char& c : lowerQuery) if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    std::string lowerName = entry.name;
    for (char& c : lowerName) if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    if (lowerName.find(lowerQuery) != std::string::npos) return true;
    return std::to_string(entry.id).find(query) != std::string::npos;
}

inline std::string LucaLabel(const LucaEntry& entry) {
    if (entry.name.empty()) return "ID " + std::to_string(entry.id);
    return entry.name + " (" + std::to_string(entry.id) + ")";
}

struct LucaStatus {
    bool initialized{};      // luca table bindings were attempted on demand
    bool catalogAvailable{};
    bool catalogLoading{};
    bool catalogReady{};
    uint32_t catalogLoaded{};
    uint32_t catalogTotal{};
    uint32_t lookedUpId{};
    std::string lookedUpName;
    bool nameFound{};
    // API probe: enumerates runtime class/method names (decrypted only in
    // memory) into a local text file for offline analysis.
    bool probeRunning{};
    bool probeDone{};
    bool probeFailed{};
    uint32_t probeClasses{};
    uint32_t probeMembers{};
    std::string probeFile;
    std::string probeMessage;
    std::string catalogError;
    // Local (client-only) Luca apply state. Never claims server persistence.
    bool applyAvailable{};
    bool applyFaulted{};
    bool applied{};          // readback confirmed the requested id in a slot
    bool originalCaptured{}; // original slot layout snapshot retained this session
    uint32_t appliedId{};        // first applied id (legacy single-fruit view)
    int32_t appliedSlot{-1};     // slot of the first applied id
    std::vector<uint32_t> appliedIds;
    std::vector<int32_t> appliedSlots;
    std::vector<uint32_t> slots; // currently observed slot ids
    int32_t unlockedSlots{-1};   // unlocked slot count from the tree (-1 = unknown)
    std::string applyMessage;
    uint64_t observed{};
};

// Cross-thread hand-off: the runtime publishes native copies of the table
// state, the render thread copies them without touching managed memory.
class SharedLuca {
    std::mutex mutex_;
    LucaStatus status_;
    std::vector<LucaEntry> catalog_;
    uint64_t catalogVersion_{};
    bool catalogRequested_{};
    bool probeRequested_{};
    bool nameRequested_{};
    uint32_t nameRequestId_{};
public:
    LucaStatus Status() {
        std::lock_guard<std::mutex> lock(mutex_);
        return status_;
    }
    // The table is never read automatically. The render thread only posts a
    // request; the runtime thread performs the managed calls.
    void RequestCatalog() {
        std::lock_guard<std::mutex> lock(mutex_);
        catalogRequested_ = true;
    }
    bool TakeCatalogRequest() {
        std::lock_guard<std::mutex> lock(mutex_);
        bool requested = catalogRequested_;
        catalogRequested_ = false;
        return requested;
    }
    void RequestProbe() {
        std::lock_guard<std::mutex> lock(mutex_);
        probeRequested_ = true;
    }
    bool TakeProbeRequest() {
        std::lock_guard<std::mutex> lock(mutex_);
        bool requested = probeRequested_;
        probeRequested_ = false;
        return requested;
    }
    void SetCatalog(bool available, bool loading, bool ready, uint32_t loaded, uint32_t total,
        std::string error, uint64_t observed) {
        std::lock_guard<std::mutex> lock(mutex_);
        status_.catalogAvailable = available;
        status_.catalogLoading = loading;
        status_.catalogReady = ready;
        status_.catalogLoaded = loaded;
        status_.catalogTotal = total;
        status_.catalogError = std::move(error);
        status_.observed = observed;
    }
    void MarkInitialized() {
        std::lock_guard<std::mutex> lock(mutex_);
        status_.initialized = true;
    }
    void PublishCatalog(std::vector<LucaEntry> entries, uint64_t observed) {
        std::lock_guard<std::mutex> lock(mutex_);
        catalog_ = std::move(entries);
        ++catalogVersion_;
        status_.initialized = true;
        status_.catalogAvailable = true;
        status_.catalogLoading = false;
        status_.catalogReady = true;
        status_.catalogLoaded = static_cast<uint32_t>(catalog_.size());
        status_.catalogTotal = status_.catalogLoaded;
        status_.catalogError.clear();
        status_.observed = observed;
    }
    // Copies the immutable catalog only when it changed since the last call.
    bool CopyCatalog(uint64_t& seenVersion, std::vector<LucaEntry>& out) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (catalogVersion_ == seenVersion) return false;
        out = catalog_;
        seenVersion = catalogVersion_;
        return true;
    }
    void SetProbe(bool running, bool done, bool failed, uint32_t classes, uint32_t members,
        std::string file, std::string message) {
        std::lock_guard<std::mutex> lock(mutex_);
        status_.probeRunning = running;
        status_.probeDone = done;
        status_.probeFailed = failed;
        status_.probeClasses = classes;
        status_.probeMembers = members;
        status_.probeFile = std::move(file);
        status_.probeMessage = std::move(message);
    }
    void RequestNameLookup(uint32_t id) {
        std::lock_guard<std::mutex> lock(mutex_);
        nameRequested_ = true;
        nameRequestId_ = id;
    }
    bool TakeNameLookup(uint32_t& id) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!nameRequested_) return false;
        id = nameRequestId_;
        nameRequested_ = false;
        return true;
    }
    void SetNameLookup(uint32_t id, std::string name, bool found) {
        std::lock_guard<std::mutex> lock(mutex_);
        status_.lookedUpId = id;
        status_.lookedUpName = std::move(name);
        status_.nameFound = found;
    }
    // Apply/restore are queued on the shared Command queue (Action::ApplyLuca /
    // Action::RestoreLuca) and executed on the Unity main thread.
    void SetApply(bool available, bool applied, uint32_t appliedId, int32_t appliedSlot,
        bool originalCaptured, std::vector<uint32_t> slots, std::string message, uint64_t observed) {
        std::lock_guard<std::mutex> lock(mutex_);
        status_.applyAvailable = available;
        status_.applied = applied;
        status_.appliedId = appliedId;
        status_.appliedSlot = appliedSlot;
        status_.originalCaptured = originalCaptured;
        status_.slots = std::move(slots);
        status_.applyMessage = std::move(message);
        status_.observed = observed;
    }
    void SetApplyMany(bool available, bool applied, std::vector<uint32_t> appliedIds,
        std::vector<int32_t> appliedSlots, bool originalCaptured, std::vector<uint32_t> slots,
        int32_t unlockedSlots, std::string message, uint64_t observed) {
        std::lock_guard<std::mutex> lock(mutex_);
        status_.applyAvailable = available;
        status_.applied = applied;
        status_.appliedIds = appliedIds;
        status_.appliedSlots = appliedSlots;
        status_.appliedId = appliedIds.empty() ? 0 : appliedIds.front();
        status_.appliedSlot = appliedSlots.empty() ? -1 : appliedSlots.front();
        status_.originalCaptured = originalCaptured;
        status_.slots = std::move(slots);
        status_.unlockedSlots = unlockedSlots;
        status_.applyMessage = std::move(message);
        status_.observed = observed;
    }
    void MarkApplyFaulted(std::string message, uint64_t observed) {
        std::lock_guard<std::mutex> lock(mutex_);
        status_.applyFaulted = true;
        status_.applyAvailable = false;
        status_.applied = false;
        status_.appliedId = 0;
        status_.appliedSlot = -1;
        status_.appliedIds.clear();
        status_.appliedSlots.clear();
        status_.applyMessage = std::move(message);
        status_.observed = observed;
    }
};

inline SharedLuca luca;

} // namespace gm
