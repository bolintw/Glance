#include "photo_rotation.hpp"

#include <algorithm>
#include <vector>

namespace photo_rotation {
namespace {
uint32_t bit(int slot) { return slot >= 0 && slot < 32 ? 1u << slot : 0; }
bool isUploadedSlot(int slot) { return slot >= 0 && slot < kMaxUploadedSlots; }
}  // namespace

std::vector<int> orderedSlots(std::span<const int> slots, std::span<const int> order) {
    std::vector<int> result;
    result.reserve(slots.size());
    for (int slot : order) {
        if (std::find(slots.begin(), slots.end(), slot) != slots.end() &&
            std::find(result.begin(), result.end(), slot) == result.end()) {
            result.push_back(slot);
        }
    }
    for (int slot : slots) {
        if (std::find(result.begin(), result.end(), slot) == result.end()) {
            result.push_back(slot);
        }
    }
    return result;
}

int pick(std::span<const int> slots, State& state, int last, const std::function<uint32_t()>& random) {
    const int prev = (last >= 0 && last < 32) ? last : state.lastShown;

    if (std::find(slots.begin(), slots.end(), state.showNext) != slots.end()) {
        int slot = state.showNext;
        state.showNext = -1;
        state.shown |= bit(slot);
        state.lastShown = slot;
        return slot;
    }
    state.showNext = -1;

    if (state.sequential) {
        std::vector<int> ordered = orderedSlots(slots, state.order);
        auto it = std::find(ordered.begin(), ordered.end(), prev);
        size_t nextIndex = it == ordered.end() ? 0 : (static_cast<size_t>(it - ordered.begin()) + 1) % ordered.size();
        int slot = ordered[nextIndex];
        state.shown |= bit(slot);
        state.lastShown = slot;
        return slot;
    }

    std::vector<int> unshown;
    for (int slot : slots) {
        if (!(state.shown & bit(slot))) {
            unshown.push_back(slot);
        }
    }
    if (unshown.empty()) {  // everyone's had a turn: new round
        state.shown = 0;
        unshown.assign(slots.begin(), slots.end());
    }
    if (unshown.size() > 1) {
        std::erase(unshown, prev);
    }
    int slot = unshown[random() % unshown.size()];
    state.shown |= bit(slot);
    state.lastShown = slot;
    return slot;
}

void setOrder(State& state, std::span<const int> requested) {
    std::vector<int> updated;
    updated.reserve(kMaxUploadedSlots);
    for (int slot : requested) {
        if (isUploadedSlot(slot) && std::find(updated.begin(), updated.end(), slot) == updated.end()) {
            updated.push_back(slot);
        }
    }
    for (int slot : state.order) {
        if (isUploadedSlot(slot) && std::find(updated.begin(), updated.end(), slot) == updated.end()) {
            updated.push_back(slot);
        }
    }
    state.order = std::move(updated);
}

void added(State& state, int slot) {
    state.shown &= ~bit(slot);  // a reused slot starts unseen
    state.showNext = slot;
    if (isUploadedSlot(slot)) {
        std::erase(state.order, slot);
        state.order.push_back(slot);
    }
}

void removed(State& state, int slot) {
    state.shown &= ~bit(slot);
    std::erase(state.order, slot);
    if (state.showNext == slot) {
        state.showNext = -1;
    }
    if (state.lastShown == slot) {
        state.lastShown = -1;
    }
}

}  // namespace photo_rotation
