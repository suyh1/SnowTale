#pragma once
#include "canvas.hpp"
#include "themes.hpp"

void drawMotif(Canvas& c, const Theme& t, Motif motif, float x, float y, float size);
void drawOffering(Canvas& c, ThemeId id, float x, float y, float size);
void drawSeasonStand(Canvas& c, ThemeId id, float x, float floor, int ornaments, float size);
void drawProcession(Canvas& c, const Theme& t, float x, float y, float time);
void drawDrift(Canvas& c, const Theme& t, float x, float y, float radius, float phase);
void drawSeasonBuddy(Canvas& c, const Theme& t, int kind, float x, float floor, float stride, bool floating);
