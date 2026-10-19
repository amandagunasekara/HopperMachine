#pragma once

namespace configuration_menu {

static const int SETTING_COUNT = 10;
static const int SAVE_INDEX = SETTING_COUNT;
static const int BACK_INDEX = SAVE_INDEX + 1;
static const int ENTRY_COUNT = BACK_INDEX + 1;
static const int VISIBLE_ROW_COUNT = 7;

inline int nextIndex(int currentIndex, int direction) {
    if (direction > 0) return (currentIndex + 1) % ENTRY_COUNT;
    if (direction < 0) return (currentIndex + ENTRY_COUNT - 1) % ENTRY_COUNT;
    return currentIndex;
}

inline int firstVisibleIndex(int selectedIndex) {
    if (selectedIndex < VISIBLE_ROW_COUNT) return 0;
    return selectedIndex - VISIBLE_ROW_COUNT + 1;
}

inline bool isSettingIndex(int index) {
    return index >= 0 && index < SETTING_COUNT;
}

inline bool canAdjust(int index, bool editing) {
    return editing && isSettingIndex(index);
}

}  // namespace configuration_menu
