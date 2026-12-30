// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <climits>
#include <cstdint>

namespace YR::ECS {
// A selection is consumed synchronously. No pointer into a plugin's borrowed
// reply, an animation list or a native object survives selection.
struct CombatArt {
    enum class Source { None, Splash, Lightning, Explosion, Custom };
    Source source=Source::None;
    int index=0;

    static int Magnitude(int damage) {
        return damage==INT_MIN ? INT_MAX : damage<0 ? -damage : damage;
    }

    template<class UnderBridge,class Surface>
    static bool SplashEligible(bool water,bool conventional,int z,UnderBridge bridge,Surface ceiling) {
        return water && conventional && !bridge() && z<ceiling();
    }

    // Clamp the index rather than computing (count * step - 1).
    static int Band(unsigned damage,int step,int count) {
        if (step<=0 || count<=0) return -1;
        const auto band=damage/unsigned(step);
        return band<unsigned(count) ? int(band) : count-1;
    }

    template<class Registry>
    static bool ValidList(const std::int32_t* ids,unsigned count,Registry& types) {
        if (!ids || !count) return false;
        // A bad tail invalidates the entire proposal before any random draw.
        for (unsigned i=0;i<count;++i) {
            const int id=ids[i];
            auto* type=unsigned(id)<unsigned(types.Count()) ? types[id] : nullptr;
            if (!type || (type->End<0 && !type->Get_Image_Data())) return false;
        }
        return true;
    }

    template<class Draw>
    static int Pick(int count,Draw draw) {
        return count>1 ? draw(0,count-1) : 0;
    }

    // An explicit omission also suppresses the fallback. The SDK validates
    // the bound and damage step before the host consumes this borrowed list.
    template<class Registry,class Draw>
    static CombatArt Water(int damage,int nativeCount,bool omit,const std::int32_t* ids,
                           unsigned count,int step,Registry& types,Draw draw) {
        if (omit) return {};
        if (ValidList(ids,count,types)) {
            const int index=step>0 ? Band(damage,step,int(count)) : Pick(int(count),draw);
            return {Source::Custom,ids[index]};
        }
        return nativeCount>0 ? CombatArt{Source::Splash,Band(damage,35,nativeCount)} : CombatArt{};
    }

    template<class Draw>
    static CombatArt Ground(int damage,bool lightning,int count,bool electromagnetic,Draw draw) {
        if (lightning) return {Source::Lightning};
        if (count<=0) return {};
        // Native EM always calls its picker, even for a singleton.
        return {Source::Explosion,electromagnetic ? draw(0,count-1) : Band(damage,25,count)};
    }
};

struct CombatLight {
    int size;
    unsigned flags;

    template<class LocalDraw>
    static bool Style(int mode,double skip,bool detail,unsigned& flags,LocalDraw draw) {
        if (mode<0) return detail;
        if (!mode || skip==1. || (skip>0. && draw(0,999999)<skip*1000000.)) return false;
        if (mode==2) flags=(flags&~15u)|1u;
        return true;
    }

    static int Size(int damage,float scale) {
        if (scale>0.f) return scale>=1.f ? 63 : int(scale*63.f);
        // Preserve the native 32-bit shift, including large mod damage values.
        const int size=int(unsigned(damage)<<6)>>8;
        return size<21 ? 21 : size>63 ? 63 : size;
    }

    // A positive explicit scale may round to size zero. Only -1 means veto.
    template<class StyleQuery,class FlashQuery>
    static CombatLight Select(int damage,float scale,unsigned flags,bool detailed,bool fps,
                              StyleQuery style,FlashQuery flash) {
        const bool detail=(detailed && fps) || (flags&15u);
        if (!style(detail,fps,flags) || !flash(flags)) return {-1,flags};
        return {Size(damage,scale),flags};
    }
};
}
