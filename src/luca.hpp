#pragma once
#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

namespace gm {

// A row from the game's BLucaHeartCfg table (one Luca fruit / Luca heart type).
// Only the fields needed to build a browsable local list are retained; no
// managed object is referenced.
struct LucaEntry {
    uint32_t id{};
    std::string name;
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
    uint32_t appliedId{};
    int32_t appliedSlot{-1};
    std::vector<uint32_t> slots; // currently observed slot ids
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
    void MarkApplyFaulted(std::string message, uint64_t observed) {
        std::lock_guard<std::mutex> lock(mutex_);
        status_.applyFaulted = true;
        status_.applyAvailable = false;
        status_.applied = false;
        status_.appliedId = 0;
        status_.appliedSlot = -1;
        status_.applyMessage = std::move(message);
        status_.observed = observed;
    }
};

inline SharedLuca luca;

} // namespace gm
