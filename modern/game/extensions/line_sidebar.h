// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <vector>

namespace GameExtensions::LineSidebar {
// UI-only view. Native slots and their factory links must survive selection.
// Keep identity indices until the first hidden entry. A vanilla strip needs
// no storage or extra pass. The suffix is built during native reconciliation.
class StripView {
    int firstHidden{-1};
    std::vector<int> suffix;
public:
    void Reset() { firstHidden = -1; suffix.clear(); }
    bool Mapped() const { return firstHidden >= 0; }
    void Observe(int index, bool show) {
        if (!Mapped()) {
            if (!show) firstHidden = index;
        } else if (show) suffix.push_back(index);
    }
    int Visible(int count) const {
        return Mapped() ? firstHidden + int(suffix.size()) : count;
    }
    int Source(int index, int count) const {
        if (unsigned(index) >= unsigned(Visible(count))) return count;
        return !Mapped() || index < firstHidden ? index : suffix[index - firstHidden];
    }
};

constexpr bool Show(bool selected, bool special, bool offered, bool selectedOnly) {
    return special || (selected ? offered : !selectedOnly);
}

bool Filtered();
int Visible(int tab, int count);
int Source(int tab, int index, int count);
}
