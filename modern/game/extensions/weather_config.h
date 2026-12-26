// SPDX-License-Identifier: GPL-3.0-or-later
// Pure display configuration, adapted from Phobos-Mix Misc/Weather.cpp.
#pragma once
#ifndef YR_WEATHER_CONFIG_API
#define YR_WEATHER_CONFIG_API
#include <stdint.h>
#pragma pack(push,8)
typedef struct YR_WeatherKindV1 {
	int32_t density;
	int32_t vLo, vHi;
	int32_t aLo, aHi;
	int32_t lenLo, lenHi;
	int32_t sizeLo, sizeHi;
	int32_t windLo, windHi;
	int32_t spread;
	int32_t sway;
	int32_t bigRate;
	int32_t splashLo, splashHi;
	int32_t splashRate;
	int32_t head;
	int32_t lit;
	int32_t alwaysParticle;
	int32_t fade;
	int32_t tailSmoke;
	int32_t plume;
	int32_t smokeLo, smokeHi;
	int32_t colA[3], colB[3], colC[3];
} YR_WeatherKindV1;
typedef struct YR_WeatherConfigV1 {
	int32_t speedScale;
	int32_t imageSpeed;


	int32_t smokeLifeLo, smokeLifeHi;
	int32_t smokeALo, smokeAHi;
	int32_t smokeR;
	int32_t smokeGrowLo, smokeGrowHi;
	int32_t rippleLo, rippleHi;
	int32_t powderLifeLo, powderLifeHi;
	int32_t lightMix;

	int32_t cloudOpacity;
	int32_t cloudScale;
	int32_t cloudSpeedX, cloudSpeedY;
	int32_t cloudStyle;
	int32_t cloudFogFloor;


	int32_t thFlash;
	int32_t thBolt;
	int32_t thVol;
	int32_t thLo, thHi;
	int32_t rainVol;
	int32_t rainSnd;
	int32_t snowVol;
	int32_t snowSnd;
	int32_t thCol[3];
	char thSnd[3][24];
	char rainName[24];
	char snowName[24];

	int32_t smokeLight[3], smokeDark[3];
} YR_WeatherConfigV1;
typedef struct YR_WeatherDetailV1 {
    YR_WeatherConfigV1 cfg;
    YR_WeatherKindV1 kind[3];
    uint32_t cloud_styles;
    int32_t draw_mode; // 0 image, 1 particle
} YR_WeatherDetailV1;
#pragma pack(pop)

#endif // YR_WEATHER_CONFIG_API
