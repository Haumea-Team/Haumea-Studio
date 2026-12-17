#pragma once

#include <string>
#include <vector>

// Asset Browser filters, combined with the search and category; session-only,
// named presets saved with the settings. Facts come from modelmeta.

enum ObjectSort { SORT_ID, SORT_NAME, SORT_SIZE, SORT_POLYGONS, SORT_DRAW_DISTANCE, SORT_RECENT, NUM_OBJECT_SORTS };

bool ObjectPassesFilters(int id);
bool ObjectFiltersActive(void);
void SortObjectResults(int *ids, int n);
// Filters button (warning tint and count while hiding models), its natural
// width, and the panel: active chips always, filters while open.
void uiObjectFiltersButton(float width);
float ObjectFiltersButtonWidth(void);
bool ObjectFiltersOpen(void);
void uiObjectFiltersPanel(void);

// Presets, one settings line each ("name|key=value;...").
int NumObjectFilterPresets(void);
std::string GetObjectFilterPresetLine(int i);
void AddObjectFilterPresetLine(const char *line);

// For the agent and tests: the filters as key=value;... and back. Keys:
// width, depth, height, volume, footprint (min-max metres, either side
// empty), source (gta,samp,custom), ide, collision (with, without),
// two_sided, lod (hd, lod), has_lod, draw_distance, type (dynamic, breakable,
// timed, animated, upgrade, building, interior, exterior, alpha), hour,
// txd, texture, polygons, materials, city (los_santos, san_fierro,
// las_venturas, countryside, interiors, not_placed), zone, mine (favourites,
// recent, open_map, workspace), sort (id, name, size, polygons,
// draw_distance, recent), descending.
std::string GetObjectFiltersText(void);
bool SetObjectFiltersText(const char *text, std::string *error);
void ClearObjectFilters(void);
// Models passing filters given as text (name: substring), in sort order; count, or -1 with error.
int FilterModels(const char *text, const char *name, std::vector<int> &out, std::string *error);
