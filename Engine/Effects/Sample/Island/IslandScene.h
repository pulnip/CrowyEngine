#pragma once

// Read by C++ and Slang alike: literals only, each macro the components of one
// value.

#define ISLAND_RADII 9.0f, 2.8f, 7.0f
#define ISLAND_CENTER_Y -2.0f

// 38 deg from +z toward +x, 20 deg up
#define ISLAND_TO_MOON 0.578533f, 0.342020f, 0.740488f
#define ISLAND_MOON_COLOR 0.55f, 0.65f, 1.0f
#define ISLAND_MOON_INTENSITY 0.45f
// wider than the real moon's 0.26 deg, so it reads at 720 rows
#define ISLAND_MOON_DISC_RADIUS 0.0105f
#define ISLAND_MOON_DISC 3.0f, 2.9f, 2.7f

#define ISLAND_SKY_ZENITH 0.004f, 0.006f, 0.016f
#define ISLAND_SKY_HORIZON 0.024f, 0.031f, 0.062f
#define ISLAND_FAR_SEA 0.010f, 0.014f, 0.030f

// radians a pixel spans at the frame's center: 2 tan 30 deg over 720 rows
#define ISLAND_PIXEL_ANGLE 0.00160375f

#define ISLAND_FIRE 0.0f, 0.8f, 0.0f
#define ISLAND_FIRE_LIGHT 0.0f, 1.05f, 0.0f
#define ISLAND_COALS_TOP_Y 0.86f
#define ISLAND_COALS_HALF 0.16f
#define ISLAND_LOG_BASE_Y 0.83f
#define ISLAND_LOG_CIRCLE 0.36f
#define ISLAND_LOG_CROSSING_Y 1.55f
#define ISLAND_BREATH_SLOW 241u
#define ISLAND_BREATH_SLOW_DEPTH 0.12f
#define ISLAND_BREATH_FAST 854u
#define ISLAND_BREATH_FAST_DEPTH 0.06f

#define ISLAND_TIPI_FACETS 10u
#define ISLAND_TIPI_FIRST_POLE 2.80998f
#define ISLAND_TIPI_RADIUS 1.8f
#define ISLAND_TIPI_BASE_Y 0.65f
#define ISLAND_TIPI_APEX_Y 4.45f
#define ISLAND_TIPI_CANVAS_TOP_Y 3.92f
#define ISLAND_TIPI_OPEN_FACETS 3u

// m/s across x and z
#define ISLAND_WIND 1.15f, 0.38f
#define ISLAND_GUST 1.8f
