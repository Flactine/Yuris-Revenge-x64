// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
namespace GameExtensions::Heading {
// Preserve the actual point on the dispatch stack, even through nested
// SendMessage. Map picking still uses the transformed game coordinates.
struct GesturePixels {
    int x,y;
    const GesturePixels* previous;
    static inline thread_local const GesturePixels* current=nullptr;
    GesturePixels(int a,int b,bool mouse):x(a),y(b),previous(current) { current=mouse ? this : nullptr; }
    ~GesturePixels() { current=previous; }
    static void read(int& a,int& b) {
        if (current) { a=current->x;b=current->y; }
    }
};
}
