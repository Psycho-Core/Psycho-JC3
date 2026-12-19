#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <cstdint>
#include <mutex>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace mc {

enum class ModelCategory : size_t { All, Vehicles, Weapons, Characters, Animals, Props, Count };

inline constexpr const char* ModelCategoryName(ModelCategory category) {
    switch (category) {
        case ModelCategory::Vehicles: return "VEHICLES";
        case ModelCategory::Weapons: return "WEAPONS";
        case ModelCategory::Characters: return "CHARACTERS";
        case ModelCategory::Animals: return "ANIMALS";
        case ModelCategory::Props: return "PROPS";
        case ModelCategory::All:
        default: return "ALL";
    }
}

// Resource names do not carry a verified type field in the hooked lookup, so
// these are transparent keyword groupings; names that do not match remain in All.
inline bool ModelNameMatchesCategory(std::string_view name, ModelCategory category) {
    if (category == ModelCategory::All) return true;
    std::string folded(name);
    std::transform(folded.begin(), folded.end(), folded.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });

    static constexpr std::array<std::string_view, 13> vehicles = {
        "vehicle", "car", "truck", "heli", "aircraft", "plane", "boat", "ship", "bike", "motorcycle", "tank", "chopper", "jet"};
    static constexpr std::array<std::string_view, 10> weapons = {
        "weapon", "gun", "pistol", "rifle", "shotgun", "rocket", "grenade", "launcher", "ammo", "explosive"};
    static constexpr std::array<std::string_view, 11> characters = {
        "character", "char", "rico", "npc", "rebel", "soldier", "civilian", "enemy", "guard", "military", "di_ravello"};
    static constexpr std::array<std::string_view, 10> animals = {
        "animal", "deer", "goat", "fish", "shark", "bird", "dog", "cow", "boar", "whale"};
    static constexpr std::array<std::string_view, 8> props = {
        "prop", "barrel", "crate", "object", "container", "wreck", "debris", "item"};

    switch (category) {
        case ModelCategory::Vehicles:
            return std::any_of(vehicles.begin(), vehicles.end(), [&](auto word) { return folded.find(word) != std::string::npos; });
        case ModelCategory::Weapons:
            return std::any_of(weapons.begin(), weapons.end(), [&](auto word) { return folded.find(word) != std::string::npos; });
        case ModelCategory::Characters:
            return std::any_of(characters.begin(), characters.end(), [&](auto word) { return folded.find(word) != std::string::npos; });
        case ModelCategory::Animals:
            return std::any_of(animals.begin(), animals.end(), [&](auto word) { return folded.find(word) != std::string::npos; });
        case ModelCategory::Props:
            return std::any_of(props.begin(), props.end(), [&](auto word) { return folded.find(word) != std::string::npos; });
        case ModelCategory::All:
        case ModelCategory::Count:
        default:
            return true;
    }
}

struct ModelCatalogPage {
    size_t index = 0;
    size_t count = 0;
    size_t offset = 0;
    size_t pageCount = 1;
};

inline ModelCatalogPage GetModelCatalogPage(size_t total, size_t requestedPage, size_t pageSize) {
    if (pageSize == 0) pageSize = 1;
    const size_t pageCount = std::max<size_t>(1, total / pageSize + (total % pageSize != 0));
    const size_t page = std::min(requestedPage, pageCount - 1);
    const size_t offset = page * pageSize;
    const size_t count = total > offset ? std::min(pageSize, total - offset) : 0;
    return {page, count, offset, pageCount};
}

// The game-resource lookup hook can run away from the render thread. Keep catalog
// mutation/snapshots synchronized and expose a generation for UI suggestion caches.
class ModelCatalog {
public:
    bool Add(std::string name) {
        std::lock_guard<std::mutex> lock(mutex_);
        const bool inserted = names_.insert(std::move(name)).second;
        if (inserted) generation_.fetch_add(1, std::memory_order_relaxed);
        return inserted;
    }

    std::vector<std::string> Snapshot() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return {names_.begin(), names_.end()};
    }

    std::vector<std::string> Search(std::string query) const {
        std::transform(query.begin(), query.end(), query.begin(), [](unsigned char c) {
            return static_cast<char>(std::tolower(c));
        });
        std::vector<std::string> matches;
        for (const auto& name : Snapshot()) {
            std::string folded = name;
            std::transform(folded.begin(), folded.end(), folded.begin(), [](unsigned char c) {
                return static_cast<char>(std::tolower(c));
            });
            if (query.empty() || folded.find(query) != std::string::npos) matches.push_back(name);
        }
        return matches;
    }

    size_t Count() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return names_.size();
    }

    uint64_t Generation() const { return generation_.load(std::memory_order_relaxed); }

    // Explicit refresh/open requests should invalidate cached filtered choices too,
    // even when the resource set itself did not change.
    void Invalidate() { generation_.fetch_add(1, std::memory_order_relaxed); }

private:
    mutable std::mutex mutex_;
    std::set<std::string> names_;
    std::atomic<uint64_t> generation_{0};
};

}  // namespace mc
