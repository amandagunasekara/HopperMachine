#pragma once

namespace order_progress {

static const int QUEUE_SLOTS = 3;  // Stations 1-3 hold poured hoppers before removal

// Poured hoppers still tracked on the carousel (not yet at Station 4).
inline int inFlightCount(const int (&queue)[QUEUE_SLOTS]) {
    int count = 0;
    for (int slot = 0; slot < QUEUE_SLOTS; ++slot) {
        if (queue[slot] == 1) ++count;
    }
    return count;
}

inline bool shouldPour(int completed, int target) {
    return target > 0 && completed < target;
}

// The order ends only after the target is poured and every poured hopper has left Station 3.
inline bool isOrderComplete(int completed, int target, const int (&queue)[QUEUE_SLOTS]) {
    return target > 0 && completed >= target && inFlightCount(queue) == 0;
}

// Order progress in percent. Holds at 99% after the last pour until the last hopper
// reaches the removal station, so 100% means the order is really finished.
inline int progressPercent(int completed, int target, const int (&queue)[QUEUE_SLOTS]) {
    if (target <= 0) return 0;
    int pct = (completed * 100) / target;
    if (pct > 100) pct = 100;
    if (pct < 0) pct = 0;
    if (pct == 100 && !isOrderComplete(completed, target, queue)) pct = 99;
    return pct;
}

inline int countAfterAcceptedPour(int completed, int target) {
    if (target <= 0) return completed;
    return completed < target ? completed + 1 : target;
}

// Override restarts clear the queue, so hoppers still on it no longer count.
inline int countAfterQueueClear(int completed, const int (&queue)[QUEUE_SLOTS]) {
    const int remaining = completed - inFlightCount(queue);
    return remaining > 0 ? remaining : 0;
}

}  // namespace order_progress
