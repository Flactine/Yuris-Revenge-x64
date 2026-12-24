// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cmath>
#include <climits>

namespace GameExtensions::Battle::Gather {
constexpr int Amount(int overlay,int requested) noexcept {
    if (overlay<0 || overlay>255 || requested<0) return 0;
    return requested && requested<=overlay ? requested : overlay+1;
}
// Same credit and fractional stock ceiling as Economy::Engine::PostCredits.
// Refuse partial settlement before reducing the cell (including its last level).
inline bool Fits(double cash,int balance,double stock) noexcept {
    return std::isfinite(stock) && stock>=0 && std::isfinite(cash) &&
        cash<=INT_MAX && cash>= -INT_MAX &&
        (cash<=0 || cash+balance+std::ceil(stock)<=0x7fffff80) &&
        (cash>=0 || -cash<=balance);
}
inline bool Price(int quantity,int price,double multiplier,int purifiers,double bonus,
                  int balance,double stock,int& result) noexcept {
    if (quantity<=0 || price<=0 || purifiers<0 || !std::isfinite(stock) || stock<0 ||
        !std::isfinite(multiplier) || !std::isfinite(bonus)) return false;
    const auto cash=std::round(double(quantity)*price*multiplier*(1.+purifiers*bonus));
    if (!Fits(cash,balance,stock)) return false;
    result=int(cash);
    return true;
}
}
