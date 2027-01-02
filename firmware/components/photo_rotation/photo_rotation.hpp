#pragma once

#include <cstdint>
#include <functional>
#include <span>
#include <vector>

// Which uploaded photo privacy mode shows next. A just-uploaded photo (or one
// picked on the setup page) goes first; otherwise photos come either in
// shuffled rounds (every photo once before any repeats, never the same one
// twice in a row) or in the user's configured sequential order (with any
// built-in prints appended at the end when enabled). Pure C++, tested on the
// host; the state lives in NVS (settings::loadPhotoRotation).
namespace photo_rotation {

inline constexpr int kMaxUploadedSlots = 20;

struct State {
    int showNext = -1;       // a slot to show first (fresh upload or chosen start), -1 if none
    uint32_t shown = 0;      // bit n: slot n was shown this shuffle round
    int lastShown = -1;      // last photo id displayed on the panel (-1 if none)
    bool sequential = false; // false = shuffled rounds, true = sequential in `order`
    std::vector<int> order;  // custom order of uploaded slot ids (0..kMaxUploadedSlots-1)
};

// Returns `slots` arranged according to `state.order`: slots listed in
// `state.order` come first in that order, followed by any remaining slots
// (such as newly discovered slots or built-in prints) in their original order.
std::vector<int> orderedSlots(std::span<const int> slots, std::span<const int> order);

// Picks one of `slots` (the photos to show, non-empty: stored photos by
// slot, built-in ones by ids past them, all below 32) and updates `state`
// (including `state.lastShown`). `last` is the one shown last time (-1 or
// out of range falls back to `state.lastShown`).
int pick(std::span<const int> slots, State& state, int last, const std::function<uint32_t()>& random);

// Replaces the custom order with `requested` (deduplicated, valid uploaded
// slot ids), keeping any other previously ordered slots afterward so
// reordering one orientation preserves the other orientation's order.
void setOrder(State& state, std::span<const int> requested);

// Bookkeeping as photos come and go.
void added(State& state, int slot);
void removed(State& state, int slot);

}  // namespace photo_rotation
