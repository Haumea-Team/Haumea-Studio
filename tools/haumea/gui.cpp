#include "haumea.h"
#include "mapsettings.h"
#include "checkpoints.h"
#include "particles.h"
#include "discordpresence.h"
#include "coordinatepin.h"
#include "layoutpaths.h"
#include "documentxml.h"
#include "crashreports.h"
#include "telemetry.h"
#include "editoricons.h"
#include "trains.h"
#include "textdraws.h"
#include "namaka.h"
#include "multiplayer.h"
#include "agentbridge.h"
#include "terminal.h"
#include "samp_loader.h"
#include "autocol.h"
#include "modloader.h"
#include "imgui/imgui_internal.h"
#include "categories.h"
#include "updater.h"
#include "icons.h"
#include "modelmeta.h"
#include "objfilters.h"
#include "browserdiscovery.h"
#include "modelquery.h"
#include "rec.h"
#include "anim.h"
#include "npcpreview.h"
#include "testserver.h"
#include "interiors.h"
#include "maptools.h"
#include "areas.h"
#include "radarart.h"
#include "encoding.h"
#include "pawneditor.h"
#include "lucide_icons.h"
#include "shortcuts.h"
#include "version.h"
#include "versionutil.h"
#include "mapcheck.h"
#include "playerview.h"
#include "buildreplay.h"
#include "selftest.h"
#include "i18n.h"
#include "keycast.h"
#include "radar.h"
#include "camerapath.h"
#include "clientscreens.h"
#include "memoryuse.h"
#include "autosave.h"
#include "communityprefabs.h"
#include <chrono>
#include <deque>
#include <mutex>
#include <time.h>
#ifdef LIBRW_GLFW
#include <GLFW/glfw3.h>
#endif
#include "materialtext.h"
#include "workspace.h"
#include "wiki_data.h"
#include "gxt.h"
#include "serverdownload.h"
#include <algorithm>
#include <map>
#include <set>
#include <unordered_map>
#include <cmath>
#include <ctime>

#include <string>
#include <unordered_set>
#include <vector>
#include <sys/stat.h>

#ifdef _WIN32
#include <windows.h>
#include <commdlg.h>
#include <psapi.h>
#pragma comment(lib, "Psapi.lib")
#else
#include <dirent.h>
#endif

// SA-MP and open.mp take one weather ID (SetWeather); 0-20 are the
// game's own, higher IDs only give glitched colours.
static const int SAMP_NUM_WEATHERS = 21;

static bool showEditorWindow;
static bool showInstanceWindow = true;
static bool showLogWindow;
static bool showHelpWindow;
static bool gCameraHintDone;	// the camera hint over the 3D view, until the camera has been moved once
static bool showShortcutsWindow;

static bool showTimeWeatherWindow;
static bool showViewWindow;
static bool showBrowserWindow = true;
static bool showDiffWindow;
static bool showMapObjectsWindow = true;
static bool showSavedSelectionsWindow;
static bool showHistoryWindow;
static bool showTextureBrowserWindow;
static bool showPawnCodeWindow;
static bool showToolsWindow;
static bool showLicensesWindow;
static bool showPreferencesWindow;
static bool showMapCheckWindow;
static bool showNodesWindow;
static bool showTestServerWindow;
static bool showInteriorsWindow;
static bool showMapSettingsWindow;
static bool showCameraPathWindow;
static bool gClientScreensMode;	// read it with InClientScreensMode
static bool showNamakaWindow;
static bool showMultiplayerWindow;
static bool showTerminalWindow;
static bool gPanelSnap = true;
static bool gResetPanelLayout;
static bool gSaNodeJustSelected;
static bool gBrowserIdeListDirty = true;
static char gEditorCameraName[256] = "default";

// Autosave of the open map, separate from the map file itself.
static bool gAutosaveEnabled = true;
static int gAutosaveIntervalSeconds = 180;
static int gAutosaveKeepCount = 10;
static float gAutosaveSecondsSinceLastRun = 0.0f;
static float gAutosaveSecondsSinceLastChange = 0.0f;
static uint32 gAutosaveLastSeenSeq = 0;
static uint32 gAutosaveLastSavedSeq = 0;
static int gCustomImportPreferredStartId = 18631;

static ImGuiTextFilter gEditorModelFilter;
static ImGuiTextFilter gEditorTxdFilter;
static bool gEditorHighlightMatches;
static std::vector<ObjectInst*> gEditorFilteredInstances;
static std::string gEditorCachedModelFilter;
static std::string gEditorCachedTxdFilter;
static uint32 gEditorCachedInstanceChangeSeq = (uint32)-1;
static CPtrNode *gEditorCachedInstancesFirst;

static ImGuiTextFilter gBrowserCategoryFilter;
static ImGuiTextFilter gBrowserIdeFilter;
static ImGuiTextFilter gBrowserSearchFilter;
static ImGuiTextFilter gBrowserFavFilter;
static ImGuiTextFilter gMaterialTextureFilter;
static ImGuiTextFilter gMaterialTxdFilter;
static ImGuiTextFilter gBrowserPrefabFilter;
// Edits in the Object Info panel go to the whole selection.
static bool gBatchEditSelection = true;
// Labels, tags and gang zone outlines in the viewport.
static bool gRenderSampElements = true;
static void uiSelectedInstances(std::vector<ObjectInst*> &out);
static void uiBatchEditHeader(ObjectInst *inst);

enum { BROWSER_CATEGORY_RECENT = -2, BROWSER_CATEGORY_ALL = -1 };
static int gBrowserSelectedCategory = BROWSER_CATEGORY_RECENT;
// What the Objects shelf lists: map objects, skins or vehicles, never mixed.
enum { BROWSER_KIND_OBJECTS, BROWSER_KIND_SKINS, BROWSER_KIND_VEHICLES, BROWSER_KIND_PARTICLES, BROWSER_NUM_KINDS };
static int gBrowserKind = BROWSER_KIND_OBJECTS;
static char gBrowserSelectedIde[256];
static bool gBrowserThumbnailView = true;
static float gBrowserTileSize = 7.0f;	// minimum tile width in font heights
static bool gBrowserTabRestorePending;
static bool gBrowserPrefabListDirty = true;
static int gBrowserSelectedPrefab = -1;	// in gBrowserPrefabs
// The prefab library (see refreshBrowserPrefabList).
static std::vector<PrefabListing> gBrowserPrefabs;
static std::string gBrowserPrefabFolder;	// shown folder and its subfolders; "" all
static void refreshBrowserPrefabList(void);
static int gDiffFilter;
static int gRenderMode;
static char gPawnSavePath[1024];	// the open map; empty while untitled
enum { MAX_RECENT_MAPS = 10 };
static char gRecentMaps[MAX_RECENT_MAPS][1024];
static int gNumRecentMaps;
static bool gReopenLastMap = true;
static bool gShowStartGuide = true;
static bool gOpenCommandSearch;	// Ctrl+K, the menu bar's search, Help
// Getting started, in the 3D view's corner: the first steps done (bits of
// GS_*), GS_CLOSED once hidden. New users see it; for those who already had
// the camera hint done it starts closed (see the settings).
enum { GS_LOOK = 1, GS_PLACE = 2, GS_MOVE = 4, GS_SAVE = 8, GS_SEARCH = 16, GS_ALL = 31, GS_CLOSED = 128 };
static int gGettingStarted;
static bool gGettingStartedRead;	// the setting was there (test runs start it closed otherwise)
static bool gShowTextDrawsHint = true;
static bool gShowCodeHint = true;
static ImVec2 gTextDrawsHintAnchor, gCodeHintAnchor;
static float gUiScale = 1.0f;
static int gPawnSaveFormat = PAWN_CODE_NATIVE;
static uint32 gPawnLastSavedChangeSeq;
static bool gOpenSavePawnAs;
static bool gShowSavePawnAs;

struct MaterialTextureChoice
{
	int txdSlot;
	int sourceModel;
	int textureDictionarySlot;
	int textureIndex;
	char txdName[MODELNAMELEN];
	char textureName[PAWN_TEXTURE_NAME_LEN];
};
static std::vector<MaterialTextureChoice> gMaterialTextureChoices;
static ObjectInst *gMaterialTextureBrowserInst;
static int gMaterialTextureBrowserSlot = -1;
static bool gOpenMaterialTexturePopup;
static int gMaterialTextureBrowserTxd = -1;
static ObjectMaterialOverride gMaterialTextureBrowserInitial;

static const int MAX_INTERIOR_AREA_CODE = 255;


enum BrowserTabId
{
	BROWSER_TAB_CATEGORIES,
	BROWSER_TAB_IDE,
	BROWSER_TAB_SEARCH,
	BROWSER_TAB_FAVOURITES,
	BROWSER_TAB_PREFABS,
	BROWSER_TAB_MAP,
	BROWSER_TAB_ELEMENTS
};
static int gBrowserActiveTab = BROWSER_TAB_CATEGORIES;
enum BrowserElementFeature {
	BROWSER_CHARACTERS, BROWSER_PATHS, BROWSER_MARKERS, BROWSER_TEXT_AUDIO, BROWSER_ZONES
};
static int gBrowserElementFeature = BROWSER_CHARACTERS;
static int gBrowserElementKind = SAMP_ELEMENT_ACTOR;
static bool gCopyableTextCopiedThisFrame;


static bool gSavedWindowStateLoaded;
static bool gSavedWindowPlacementValid;
static bool gSavedWindowPlacementApplied;
static int gSavedWindowX;
static int gSavedWindowY;
static int gSavedWindowWidth = 1280;
static int gSavedWindowHeight = 800;
static bool gSavedWindowMaximized;
static float gSettingsAutosaveSeconds;
static bool gPersistentSettingsLoaded;
// Off: Reload Game Files asks only when there are unsaved changes.
static bool gConfirmReloadGame = false;
static const int SAVE_SETTINGS_VERSION = 13;
static std::string gWindowTitle;	// the window's title, also shown in our own title bar

static void loadSaveSettings(void);
static void saveSaveSettings(void);
static void normalizePersistentSettings(void);
static void finishTransformPanelEdit(void);
enum MapAction { MAP_ACTION_NONE, MAP_ACTION_NEW, MAP_ACTION_OPEN, MAP_ACTION_QUIT };
static void requestMapAction(int action, const char *path = nil);
static bool mapHasUnsavedChanges(void);
static const char *currentMapName(void);
static void countMapContents(int *objects, int *removed);
static void uiMapObjectsList(void);
static bool splitSettingLine(const char *line, char *key, size_t keySize, const char **value);
static bool parseBoolSetting(const char *value, bool *out);
static bool parseIntSetting(const char *value, int *out);
static bool savePawnMap(void);
// Saved selections (defined with the map's open and save, below).
struct SavedSelection
{
	std::string name;
	std::vector<ObjectInst*> objects;
};
static std::vector<SavedSelection> gSavedSelections;
static bool gOpenSaveSelection;
static std::unordered_set<ObjectInst*> uiLiveInstances(void);
static int uiSavedSelectionCount(const SavedSelection &set, const std::unordered_set<ObjectInst*> &live);
static void uiSelectSavedSelection(const SavedSelection &set, bool add);
static void uiSaveSelectionPopup(void);
static void uiSharePrefabPopup(void);
static std::string gSharePrefabPath, gSharePrefabName, gSharePrefabTags;
static bool gOpenSharePrefab;
static void uiRunShortcut(int action);
static void uiStatusLine(bool ok, const char *text);
static bool uiSameElementKind(const ObjectInst *a, const ObjectInst *b);
static void uiOpenObjectDiscovery(int model, bool similar, const char *ids = nil);
static bool gBrowserDiscoveryFocusPending;
static void uiWorkspaceNavigation(void);
static void uiWorkspaceNewHints(void);
static int uiSelectionCount(void);
// --profile: frame times are measured for a while after the map opens.
static FILE *gProfileReport;
static int gProfileFrames = -1;
static void uiMapCheckBefore(const char *action);
// A shortcut's keys for hint text, from the shortcut table.
static const char*
uiKey(int action)
{
	const char *label = ShortcutLabel(action);
	return label[0] ? label : _("no key");
}
static void uiSavePawnAsPopup(void);

static const char*
cameraMouseButtonName(int button)
{
	switch(button){
	case 1: return "LMB";
	case 2: return "MMB";
	case 3: return "RMB";
	default: return "?";
	}
}

static int
cameraBrushLookButton(void)
{
	// Brush painting owns LMB, so an LMB camera preference uses RMB while
	// brushing. This mirrors the camera input path in camera.cpp.
	return gCameraLookButton == 1 ? 3 : gCameraLookButton;
}

static int
cameraActiveLookButton(void)
{
	return gBrushMode ? cameraBrushLookButton() : gCameraLookButton;
}
static const char *pathFilename(const char *path);


static uint32
sanitizeAASamples(uint32 samples, uint32 maxSamples = 0)
{
	if(samples <= 1)
		return 1;

	switch(samples){
	case 2:
	case 4:
	case 8:
	case 16:
		break;
	default:
		return 1;
	}

	if(maxSamples > 1){
		while(samples > maxSamples && samples > 1)
			samples >>= 1;
		if(samples < 2)
			return 1;
	}

	return samples;
}

static const char*
getAASamplesLabel(uint32 samples)
{
	switch(samples){
	case 1: return _("Off");
	case 2: return "2x MSAA";
	case 4: return "4x MSAA";
	case 8: return "8x MSAA";
	case 16: return "16x MSAA";
	default: return _("Custom");
	}
}

void
LoadInitialAntialiasingSettings(void)
{
	FILE *f;
	char line[1024];
	char key[128];
	const char *value;
	int intValue;

	gRequestedAASamples = 1;

	f = fopenHaumeaDataRead("savesettings.txt", "savesettings.txt");
	if(f == nil)
		return;

	while(fgets(line, sizeof(line), f)){
		if(!splitSettingLine(line, key, sizeof(key), &value))
			continue;
		if(strcmp(key, "aa_samples") == 0 && parseIntSetting(value, &intValue)){
			gRequestedAASamples = sanitizeAASamples((uint32)max(intValue, 1));
			break;
		}
	}

	fclose(f);
}

int gRendererChoice = RENDERER_AUTO;
bool gRendererGlFailed;

static const char *rendererNames[] = { "auto", "opengl", "d3d9" };

static void
parseRendererSetting(const char *key, const char *value)
{
	bool boolValue;
	char name[16];
	if(strcmp(key, "renderer") == 0){
		if(sscanf(value, "%15s", name) == 1)
			for(int i = 0; i < IM_ARRAYSIZE(rendererNames); i++)
				if(strcmp(name, rendererNames[i]) == 0)
					gRendererChoice = i;
	}else if(strcmp(key, "renderer_gl_failed") == 0){
		// Only ever set here: a start told it OpenGL failed keeps that.
		if(parseBoolSetting(value, &boolValue) && boolValue)
			gRendererGlFailed = true;
	}
}

// Before any window: main.cpp picks the exe from these.
void
LoadInitialRendererSettings(void)
{
	FILE *f = fopenHaumeaDataRead("savesettings.txt", "savesettings.txt");
	if(f == nil)
		return;
	char line[1024], key[128];
	const char *value;
	while(fgets(line, sizeof(line), f))
		if(splitSettingLine(line, key, sizeof(key), &value))
			parseRendererSetting(key, value);
	fclose(f);
}

static int
getDefaultCustomImportStartId(void)
{
	return isSA() ? 18631 : 0;
}

static void
sanitizeCustomImportSettings(void)
{
	if(gCustomImportPreferredStartId < 0 || gCustomImportPreferredStartId >= NUMOBJECTDEFS)
		gCustomImportPreferredStartId = getDefaultCustomImportStartId();
}

static const char*
skipSpaces(const char *p)
{
	while(*p && isspace((unsigned char)*p))
		p++;
	return p;
}

static bool
splitSettingLine(const char *line, char *key, size_t keySize, const char **value)
{
	size_t len;
	const char *p = skipSpaces(line);
	if(*p == '\0' || *p == '#')
		return false;

	len = 0;
	while(p[len] && !isspace((unsigned char)p[len]))
		len++;
	if(len == 0 || len >= keySize)
		return false;

	memcpy(key, p, len);
	key[len] = '\0';
	*value = skipSpaces(p + len);
	return true;
}

static bool
parseIntSetting(const char *value, int *out)
{
	return sscanf(skipSpaces(value), "%d", out) == 1;
}

static bool
parseFloatSetting(const char *value, float *out)
{
	return sscanf(skipSpaces(value), "%f", out) == 1;
}

static bool
parseBoolSetting(const char *value, bool *out)
{
	int i;
	if(!parseIntSetting(value, &i))
		return false;
	*out = i != 0;
	return true;
}

static bool
parseVec3Setting(const char *value, rw::V3d *out)
{
	return sscanf(skipSpaces(value), "%f %f %f", &out->x, &out->y, &out->z) == 3;
}

static bool
parseQuotedStringValue(const char *value, char *out, size_t outSize, const char **after = nil)
{
	size_t len = 0;
	const char *p = skipSpaces(value);
	if(*p != '"' || outSize == 0)
		return false;
	p++;

	while(*p && *p != '"'){
		char c = *p++;
		if(c == '\\'){
			c = *p++;
			if(c == '\0')
				return false;
			switch(c){
			case 'n': c = '\n'; break;
			case 'r': c = '\r'; break;
			case 't': c = '\t'; break;
			case '\\':
			case '"':
				break;
			default:
				break;
			}
		}
		if(len + 1 < outSize)
			out[len++] = c;
	}
	if(*p != '"')
		return false;

	out[len] = '\0';
	if(after)
		*after = p + 1;
	return true;
}

static void
writeQuotedSetting(FILE *f, const char *key, const char *value)
{
	fprintf(f, "%s \"", key);
	if(value){
		for(const char *p = value; *p; p++){
			switch(*p){
			case '\\':
			case '"':
				fputc('\\', f);
				fputc(*p, f);
				break;
			case '\n':
				fputs("\\n", f);
				break;
			case '\r':
				fputs("\\r", f);
				break;
			case '\t':
				fputs("\\t", f);
				break;
			default:
				fputc(*p, f);
				break;
			}
		}
	}
	fputs("\"\n", f);
}

static void
setTextFilterValue(ImGuiTextFilter &filter, const char *value)
{
	if(value == nil || value[0] == '\0'){
		filter.Clear();
		return;
	}
	strncpy(filter.InputBuf, value, IM_ARRAYSIZE(filter.InputBuf)-1);
	filter.InputBuf[IM_ARRAYSIZE(filter.InputBuf)-1] = '\0';
	filter.Build();
}

static void
loadWindowStateFromSettingsFile(void)
{
	FILE *f;
	char line[512];
	char key[128];
	const char *value;
	bool haveWindowX = false;
	bool haveWindowY = false;

	if(gSavedWindowStateLoaded)
		return;
	gSavedWindowStateLoaded = true;

	f = fopenHaumeaDataRead("savesettings.txt", "savesettings.txt");
	if(f == nil)
		return;

	while(fgets(line, sizeof(line), f)){
		if(!splitSettingLine(line, key, sizeof(key), &value))
			continue;
		if(strcmp(key, "window_width") == 0){
			parseIntSetting(value, &gSavedWindowWidth);
		}else if(strcmp(key, "window_height") == 0){
			parseIntSetting(value, &gSavedWindowHeight);
		}else if(strcmp(key, "window_x") == 0){
			haveWindowX = parseIntSetting(value, &gSavedWindowX);
		}else if(strcmp(key, "window_y") == 0){
			haveWindowY = parseIntSetting(value, &gSavedWindowY);
		}else if(strcmp(key, "window_maximized") == 0){
			parseBoolSetting(value, &gSavedWindowMaximized);
		}
	}
	fclose(f);

	gSavedWindowWidth = clamp(gSavedWindowWidth, 640, 8192);
	gSavedWindowHeight = clamp(gSavedWindowHeight, 480, 8192);
	gSavedWindowPlacementValid = haveWindowX && haveWindowY;
}

void
LoadInitialEditorWindowState(int *width, int *height)
{
	loadWindowStateFromSettingsFile();
	if(width)
		*width = gSavedWindowWidth;
	if(height)
		*height = gSavedWindowHeight;
}

void
OnEditorWindowResized(int width, int height)
{
#ifdef LIBRW_GLFW
	// UpdateEditorWindowState keeps the normal (unmaximized) size instead;
	// saving every resize would store a maximized window's size as normal.
	(void)width;
	(void)height;
#else
	gSavedWindowWidth = clamp(width, 1, 8192);
	gSavedWindowHeight = clamp(height, 1, 8192);
#endif
}

#ifdef LIBRW_GLFW
static GLFWwindow*
getEditorGlfwWindow(void)
{
	return engineOpenParams.window ? *engineOpenParams.window : nil;
}

// Wayland does not let applications read or set window positions; the
// compositor places windows.
static bool
glfwCanPositionWindows(void)
{
	return GlfwRuntimePlatform() != HAUMEA_GLFW_WAYLAND;
}

// Work area of the monitor whose work area contains the point, or of the
// primary monitor.
static void
glfwWorkAreaAt(int x, int y, bool usePoint, int *ax, int *ay, int *aw, int *ah)
{
	int count = 0;
	GLFWmonitor **monitors = glfwGetMonitors(&count);
	*ax = *ay = 0;
	*aw = 1280;
	*ah = 800;
	if(count <= 0)
		return;
	GLFWmonitor *chosen = monitors[0];
	glfwGetMonitorWorkarea(monitors[0], ax, ay, aw, ah);
	if(usePoint)
		for(int i = 0; i < count; i++){
			int mx, my, mw, mh;
			glfwGetMonitorWorkarea(monitors[i], &mx, &my, &mw, &mh);
			if(x >= mx && x < mx + mw && y >= my && y < my + mh){
				*ax = mx; *ay = my; *aw = mw; *ah = mh;
				chosen = monitors[i];
				break;
			}
		}
	// Wayland gives the monitor in pixels and windows in scaled units: with
	// display scaling the window would open bigger than the screen.
	if(!glfwCanPositionWindows()){
		float sx = 1.0f, sy = 1.0f;
		glfwGetMonitorContentScale(chosen, &sx, &sy);
		if(sx > 1.0f) *aw = (int)(*aw / sx);
		if(sy > 1.0f) *ah = (int)(*ah / sy);
	}
}

// The title bar and borders round the window: GLFW sizes and places its
// inside, so they have to fit on the monitor as well. Before the window has
// a frame (the borderless splash, or not shown yet) a usual one.
static void
glfwFrameExtents(GLFWwindow *window, int *l, int *t, int *r, int *b)
{
	*l = *t = *r = *b = 0;
	if(glfwGetWindowAttrib(window, GLFW_DECORATED) && glfwGetWindowAttrib(window, GLFW_VISIBLE))
		glfwGetWindowFrameSize(window, l, t, r, b);
	if(*l == 0 && *t == 0 && *r == 0 && *b == 0){
		*l = *r = *b = 8;
		*t = 32;
	}
}

// Where the editor window opens on the monitor, its frame included: the
// saved size if it fits, else the work area less the frame; the saved place
// kept on the monitor, else centred. Logged, for reports of windows that
// open too big or off the screen.
static void
fitEditorWindow(GLFWwindow *window, bool usePosition, int *x, int *y, int *width, int *height)
{
	int ax, ay, aw, ah, l, t, r, b;
	glfwWorkAreaAt(gSavedWindowX + 40, gSavedWindowY + 40, usePosition, &ax, &ay, &aw, &ah);
	glfwFrameExtents(window, &l, &t, &r, &b);
	int roomW = aw - l - r, roomH = ah - t - b;
	*width = max(min(gSavedWindowWidth, roomW), min(640, roomW));
	*height = max(min(gSavedWindowHeight, roomH), min(480, roomH));
	*x = ax + l + (roomW - *width) / 2;
	*y = ay + t + (roomH - *height) / 2;
	if(usePosition){
		*x = clamp(gSavedWindowX, ax + l, max(ax + l, ax + aw - r - *width));
		*y = clamp(gSavedWindowY, ay + t, max(ay + t, ay + ah - b - *height));
	}
	static bool logged;
	if(!logged){
		logged = true;
		log("Window: work area %d,%d %dx%d, frame %d %d %d %d; opens at %d,%d %dx%d%s\n", ax, ay, aw, ah,
			l, t, r, b, *x, *y, *width, *height, gSavedWindowMaximized ? ", maximized" : "");
	}
}
#endif

#ifdef _WIN32
static HWND
getEditorWindowHandle(void)
{
#ifdef RW_D3D9
	return (HWND)engineOpenParams.window;
#else
	return nil;
#endif
}
#endif

void
ApplyInitialEditorWindowState(void)
{
	loadWindowStateFromSettingsFile();
	if(gSavedWindowPlacementApplied)
		return;
	gSavedWindowPlacementApplied = true;

#if defined(LIBRW_GLFW)
	// The window was created at the saved size. Fit it to the monitor it
	// opens on (the size may come from a bigger screen or another scale),
	// put it back where it was or centre it, and restore maximized.
	GLFWwindow *window = getEditorGlfwWindow();
	if(window == nil)
		return;
	bool canPosition = glfwCanPositionWindows();
	bool usePosition = canPosition && gSavedWindowPlacementValid;
	int x, y, width, height;
	fitEditorWindow(window, usePosition, &x, &y, &width, &height);
	glfwSetWindowSize(window, width, height);
	if(canPosition)
		glfwSetWindowPos(window, x, y);
	gSavedWindowWidth = width;
	gSavedWindowHeight = height;
	if(gSavedWindowMaximized)
		glfwMaximizeWindow(window);
#elif defined(_WIN32)
	HWND hwnd = getEditorWindowHandle();
	if(hwnd && gSavedWindowPlacementValid){
		SetWindowPos(hwnd, nil, gSavedWindowX, gSavedWindowY,
			gSavedWindowWidth, gSavedWindowHeight,
			SWP_NOZORDER | SWP_NOACTIVATE);
		if(gSavedWindowMaximized)
			ShowWindow(hwnd, SW_MAXIMIZE);
	}
#endif
}

// The splash is a small borderless window in the middle of the screen; once
// the game is loaded it grows into the editor window (ExpandSplashWindow).
bool
BeginSplashWindow(int width, int height)
{
#if defined(LIBRW_GLFW)
	GLFWwindow *window = getEditorGlfwWindow();
	if(window == nil)
		return false;
	loadWindowStateFromSettingsFile();
	glfwSetWindowAttrib(window, GLFW_DECORATED, GLFW_FALSE);
	glfwSetWindowSize(window, width, height);
	if(glfwCanPositionWindows()){
		int ax, ay, aw, ah;
		bool usePosition = gSavedWindowPlacementValid;
		glfwWorkAreaAt(gSavedWindowX + 40, gSavedWindowY + 40, usePosition, &ax, &ay, &aw, &ah);
		glfwSetWindowPos(window, ax + (aw - width) / 2, ay + (ah - height) / 2);
	}
	return true;
#else
	(void)width;
	(void)height;
	return false;
#endif
}

// Where the editor window opens: the saved size and place, fitted to the
// monitor (as ApplyInitialEditorWindowState does). False without GLFW.
bool
GetInitialEditorWindowRect(int *x, int *y, int *width, int *height, bool *canPosition)
{
#if defined(LIBRW_GLFW)
	GLFWwindow *window = getEditorGlfwWindow();
	if(window == nil)
		return false;
	*canPosition = glfwCanPositionWindows();
	bool usePosition = *canPosition && gSavedWindowPlacementValid;
	fitEditorWindow(window, usePosition, x, y, width, height);
	if(gSavedWindowMaximized){
		// Grow to the whole work area, less the frame; maximizing afterwards is then seamless.
		int ax, ay, aw, ah, l, t, r, b;
		glfwWorkAreaAt(gSavedWindowX + 40, gSavedWindowY + 40, usePosition, &ax, &ay, &aw, &ah);
		glfwFrameExtents(window, &l, &t, &r, &b);
		*x = ax + l; *y = ay + t; *width = aw - l - r; *height = ah - t - b;
	}
	return true;
#else
	return false;
#endif
}

void
GetEditorWindowRect(int *x, int *y, int *width, int *height)
{
	*x = *y = 0;
	*width = sk::globals.width;
	*height = sk::globals.height;
#if defined(LIBRW_GLFW)
	GLFWwindow *window = getEditorGlfwWindow();
	if(window == nil)
		return;
	glfwGetWindowSize(window, width, height);
	if(glfwCanPositionWindows())
		glfwGetWindowPos(window, x, y);
#endif
}

void
SetEditorWindowRect(int x, int y, int width, int height, bool setPosition)
{
#if defined(LIBRW_GLFW)
	GLFWwindow *window = getEditorGlfwWindow();
	if(window == nil)
		return;
	glfwSetWindowSize(window, width, height);
	if(setPosition)
		glfwSetWindowPos(window, x, y);
#else
	(void)x; (void)y; (void)width; (void)height; (void)setPosition;
#endif
}

void
HideEditorWindow(void)
{
#if defined(LIBRW_GLFW)
	GLFWwindow *window = getEditorGlfwWindow();
	if(window)
		glfwHideWindow(window);
#endif
}

// The window is created hidden; the splash shows it once it has a frame.
void
ShowEditorWindow(void)
{
#if defined(LIBRW_GLFW)
	GLFWwindow *window = getEditorGlfwWindow();
	if(window && !IsBackgroundWorker() && !glfwGetWindowAttrib(window, GLFW_VISIBLE))
		glfwShowWindow(window);
#endif
}

void
SetEditorWindowDecorated(bool decorated)
{
	// Our own title bar stands in for the system's (titlebar.cpp).
	if(decorated && TitleBarOwned())
		return;
#if defined(LIBRW_GLFW)
	GLFWwindow *window = getEditorGlfwWindow();
	if(window)
		glfwSetWindowAttrib(window, GLFW_DECORATED, decorated ? GLFW_TRUE : GLFW_FALSE);
#else
	(void)decorated;
#endif
}

static void
sampleEditorWindowState(void)
{
#if defined(LIBRW_GLFW)
	// Remember the normal size and position, and whether it is maximized;
	// a maximized or minimized window keeps the last normal size.
	GLFWwindow *window = getEditorGlfwWindow();
	if(window == nil || !gSavedWindowPlacementApplied)
		return;
	if(glfwGetWindowAttrib(window, GLFW_ICONIFIED))
		return;
	gSavedWindowMaximized = glfwGetWindowAttrib(window, GLFW_MAXIMIZED) != 0;
	if(gSavedWindowMaximized)
		return;
	int width, height;
	glfwGetWindowSize(window, &width, &height);
	if(width > 0 && height > 0){
		gSavedWindowWidth = width;
		gSavedWindowHeight = height;
	}
	if(glfwCanPositionWindows()){
		glfwGetWindowPos(window, &gSavedWindowX, &gSavedWindowY);
		gSavedWindowPlacementValid = true;
	}
#elif defined(_WIN32)
	HWND hwnd = getEditorWindowHandle();
	if(hwnd){
		WINDOWPLACEMENT placement;
		placement.length = sizeof(placement);
		if(GetWindowPlacement(hwnd, &placement)){
			RECT rect = placement.rcNormalPosition;
			if(placement.showCmd == SW_SHOWMAXIMIZED){
				gSavedWindowMaximized = true;
			}else if(placement.showCmd == SW_SHOWMINIMIZED || placement.showCmd == SW_MINIMIZE ||
			          placement.showCmd == SW_SHOWMINNOACTIVE){
				gSavedWindowMaximized = (placement.flags & WPF_RESTORETOMAXIMIZED) != 0;
			}else{
				GetWindowRect(hwnd, &rect);
				gSavedWindowMaximized = false;
			}

			gSavedWindowX = rect.left;
			gSavedWindowY = rect.top;
			gSavedWindowWidth = max((int)(rect.right - rect.left), 1);
			gSavedWindowHeight = max((int)(rect.bottom - rect.top), 1);
			gSavedWindowPlacementValid = true;
		}
	}
#endif
}

// Called every frame. Besides sampling where the window is, it writes the
// settings file a moment after the window stopped moving or resizing, so the
// next start opens it in the same place and size even if nothing else in the
// settings ever changed (and after a crash or a kill).
void
UpdateEditorWindowState(void)
{
	static bool haveLast;
	static int lastX, lastY, lastW, lastH;
	static bool lastMax, lastValid, pending;
	static std::chrono::steady_clock::time_point changedAt;
	sampleEditorWindowState();
	if(!gSavedWindowPlacementApplied)
		return;
	bool same = haveLast && lastX == gSavedWindowX && lastY == gSavedWindowY &&
		lastW == gSavedWindowWidth && lastH == gSavedWindowHeight &&
		lastMax == gSavedWindowMaximized && lastValid == gSavedWindowPlacementValid;
	if(!haveLast){
		// The first sample is what was just loaded: nothing to write yet.
		haveLast = true;
		same = false;
		pending = false;
	}else if(!same){
		pending = true;
		changedAt = std::chrono::steady_clock::now();
	}
	lastX = gSavedWindowX; lastY = gSavedWindowY;
	lastW = gSavedWindowWidth; lastH = gSavedWindowHeight;
	lastMax = gSavedWindowMaximized; lastValid = gSavedWindowPlacementValid;
	if(pending && std::chrono::steady_clock::now() - changedAt > std::chrono::milliseconds(800)){
		pending = false;
		saveSaveSettings();
	}
}

static void
normalizePersistentSettings(void)
{
	currentHour = ((currentHour % 24) + 24) % 24;
	currentMinute = ((currentMinute % 60) + 60) % 60;
	if(params.numAreas > 0)
		currentArea = clamp(currentArea, 0, MAX_INTERIOR_AREA_CODE);
	else
		currentArea = 0;
	if(params.numWeathers > 0){
		Weather::oldWeather = clamp(Weather::oldWeather, 0, params.numWeathers-1);
		Weather::newWeather = clamp(Weather::newWeather, 0, params.numWeathers-1);
	}else{
		Weather::oldWeather = 0;
		Weather::newWeather = 0;
	}
	if(params.timecycle != GAME_III && params.numExtraColours > 0 && params.numHours > 0)
		extraColours = clamp(extraColours, -1, params.numExtraColours*params.numHours - 1);
	else
		extraColours = -1;
	Weather::interpolation = clamp(Weather::interpolation, 0.0f, 1.0f);
	TheCamera.m_fov = ClampCameraFov(TheCamera.m_fov);
	TheCamera.m_LODmult = clamp(TheCamera.m_LODmult, 0.5f, 3.0f);
	gFogMode = clamp(gFogMode, (int)FOG_GAME, (int)FOG_OFF);
	gStreamDistance = clamp(gStreamDistance, 50.0f, 5000.0f);
	gFrameLimit = gFrameLimit <= 0 ? 0 : clamp(gFrameLimit, 30, 360);
	gFlySpeed = clamp(gFlySpeed, 0.1f, 70.0f);
	gFlyFastMul = clamp(gFlyFastMul, 1.0f, 10.0f);
	gFlySlowMul = clamp(gFlySlowMul, 0.05f, 1.0f);
	gFovWheelStep = clamp(gFovWheelStep, 0.1f, 15.0f);
	gCameraLookButton = clamp(gCameraLookButton, 1, 3);
	gNeoLightMapStrength = clamp(gNeoLightMapStrength, 0.0f, 1.0f);
	gDayNightBalance = clamp(gDayNightBalance, 0.0f, 1.0f);
	gWetRoadEffect = clamp(gWetRoadEffect, 0.0f, 1.0f);
	gSaPedPathWalkerCount = clamp(gSaPedPathWalkerCount, 1, 32);
	gSaCarPathTrafficCount = clamp(gSaCarPathTrafficCount, 1, 32);
	gSaCarPathTrafficSpeedScale = clamp(gSaCarPathTrafficSpeedScale, 0.25f, 3.0f);
	gSaCarPathParkedCarCount = clamp(gSaCarPathParkedCarCount, 1, 24);
	gRenderMode = clamp(gRenderMode, 0, 2);
	gRenderOnlyHD = gRenderMode == 1;
	gRenderOnlyLod = gRenderMode == 2;
	gSelectionHighlightOpacity = clamp(gSelectionHighlightOpacity, 0, 100);
	gGizmoMode = gGizmoMode == GIZMO_ROTATE ? GIZMO_ROTATE : GIZMO_TRANSLATE;
	gObjectSnapDistance = clamp(gObjectSnapDistance, 0.01f, 10.0f);
	if(gGizmoSpace != GIZMO_LOCAL && gGizmoSpace != GIZMO_WORLD)
		gGizmoSpace = GIZMO_WORLD;
	gBrowserActiveTab = clamp(gBrowserActiveTab, (int)BROWSER_TAB_CATEGORIES, (int)BROWSER_TAB_ELEMENTS);
	gBrowserElementFeature = clamp(gBrowserElementFeature, (int)BROWSER_CHARACTERS, (int)BROWSER_ZONES);
	// The Search and In-this-map tabs were folded into Objects and the Map
	// Objects window; carry an old search over to the one search box.
	if(gBrowserActiveTab == BROWSER_TAB_SEARCH || gBrowserActiveTab == BROWSER_TAB_MAP){
		if(gBrowserActiveTab == BROWSER_TAB_SEARCH && gBrowserSearchFilter.IsActive())
			setTextFilterValue(gBrowserCategoryFilter, gBrowserSearchFilter.InputBuf);
		gBrowserActiveTab = BROWSER_TAB_CATEGORIES;
	}
	gBrowserSelectedCategory = clamp(gBrowserSelectedCategory, (int)BROWSER_CATEGORY_RECENT, NUM_OBJ_CATEGORIES-1);
	gBrowserKind = clamp(gBrowserKind, (int)BROWSER_KIND_OBJECTS, (int)BROWSER_NUM_KINDS-1);
	gDiffFilter = max(gDiffFilter, 0);
	params.alphaRef = clamp(params.alphaRef, 0, 255);

	switch(params.timecycle){
	case GAME_SA:
		if(gColourFilter == PLATFORM_XBOX)
			gColourFilter = PLATFORM_PC;
		if(gColourFilter != 0 && gColourFilter != PLATFORM_PS2 &&
		   gColourFilter != PLATFORM_PC)
			gColourFilter = PLATFORM_PC;
		break;
	case GAME_LCS:
		gRadiosity = false;
		if(gColourFilter != 0 && gColourFilter != PLATFORM_PS2 &&
		   gColourFilter != PLATFORM_PSP)
			gColourFilter = 0;
		break;
	case GAME_VCS:
		if(gColourFilter != 0 && gColourFilter != PLATFORM_PS2 &&
		   gColourFilter != PLATFORM_PSP)
			gColourFilter = 0;
		break;
	default:
		gColourFilter = 0;
		gRadiosity = false;
		break;
	}

	if(params.daynightPipe){
		if(gBuildingPipeSwitch != PLATFORM_PS2 &&
		   gBuildingPipeSwitch != PLATFORM_PC &&
		   gBuildingPipeSwitch != PLATFORM_XBOX)
			gBuildingPipeSwitch = PLATFORM_PS2;
	}else if(params.leedsPipe){
		if(gBuildingPipeSwitch != PLATFORM_NULL &&
		   gBuildingPipeSwitch != PLATFORM_PSP &&
		   gBuildingPipeSwitch != PLATFORM_PS2 &&
		   gBuildingPipeSwitch != PLATFORM_PC)
			gBuildingPipeSwitch = PLATFORM_PS2;
	}else
		gBuildingPipeSwitch = PLATFORM_PS2;

	// SA-MP and open.mp run the PC game: one weather at a time (SetWeather),
	// the PC building pipe and no PS2 radiosity. Overlays from the other
	// games' viewers are not offered any more, so old settings drop them.
	if(params.timecycle == GAME_SA){
		Weather::oldWeather = clamp(Weather::oldWeather, 0, SAMP_NUM_WEATHERS-1);
		Weather::newWeather = Weather::oldWeather;
		Weather::interpolation = 0.0f;
		extraColours = -1;
		gBuildingPipeSwitch = PLATFORM_PC;
		if(gColourFilter != 0)
			gColourFilter = PLATFORM_PC;
		gRadiosity = false;
		params.ps2AlphaTest = false;
	}
	gRenderZones = false;
	gRenderTimecycleBoxes = false;
	gRenderEffects = false;
	gRenderLegacyCarPaths = false;
	gRenderLegacyPedPaths = false;
	gRenderSaCarPathTraffic = false;
	gRenderSaCarPathParkedCars = false;
	gRenderSaPedPathWalkers = false;
	gRenderMode = 0;
	gRenderOnlyHD = false;
	gRenderOnlyLod = false;
}

static bool pathHasExtensionCi(const char *path, const char *ext);
static const char *pathFilename(const char *path);

static void
sanitizeAutosaveSettings(void)
{
	gAutosaveIntervalSeconds = clamp(gAutosaveIntervalSeconds, 30, 60*60);
	gAutosaveKeepCount = clamp(gAutosaveKeepCount, 1, 100);
}

static bool
getAutosaveDirectory(char *dst, size_t size)
{
	return GetHaumeaDataPath(dst, size, "autosave");
}

// Autosaves of every map, newest first.
static void
listAutosaves(std::vector<std::string> &files)
{
	files.clear();
	char dir[1024];
	if(!getAutosaveDirectory(dir, sizeof(dir)))
		return;
#ifdef _WIN32
	WIN32_FIND_DATAA entry;
	HANDLE handle = FindFirstFileA((std::string(dir) + "\\*").c_str(), &entry);
	if(handle != INVALID_HANDLE_VALUE){
		do
			if(pathHasExtensionCi(entry.cFileName, ".pwn") || IsAutosaveChanges(entry.cFileName))
				files.push_back(std::string(dir) + "\\" + entry.cFileName);
		while(FindNextFileA(handle, &entry));
		FindClose(handle);
	}
#else
	DIR *d = opendir(dir);
	if(d){
		dirent *ent;
		while((ent = readdir(d)) != nil)
			if(pathHasExtensionCi(ent->d_name, ".pwn") || IsAutosaveChanges(ent->d_name))
				files.push_back(std::string(dir) + "/" + ent->d_name);
		closedir(d);
	}
#endif
	// Names end in a sortable timestamp.
	auto stamp = [](const std::string &path){
		std::string stem = path.substr(0, path.rfind('.'));
		return stem.substr(stem.size() > 15 ? stem.size() - 15 : 0);
	};
	std::sort(files.begin(), files.end(), [&stamp](const std::string &a, const std::string &b){
		return stamp(a) > stamp(b);
	});
}

// whole: as a map any tool can open, not only what changed since the last save.
static std::string
writeAutosave(bool whole)
{
	char dir[1024];
	if(SettingsAreReadOnly() || !getAutosaveDirectory(dir, sizeof(dir)))
		return std::string();
	char stem[256];
	const char *name = currentMapName();
	size_t n = 0;
	for(const char *p = name; *p && *p != '.' && n + 1 < sizeof(stem); p++)
		stem[n++] = isalnum((unsigned char)*p) || *p == '_' || *p == '-' ? *p : '_';
	stem[n] = '\0';
	time_t now = time(nil);
	char stamp[32];
	strftime(stamp, sizeof(stamp), "%Y%m%d-%H%M%S", localtime(&now));
	char path[1300];
	auto start = std::chrono::steady_clock::now();
	auto seconds = [start]{ return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count(); };
	snprintf(path, sizeof(path), "%s/%s-%s.changes", dir, stem, stamp);
	int changed = 0;
	if(!whole && AutosaveWriteChanges(path, &changed))
		log("Autosave: wrote %d change(s) to %s in %.2f s\n", changed, path, seconds());
	else{
		snprintf(path, sizeof(path), "%s/%s-%s.pwn", dir, stem, stamp);
		int skipped = 0;
		if(ExportPawnCode(path, (PawnCodeFormat)gPawnSaveFormat, false, &skipped) < 0){
			log("Autosave: failed to write %s\n", path);
			return std::string();
		}
		// The next ones only keep what changes after this.
		AutosaveSetBase(path);
		log("Autosave: wrote %s in %.2f s\n", path, seconds());
	}
	std::vector<std::string> files;
	listAutosaves(files);
	for(size_t i = gAutosaveKeepCount; i < files.size(); i++){
		remove(files[i].c_str());
		remove(EditorXML::Sidecar(files[i]).c_str());
		remove((EditorXML::Sidecar(files[i])+".previous").c_str());
	}
	AutosaveRemoveUnusedBases(dir);
	return path;
}

static void
autosaveTick(void)
{
	// Real time: timeStep is capped, so a map that draws slowly would be
	// saved less often than asked. A UI script has its own clock.
	static std::chrono::steady_clock::time_point last = std::chrono::steady_clock::now();
	auto now = std::chrono::steady_clock::now();
	float elapsed = UiScriptActive() ? timeStep : std::chrono::duration<float>(now - last).count();
	last = now;
	uint32 seq = GetLatestChangeSeq();
	if(seq != gAutosaveLastSeenSeq){
		gAutosaveLastSeenSeq = seq;
		gAutosaveSecondsSinceLastChange = 0.0f;
	}else
		gAutosaveSecondsSinceLastChange += elapsed;
	gAutosaveSecondsSinceLastRun += elapsed;
	// Only unsaved, not-yet-autosaved work, and only once editing pauses.
	if(!gAutosaveEnabled || !isSA() || !mapHasUnsavedChanges() || seq == gAutosaveLastSavedSeq ||
	   gAutosaveSecondsSinceLastRun < gAutosaveIntervalSeconds ||
	   gAutosaveSecondsSinceLastChange < 3.0f)
		return;
	gAutosaveSecondsSinceLastRun = 0.0f;
	gAutosaveLastSavedSeq = seq;
	writeAutosave(false);
}

#ifdef _WIN32
static bool
findFileRecursive(const char *dir, const char *name)
{
	char searchPath[2048];
	if(!BuildPath(searchPath, sizeof(searchPath), dir, "*"))
		return false;

	WIN32_FIND_DATAA entry;
	HANDLE handle = FindFirstFileA(searchPath, &entry);
	if(handle == INVALID_HANDLE_VALUE)
		return false;

	bool found = false;
	do{
		if(strcmp(entry.cFileName, ".") == 0 || strcmp(entry.cFileName, "..") == 0)
			continue;

		if(entry.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY){
			if(entry.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)
				continue;

			char childDir[2048];
			if(BuildPath(childDir, sizeof(childDir), dir, entry.cFileName) &&
			   findFileRecursive(childDir, name)){
				found = true;
				break;
			}
		}else if(_stricmp(entry.cFileName, name) == 0){
			found = true;
			break;
		}
	}while(FindNextFileA(handle, &entry));

	FindClose(handle);
	return found;
}
#endif

#ifdef _WIN32
static bool
findTeleportAsi(const char *rootDir)
{
	return findFileRecursive(rootDir, "haumea.asi") ||
		findFileRecursive(rootDir, "haumea.III.asi") ||
		findFileRecursive(rootDir, "haumea.VC.asi") ||
		findFileRecursive(rootDir, "haumea.SA.asi");
}
#endif

#ifdef _WIN32
static bool
isProcessRunningByName(const char *exeName)
{
	if(exeName == nil || exeName[0] == '\0')
		return false;

	DWORD processIds[2048];
	DWORD bytesReturned = 0;
	if(!EnumProcesses(processIds, sizeof(processIds), &bytesReturned))
		return false;

	const DWORD processCount = bytesReturned / sizeof(DWORD);
	for(DWORD i = 0; i < processCount; i++){
		const DWORD pid = processIds[i];
		if(pid == 0)
			continue;

		HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
		if(process == nil)
			continue;

		char imagePath[MAX_PATH];
		DWORD imagePathSize = sizeof(imagePath);
		bool match = false;
		if(QueryFullProcessImageNameA(process, 0, imagePath, &imagePathSize)){
			const char *baseName = strrchr(imagePath, '\\');
			if(baseName == nil)
				baseName = strrchr(imagePath, '/');
			baseName = baseName ? baseName + 1 : imagePath;
			match = _stricmp(baseName, exeName) == 0;
		}
		CloseHandle(process);

		if(match)
			return true;
	}
	return false;
}
#endif

// Toast notification system
#define TOAST_MAX 5
#define TOAST_DURATION 2.0f
#define TOAST_FADE_IN 0.15f
#define TOAST_FADE_OUT 0.4f

struct ToastEntry {
	char text[256];
	float timer;		// time remaining (counts down)
	float totalTime;	// total lifetime
	ToastCategory category;
};

static ToastEntry toasts[TOAST_MAX];
static int numToasts;
static bool toastEnabled = true;
static bool toastCategoryEnabled[TOAST_NUM_CATEGORIES] = { true, true, true, true, true, true };
static const char *toastCategoryNames[TOAST_NUM_CATEGORIES] = {
	N_("Undo / Redo"), N_("Delete"), N_("Copy / Paste"), N_("Save"), N_("Selection"), N_("Spawn")
};

static void
addToast(ToastCategory cat, float duration, const char *fmt, va_list args)
{
	char text[sizeof(toasts[0].text)];
	vsnprintf(text, sizeof(text), fmt, args);
	log("%s\n", text);	// what the user is told stays in the Log, shown or not
	if(!toastEnabled || !toastCategoryEnabled[cat])
		return;

	// Shift existing toasts down if full
	if(numToasts >= TOAST_MAX){
		memmove(&toasts[0], &toasts[1], (TOAST_MAX-1)*sizeof(ToastEntry));
		numToasts = TOAST_MAX - 1;
	}

	ToastEntry *t = &toasts[numToasts++];
	memcpy(t->text, text, sizeof(t->text));
	UiScriptNoteToast(t->text);
	t->totalTime = duration + TOAST_FADE_IN + TOAST_FADE_OUT;
	t->timer = t->totalTime;
	t->category = cat;
}

void
Toast(ToastCategory cat, const char *fmt, ...)
{
	va_list args;
	va_start(args, fmt);
	addToast(cat, TOAST_DURATION, fmt, args);
	va_end(args);
}

void
ToastFor(ToastCategory cat, float duration, const char *fmt, ...)
{
	va_list args;
	va_start(args, fmt);
	addToast(cat, duration, fmt, args);
	va_end(args);
}

static void
uiToasts(void)
{
	if(numToasts == 0) return;

	float dt = ImGui::GetIO().DeltaTime;
	float screenW = ImGui::GetIO().DisplaySize.x;
	float screenH = ImGui::GetIO().DisplaySize.y;

	// Update timers and remove expired
	for(int i = 0; i < numToasts; ){
		toasts[i].timer -= dt;
		if(toasts[i].timer <= 0.0f){
			memmove(&toasts[i], &toasts[i+1], (numToasts-i-1)*sizeof(ToastEntry));
			numToasts--;
		}else{
			i++;
		}
	}

	// Render from bottom up, centered horizontally
	float yBase = screenH - 60.0f;
	float spacing = 32.0f;

	for(int i = numToasts - 1; i >= 0; i--){
		ToastEntry *t = &toasts[i];
		float elapsed = t->totalTime - t->timer;

		// Compute alpha: fade in -> hold -> fade out
		float alpha;
		if(elapsed < TOAST_FADE_IN)
			alpha = elapsed / TOAST_FADE_IN;
		else if(t->timer < TOAST_FADE_OUT)
			alpha = t->timer / TOAST_FADE_OUT;
		else
			alpha = 1.0f;

		// Slide up slightly on appear
		float slideOffset = 0.0f;
		if(elapsed < TOAST_FADE_IN)
			slideOffset = (1.0f - elapsed / TOAST_FADE_IN) * 10.0f;

		ImVec2 textSize = ImGui::CalcTextSize(t->text);
		float padX = 16.0f, padY = 8.0f;
		float boxW = textSize.x + padX * 2;
		float boxH = textSize.y + padY * 2;
		// Centred under the world view, not the window: never behind a panel.
		float left = 0.0f, width = screenW;
		if(ImGuiDockNode *central = ImGui::DockBuilderGetCentralNode(ImHashStr("HaumeaDockSpace")))
			if(central->IsVisible && central->Size.x > 0.0f){
				left = central->Pos.x - ImGui::GetMainViewport()->Pos.x;
				width = central->Size.x;
			}
		float x = max(left, left + (width - boxW) * 0.5f);
		float y = yBase - (numToasts - 1 - i) * spacing + slideOffset;

		KeepNextEditorOverlayOnMainWindow();
		ImGui::SetNextWindowPos(EditorUiPoint(x, y));
		ImGui::SetNextWindowSize(ImVec2(boxW, boxH));
		ImGui::SetNextWindowBgAlpha(0.0f);

		char winId[32];
		snprintf(winId, sizeof(winId), "##toast%d", i);
		ImGui::Begin(winId, nil,
			ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
			ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoScrollbar |
			ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoFocusOnAppearing |
			ImGuiWindowFlags_NoBringToFrontOnFocus);

		ImDrawList *dl = ImGui::GetWindowDrawList();

		// Rounded rect background
		ImU32 bgCol = IM_COL32(20, 20, 20, (int)(200 * alpha));
		ImU32 borderCol = IM_COL32(80, 80, 80, (int)(150 * alpha));
		ImVec2 p0 = EditorUiPoint(x, y);
		ImVec2 p1 = EditorUiPoint(x + boxW, y + boxH);
		dl->AddRectFilled(p0, p1, bgCol, 6.0f);
		dl->AddRect(p0, p1, borderCol, 6.0f);

		// Text
		ImU32 textCol = IM_COL32(240, 240, 240, (int)(255 * alpha));
		dl->AddText(EditorUiPoint(x + padX, y + padY), textCol, t->text);

		ImGui::End();
	}
}

static void
uiNotificationSettings(void)
{
	UiCheckbox(_("Enable Notifications"), &toastEnabled);
	if(toastEnabled){
		ImGui::Indent();
		for(int i = 0; i < TOAST_NUM_CATEGORIES; i++)
			UiCheckbox(_(toastCategoryNames[i]), &toastCategoryEnabled[i]);
		ImGui::Unindent();
	}
}

// From the demo, slightly changed
// The Log window: everything log() prints, from any thread, with when it
// happened. Lines that read as errors or warnings stand out and are counted
// in the status bar. The same lines go to haumea.log in the config folder
// (the last run's to haumea.previous.log), so a user can send it.
struct LogLine {
	char time[12];
	int level;
	std::string text;
};
enum { LOG_INFO, LOG_WARNING, LOG_ERROR };
static std::mutex gLogMutex;
static std::deque<LogLine> gLogLines;
static const size_t MAX_LOG_LINES = 20000;
static int gLogErrors, gLogWarnings;	// since the last Clear
static int gLogSeenErrors;	// errors when the Log window was last open
static FILE *gLogFile;
static bool gLogFileTried;
static std::string gLogFilePath;

static int
logLevel(const std::string &text)
{
	std::string low = text;
	for(char &c : low)
		c = (char)tolower((unsigned char)c);
	static const char *errors[] = { "error", "failed", "fail to", "could not", "couldn't", "can't", "cannot",
		"unable to", "permission denied", "not found",
		// The pt-BR interface's toasts.
		"erro", "falh", "não foi possível", "não pôde", "não é possível", "não dá" };
	// At the start of a word only: "erro" is in fosterroads_sfse, a texture
	// dictionary that loads fine.
	auto has = [&low](const char *word){
		for(size_t at = low.find(word); at != std::string::npos; at = low.find(word, at + 1))
			if(at == 0 || !(isalnum((unsigned char)low[at-1]) || low[at-1] == '_'))
				return true;
		return false;
	};
	for(const char *e : errors)
		if(has(e))
			return LOG_ERROR;
	if(has("warning") || has("missing"))
		return LOG_WARNING;
	return LOG_INFO;
}

// "error: " or "warning: " for the file and Copy, unless the line says so itself.
static const char*
logTag(const LogLine &l)
{
	if(l.level == LOG_INFO)
		return "";
	const char *tag = l.level == LOG_ERROR ? "error" : "warning";
	for(size_t i = 0; tag[i]; i++)
		if(tolower((unsigned char)l.text[i]) != tag[i])	// text ends in '\0', which stops it
			return l.level == LOG_ERROR ? "error: " : "warning: ";
	return "";
}

static void
writeLogLine(const LogLine &l)
{
	if(gLogFile){
		fprintf(gLogFile, "%s %s%s\n", l.time, logTag(l), l.text.c_str());
		fflush(gLogFile);
	}
}

void
addToLogWindow(const char *fmt, va_list args)
{
	char buf[4096];
	vsnprintf(buf, sizeof(buf), fmt, args);
	time_t now = time(nil);
	struct tm local;
#ifdef _WIN32
	localtime_s(&local, &now);
#else
	localtime_r(&now, &local);
#endif
	std::lock_guard<std::mutex> lock(gLogMutex);
	for(const char *p = buf; *p; ){
		const char *eol = strchr(p, '\n');
		size_t len = eol ? (size_t)(eol - p) : strlen(p);
		if(len > 0){
			LogLine l;
			strftime(l.time, sizeof(l.time), "%H:%M:%S", &local);
			l.text.assign(p, len);
			l.level = logLevel(l.text);
			if(l.level == LOG_ERROR) gLogErrors++;
			if(l.level == LOG_WARNING) gLogWarnings++;
			writeLogLine(l);
			gLogLines.push_back(l);
			if(gLogLines.size() > MAX_LOG_LINES)
				gLogLines.pop_front();
		}
		p += len + (eol ? 1 : 0);
	}
}

// The log file opens at start, as soon as the settings folder is known, so a
// start that fails before the first frame still leaves one; what was logged
// before goes in first. Command-line runs keep none.
void
OpenLogFile(bool append)
{
	if(gLogFileTried)
		return;
	gLogFileTried = true;
	if(SettingsAreReadOnly())
		return;
	char path[1024], previous[1024];
	if(!BuildPath(path, sizeof(path), GetConfigDir(), "haumea.log") ||
	   !BuildPath(previous, sizeof(previous), GetConfigDir(), "haumea.previous.log"))
		return;
	if(!append){
		remove(previous);
		rename(path, previous);
	}
	std::lock_guard<std::mutex> lock(gLogMutex);
	gLogFile = fopen(path, append ? "a" : "w");
	if(gLogFile == nil)
		return;
	gLogFilePath = path;
	for(const LogLine &l : gLogLines)
		writeLogLine(l);
#ifdef _WIN32
	// Started without a console, stderr goes nowhere, and librw prints its
	// errors (a renderer that won't start, say) there: into haumea.stderr.log.
	HANDLE err = GetStdHandle(STD_ERROR_HANDLE);
	char errPath[1024];
	if((err == nil || err == INVALID_HANDLE_VALUE) &&
	   BuildPath(errPath, sizeof(errPath), GetConfigDir(), "haumea.stderr.log") &&
	   freopen(errPath, "w", stderr))
		setvbuf(stderr, nil, _IONBF, 0);
#endif
}

static void
drawLogWindow(bool *open)
{
	// ###Log: the ID the window always had, so saved layouts stay.
	char title[64];
	snprintf(title, sizeof(title), ICON_FA_LIST " %s###Log", _("Log"));
	ImGuiWindowFlags flags = UiPlaceToolWindow(title, 56.0f, false);
	if(!ImGui::Begin(title, open, flags)){
		ImGui::End();
		return;
	}
	static bool showInfo = true, showWarnings = true, showErrors = true, follow = true;
	static ImGuiTextFilter filter;
	int errors, warnings;
	{
		std::lock_guard<std::mutex> lock(gLogMutex);
		errors = gLogErrors;
		warnings = gLogWarnings;
		gLogSeenErrors = errors;
	}
	// One row: which lines (everything, warnings and up, errors), the
	// filter filling the row, Copy and Clear at its end.
	{
		static char levelLabels[3][64];
		snprintf(levelLabels[0], sizeof(levelLabels[0]), "%s###all", _("All"));
		snprintf(levelLabels[1], sizeof(levelLabels[1]), "%s %d###warnings", _("Warnings"), warnings);
		snprintf(levelLabels[2], sizeof(levelLabels[2]), "%s %d###errors", _("Errors"), errors);
		const char *levels[] = { levelLabels[0], levelLabels[1], levelLabels[2] };
		int level = showInfo ? 0 : showWarnings ? 1 : 2;
		if(UiSegmented("##log_level", levels, 3, &level, false)){
			showInfo = level == 0;
			showWarnings = level <= 1;
			showErrors = true;
		}
		ImGui::SetItemTooltip("%s", _("All lines, warnings and errors, or errors only"));
	}
	ImGui::SameLine();
	float copyW = ImGui::CalcTextSize(LI(ICON_FA_COPY, "Copy"), nil, true).x + ImGui::GetStyle().FramePadding.x*2.0f;
	float clearW = ImGui::CalcTextSize(LI(ICON_FA_TRASH, "Clear"), nil, true).x + ImGui::GetStyle().FramePadding.x*2.0f;
	float spacing = ImGui::GetStyle().ItemSpacing.x;
	ImGui::SetNextItemWidth(std::max(ImGui::GetFontSize()*6.0f, ImGui::GetContentRegionAvail().x - copyW - clearW - spacing*2.0f));
	ImGui::InputTextWithHint("##filter", _("Filter: words to find, -word to leave out"), filter.InputBuf, IM_ARRAYSIZE(filter.InputBuf));
	filter.Build();
	ImGui::SameLine();
	bool copy = ImGui::Button(LI(ICON_FA_COPY, "Copy"));
	ImGui::SetItemTooltip("%s", _("Copies the lines shown, to paste in a bug report"));
	ImGui::SameLine();
	if(ImGui::Button(LI(ICON_FA_TRASH, "Clear"))){
		std::lock_guard<std::mutex> lock(gLogMutex);
		gLogLines.clear();
		gLogErrors = gLogWarnings = gLogSeenErrors = 0;
	}

	// The lines to show, copied out of the lock.
	std::vector<LogLine> shown;
	{
		std::lock_guard<std::mutex> lock(gLogMutex);
		for(const LogLine &l : gLogLines){
			if((l.level == LOG_INFO && !showInfo) || (l.level == LOG_WARNING && !showWarnings) ||
			   (l.level == LOG_ERROR && !showErrors))
				continue;
			if(filter.IsActive() && !filter.PassFilter(l.text.c_str()))
				continue;
			shown.push_back(l);
		}
	}
	if(copy){
		std::string text;
		for(const LogLine &l : shown)
			text += std::string(l.time) + " " + logTag(l) + l.text + "\n";
		ImGui::SetClipboardText(text.c_str());
		Toast(TOAST_COPY_PASTE, _("Copied %d log lines"), (int)shown.size());
	}
	float footer = ImGui::GetFrameHeight() + ImGui::GetStyle().ItemSpacing.y;
	ImGui::BeginChild("lines", ImVec2(0, -footer), ImGuiChildFlags_None, ImGuiWindowFlags_HorizontalScrollbar);
	ImGuiListClipper clipper;
	clipper.Begin((int)shown.size());
	while(clipper.Step())
		for(int i = clipper.DisplayStart; i < clipper.DisplayEnd; i++){
			const LogLine &l = shown[i];
			ImGui::TextDisabled("%s", l.time);
			ImGui::SameLine();
			if(l.level == LOG_ERROR)
				ImGui::TextColored(UiSemanticColor(UI_COLOR_ERROR), "%s", l.text.c_str());
			else if(l.level == LOG_WARNING)
				ImGui::TextColored(UiSemanticColor(UI_COLOR_WARNING), "%s", l.text.c_str());
			else
				ImGui::TextUnformatted(l.text.c_str());
		}
	if(follow && ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - ImGui::GetFontSize() * 4.0f)
		ImGui::SetScrollHereY(1.0f);
	ImGui::EndChild();
	// Along the foot: this run's log file, and Follow at the end.
	ImGui::AlignTextToFramePadding();
	if(!gLogFilePath.empty()){
		ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
		UiElidedText(gLogFilePath.c_str(), ImGui::GetContentRegionAvail().x - ImGui::GetFontSize()*8.0f);
		ImGui::PopStyleColor();
		ImGui::SetItemTooltip("%s", _("This run's log. The one before is haumea.previous.log."));
	}else
		ImGui::Dummy(ImVec2(0, 0));
	{
		const char *followLabel = L("Follow");
		float w = ImGui::CalcTextSize(followLabel, nil, true).x + ImGui::GetFontSize()*2.0f + ImGui::GetStyle().ItemInnerSpacing.x;
		ImGui::SameLine(ImGui::GetWindowContentRegionMax().x - w);
		UiCheckbox(followLabel, &follow);
		ImGui::SetItemTooltip("%s", _("Keep the newest line in view"));
	}
	ImGui::End();
}

static ImVec4 mkColor(rw::RGBA &c) { return ImVec4(c.red/255.0f, c.green/255.0f, c.blue/255.0f, c.alpha/255.0f); }


static bool gOpenExportPrefab = false;
static bool gOpenImportPrefab = false;
static bool gOpenExportPawn = false;
static bool gOpenImportPawn = false;
static bool gOpenCustomImport = false;
static bool gOpenReloadGame = false;
static bool gShowExportPrefab = false;
static bool gShowImportPrefab = false;
static bool gShowExportPawn = false;
static bool gShowImportPawn = false;
static bool gShowReloadGame = false;
static int gPawnExportFormat = PAWN_CODE_NATIVE;
static bool gPawnExportSelectionOnly = true;
static bool gPawnExportCentered;	// coordinates relative to the export's centre
static void uiExportPrefabPopup(void);
static void uiImportPrefabPopup(void);
static void uiExportPawnPopup(void);
static void uiImportPawnPopup(void);
static void uiExportTStudioPopup(void);
static bool gOpenExportTStudio = false;
static bool gShowExportTStudio = false;
static void uiOpenReportWindow(void);
static void uiCustomImportPopup(void);
static void uiReloadGamePopup(void);
static void trimLineEnding(char *line);
static int findSuggestedCustomImportId(void);

static void uiNextPanelSizeConstraints(ImVec2 minSize = ImVec2(0.0f, 0.0f));
static void uiObjectResults(int *filtered, int numFiltered, int selId);

// Widgets stretch with the panel and keep a column on the right for their
// labels, instead of ImGui's fixed 65% of the window. Call after Begin.
static void
uiFitItemsToPanel(void)
{
	ImGuiWindow *window = ImGui::GetCurrentWindow();
	float font = ImGui::GetFontSize();
	float avail = ImGui::GetContentRegionAvail().x;
	float label = clamp(avail * 0.4f, font * 5.0f, font * 11.0f);
	// Labels sit to the right of their fields. When last frame's content ran
	// past the panel's edge (a long label, a narrow panel), give the labels
	// that much more room by narrowing the fields. Kept until the panel's
	// width changes, so it settles instead of flickering.
	struct Fit { float width, extra; };
	static std::map<ImGuiID, Fit> fits;
	Fit &fit = fits[window->ID];
	if(fabsf(fit.width - avail) > 0.5f){
		fit.width = avail;
		fit.extra = 0.0f;
	}
	float overflow = window->ContentSizeIdeal.x - avail;
	if(overflow > 1.0f && overflow < avail * 0.5f)
		fit.extra = min(fit.extra + overflow, avail * 0.6f - label);
	label = clamp(label + max(fit.extra, 0.0f), label, avail * 0.6f);
	window->DC.ItemWidth = -label;
	// Plain text wraps at the panel's edge instead of running out of it.
	window->DC.TextWrapPos = 0.0f;
}

void
UiFitItemsToPanel(void)
{
	uiFitItemsToPanel();
}

// A small pill for what only some servers have, e.g. "open.mp only" or
// "0.3.DL". The same look everywhere; hover it for the reason.
void
UiBadge(const char *text, const char *tooltip)
{
	ImVec2 pad(ImGui::GetFontSize() * 0.35f, 1.0f);
	ImVec2 size = ImGui::CalcTextSize(text);
	ImVec2 pos = ImGui::GetCursorScreenPos();
	ImVec2 end(pos.x + size.x + pad.x * 2.0f, pos.y + size.y + pad.y * 2.0f);
	ImDrawList *drawList = ImGui::GetWindowDrawList();
	drawList->AddRectFilled(pos, end, IM_COL32(40, 85, 130, 255), size.y * 0.5f);
	drawList->AddText(ImVec2(pos.x + pad.x, pos.y + pad.y), IM_COL32(205, 230, 255, 255), text);
	ImGui::Dummy(ImVec2(end.x - pos.x, end.y - pos.y));
	if(tooltip)
		ImGui::SetItemTooltip("%s", tooltip);
}

static bool
BeginEditorDialog(const char *name, bool *open, ImGuiWindowFlags flags = 0)
{
	if(open && !*open)
		return false;

	const ImGuiViewport *viewport = ImGui::GetMainViewport();
	ImGui::SetNextWindowPos(viewport->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
	flags |= ImGuiWindowFlags_AlwaysAutoResize |
	         ImGuiWindowFlags_NoCollapse;
	if(!ImGui::Begin(name, open, flags)){
		ImGui::End();
		return false;
	}
	return true;
}

static void
EndEditorDialog(void)
{
	ImGui::End();
}

static void
SetEditorClipboardText(const char *text)
{
	if(text == nil)
		text = "";
	ImGui::SetClipboardText(text);
#ifdef __APPLE__
	FILE *pipe = popen("/usr/bin/pbcopy", "w");
	if(pipe){
		fwrite(text, 1, strlen(text), pipe);
		pclose(pipe);
	}
#endif
}

static bool
IsCopyShortcutPressed(void)
{
	bool imguiCopy = ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_C) ||
		ImGui::IsKeyChordPressed(ImGuiMod_Super | ImGuiKey_C);
	bool padCommand = CPad::IsCtrlDown() ||
		CPad::IsKeyDown(KEY_LSUPER) ||
		CPad::IsKeyDown(KEY_RSUPER);
	return imguiCopy || (padCommand && CPad::IsKeyJustDown('C'));
}

template <size_t N>
static void
InputTextReadonly(const char *label, const char *value)
{
	char buf[N];
	if(value == nil)
		value = "";
	strncpy(buf, value, N - 1);
	buf[N - 1] = '\0';

	const char *labelEnd = strstr(label, "##");
	if(labelEnd == nil)
		labelEnd = label + strlen(label);

	ImGui::PushID(label);
	if(labelEnd > label){
		ImGui::TextUnformatted(label, labelEnd);
		ImGui::SameLine(120.0f);
	}
	float copyButtonWidth = ImGui::GetFrameHeight();
	float fieldWidth = ImGui::GetContentRegionAvail().x - copyButtonWidth - ImGui::GetStyle().ItemSpacing.x;
	if(fieldWidth < 80.0f)
		fieldWidth = 80.0f;
	ImGui::SetNextItemWidth(fieldWidth);
	ImGui::InputText("##value", buf, N,
		ImGuiInputTextFlags_ReadOnly |
		ImGuiInputTextFlags_AutoSelectAll);
	if((ImGui::IsItemActive() || ImGui::IsItemFocused()) &&
	   IsCopyShortcutPressed()){
		SetEditorClipboardText(value);
		gCopyableTextCopiedThisFrame = true;
	}
	ImGui::SameLine();
	if(ImGui::SmallButton(ICON_FA_COPY))
		SetEditorClipboardText(value);
	ImGui::PopID();
	ImGui::SetItemTooltip(_("Copy"));
}

static const char *CUSTOM_IMPORT_MANIFEST_LOGICAL_PATH = "haumea_custom.txt";
static const char *CUSTOM_IMPORT_IDE_LOGICAL_PATH = "data/maps/haumea/custom.ide";
static const char *CUSTOM_IMPORT_IPL_LOGICAL_PATH = "data/maps/haumea/custom.ipl";

struct CustomImportState
{
	bool active;
	char sourceBase[MODELNAMELEN];
	char modelName[MODELNAMELEN];
	char txdName[MODELNAMELEN];
	char sourceDir[1024];
	char dffSource[1024];
	char txdSource[1024];
	char colSource[1024];
	bool hasCol;
	bool preferAutoCol;
	int objectId;
	float drawDist;
	ObjectDef previewObj;
	char error[512];
	char warning[512];
};
static CustomImportState gCustomImport = {};
static GameFile *gCustomImportIdeFile = nil;
static GameFile *gCustomImportIplFile = nil;

static void
restartHaumeaFromUi(void)
{
	if(!RestartHaumea())
	ToastFor(TOAST_SAVE, 6.0f, _("Could not restart Haumea. No files or editor changes were modified."));
}

static void uiDialogButtonsStart(int count);
static bool uiDialogPrimary(const char *label);
static bool uiDialogSecondary(const char *label);

static void
uiReloadGamePopup(void)
{
	if(gOpenReloadGame){
		gShowReloadGame = true;
		gOpenReloadGame = false;
		ImGui::SetNextWindowFocus();
	}

	if(!BeginEditorDialog(L("Reload Game Files"), &gShowReloadGame,
	                      ImGuiWindowFlags_NoSavedSettings))
		return;

	bool unsaved = mapHasUnsavedChanges() || TextDrawFileHasUnsavedChanges() || SAPaths::HasDirtyAreas();
	ImGui::TextWrapped(_("Haumea will close, start again, and reload the game files from disk."));
	ImGui::Spacing();
	if(unsaved){
		ImGui::TextColored(UiSemanticColor(UI_COLOR_WARNING),
		                   _("Unsaved editor changes will be discarded."));
		ImGui::TextWrapped(_("Save anything you want to keep before restarting."));
	}else
		ImGui::TextDisabled(_("No unsaved map, water, or SA path changes were detected."));

	ImGui::Spacing();
	bool dontShowAgain = !gConfirmReloadGame;
	if(UiCheckbox(_("Don't show again when there are no unsaved changes"), &dontShowAgain)){
		gConfirmReloadGame = !dontShowAgain;
		saveSaveSettings();
	}
	ImGui::SetItemTooltip(_("Unsaved editor changes will always require confirmation.\nYou can re-enable this prompt in the Editor window under General."));

	ImGui::Spacing();
	const char *restartLabel = unsaved ? _("Restart and Discard Changes") : _("Restart Haumea Studio");
	if(ImGui::Button(restartLabel, ImVec2(220, 0))){
		finishTransformPanelEdit();
		restartHaumeaFromUi();
	}
	ImGui::SameLine();
	if(uiDialogSecondary(_("Cancel")))
		gShowReloadGame = false;
	EndEditorDialog();
}

struct FileRollbackEntry
{
	std::string path;
	bool existed;
	std::vector<char> data;
};

static const char*
pathFilename(const char *path)
{
	const char *slash = strrchr(path, '/');
	const char *backslash = strrchr(path, '\\');
	if(backslash && (slash == nil || backslash > slash))
		slash = backslash;
	return slash ? slash + 1 : path;
}

static bool
pathsEqualCiNormalized(const char *a, const char *b)
{
	if(a == nil || b == nil)
		return false;
	while(*a || *b){
		char ca = *a++;
		char cb = *b++;
		if(ca == '\\') ca = '/';
		if(cb == '\\') cb = '/';
		if(ca >= 'A' && ca <= 'Z') ca = ca - 'A' + 'a';
		if(cb >= 'A' && cb <= 'Z') cb = cb - 'A' + 'a';
		if(ca != cb)
			return false;
	}
	return true;
}

static bool
pathContainsModloaderDir(const char *path)
{
	if(path == nil || path[0] == '\0')
		return false;
	char normalized[1024];
	size_t i = 0;
	for(; path[i] && i < sizeof(normalized)-1; i++){
		char c = path[i];
		if(c == '\\') c = '/';
		if(c >= 'A' && c <= 'Z') c = c - 'A' + 'a';
		normalized[i] = c;
	}
	normalized[i] = '\0';
	return strstr(normalized, "/modloader/") != nil ||
	       strcmp(normalized, "modloader") == 0 ||
	       strncmp(normalized, "modloader/", 10) == 0;
}

static bool
pickFileDialog(char *dst, size_t size, const char *expectedExt)
{
	if(dst == nil || size == 0)
		return false;

#ifdef _WIN32
	char filename[MAX_PATH] = "";
	char previousDirectory[2048];
	DWORD previousDirectoryLen = GetCurrentDirectoryA(
		(DWORD)sizeof(previousDirectory), previousDirectory);
	bool restoreDirectory = previousDirectoryLen > 0 &&
		previousDirectoryLen < sizeof(previousDirectory);
	OPENFILENAMEA ofn = {};
	ofn.lStructSize = sizeof(ofn);
	ofn.lpstrFile = filename;
	ofn.nMaxFile = sizeof(filename);
	ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
	BOOL picked = GetOpenFileNameA(&ofn);
	// Keep the process environment stable even on dialog implementations that
	// ignore OFN_NOCHANGEDIR. Rooted exports no longer depend on cwd, but other
	// legacy relative-path callers still do.
	if(restoreDirectory)
		SetCurrentDirectoryA(previousDirectory);
	if(!picked)
		return false;
	strncpy(dst, filename, size-1);
	dst[size-1] = '\0';
	return true;
#else
	if(!FileDialogAvailable())
		return false;
	const char *command =
#ifdef __APPLE__
		"osascript -e 'POSIX path of (choose file)'";
#else
		"sh -lc 'if command -v zenity >/dev/null 2>&1; then zenity --file-selection; "
		"elif command -v kdialog >/dev/null 2>&1; then kdialog --getopenfilename; fi'";
#endif
	FILE *pipe = popen(command, "r");
	if(pipe == nil)
		return false;
	bool ok = fgets(dst, (int)size, pipe) != nil;
	pclose(pipe);
	if(!ok)
		return false;
	trimLineEnding(dst);
	return dst[0] != '\0';
#endif
}

static bool
pathHasExtensionCi(const char *path, const char *ext)
{
	size_t pathLen = strlen(path);
	size_t extLen = strlen(ext);
	if(pathLen < extLen)
		return false;
	return rw::strncmp_ci(path + pathLen - extLen, ext, (int)extLen) == 0;
}

static void
stripExtensionCopy(const char *path, char *dst, size_t size)
{
	const char *filename = pathFilename(path);
	const char *dot = strrchr(filename, '.');
	size_t len = dot && dot > filename ? (size_t)(dot - filename) : strlen(filename);
	if(len >= size)
		len = size - 1;
	memcpy(dst, filename, len);
	dst[len] = '\0';
}

static bool
getDirectoryCopy(const char *path, char *dst, size_t size)
{
	const char *slash = strrchr(path, '/');
	const char *backslash = strrchr(path, '\\');
	if(backslash && (slash == nil || backslash > slash))
		slash = backslash;
	if(slash == nil){
		if(size == 0) return false;
		dst[0] = '\0';
		return true;
	}
	size_t len = (size_t)(slash - path);
	if(len >= size)
		return false;
	memcpy(dst, path, len);
	dst[len] = '\0';
	return true;
}

static bool
buildSiblingPath(char *dst, size_t size, const char *dir, const char *base, const char *ext)
{
	if(dir == nil || dir[0] == '\0')
		return snprintf(dst, size, "%s%s", base, ext) < (int)size;
	return snprintf(dst, size, "%s/%s%s", dir, base, ext) < (int)size;
}

static bool
buildCustomImportModelLogicalPath(char *dst, size_t size, const char *name, const char *ext)
{
	return snprintf(dst, size, "models/gta3.img/%s.%s", name, ext) < (int)size;
}

static bool
buildCustomImportColLogicalPath(char *dst, size_t size, const char *name)
{
	return snprintf(dst, size, "data/maps/haumea/cols/%s.col", name) < (int)size;
}

static bool
copyFileExact(const char *src, const char *dst)
{
	// Avoid truncating the source when a user selects a file that is already
	// at Haumea's export path.
	if(pathsEqualCiNormalized(src, dst))
		return doesFileExist(src);

	FILE *in = fopen(src, "rb");
	if(in == nil)
		return false;
	if(!EnsureParentDirectoriesForPath(dst)){
		fclose(in);
		return false;
	}
	FILE *out = fopen(dst, "wb");
	if(out == nil){
		fclose(in);
		return false;
	}

	char buffer[64*1024];
	bool ok = true;
	while(!feof(in)){
		size_t n = fread(buffer, 1, sizeof(buffer), in);
		if(n == 0)
			break;
		if(fwrite(buffer, 1, n, out) != n){
			ok = false;
			break;
		}
	}
	if(ferror(in))
		ok = false;
	fclose(in);
	fclose(out);
	return ok;
}

static bool
filesHaveSameContents(const char *aPath, const char *bPath)
{
	FILE *a = fopen(aPath, "rb");
	if(a == nil)
		return false;
	FILE *b = fopen(bPath, "rb");
	if(b == nil){
		fclose(a);
		return false;
	}

	bool same = false;
	long aSize;
	long bSize;
	if(fseek(a, 0, SEEK_END) != 0 || fseek(b, 0, SEEK_END) != 0)
		goto done;
	aSize = ftell(a);
	bSize = ftell(b);
	if(aSize < 0 || bSize < 0 || aSize != bSize)
		goto done;
	if(fseek(a, 0, SEEK_SET) != 0 || fseek(b, 0, SEEK_SET) != 0)
		goto done;

	{
		char aBuffer[64*1024];
		char bBuffer[64*1024];
		same = true;
		while(true){
			size_t aRead = fread(aBuffer, 1, sizeof(aBuffer), a);
			size_t bRead = fread(bBuffer, 1, sizeof(bBuffer), b);
			if(aRead != bRead || (aRead > 0 && memcmp(aBuffer, bBuffer, aRead) != 0)){
				same = false;
				break;
			}
			if(aRead == 0){
				if(ferror(a) || ferror(b))
					same = false;
				break;
			}
		}
	}

done:
	fclose(a);
	fclose(b);
	return same;
}

static bool
writeFileExact(const char *path, const char *data, size_t size)
{
	if(!EnsureParentDirectoriesForPath(path))
		return false;
	FILE *f = fopen(path, "wb");
	if(f == nil)
		return false;
	bool ok = fwrite(data, 1, size, f) == size;
	fclose(f);
	return ok;
}

static bool
isValidColFourcc(uint32 fourcc)
{
	return fourcc == 0x4C4C4F43 || fourcc == 0x324C4F43 ||
	       fourcc == 0x334C4F43 || fourcc == 0x344C4F43;
}

static bool
readFileExact(const char *path, std::vector<char> &data)
{
	FILE *f = fopen(path, "rb");
	if(f == nil)
		return false;

	if(fseek(f, 0, SEEK_END) != 0){
		fclose(f);
		return false;
	}
	long size = ftell(f);
	if(size < 0){
		fclose(f);
		return false;
	}
	if(fseek(f, 0, SEEK_SET) != 0){
		fclose(f);
		return false;
	}
	data.resize((size_t)size);
	bool ok = size == 0 || fread(data.data(), 1, (size_t)size, f) == (size_t)size;
	fclose(f);
	return ok;
}

static bool
forEachColEntry(std::vector<char> &data, bool (*cb)(ColFileHeader *header, size_t offset, void *ctx), void *ctx)
{
	size_t offset = 0;
	bool sawEntry = false;
	while(offset + 32 <= data.size()){
		ColFileHeader *header = (ColFileHeader*)&data[offset];
		if(!isValidColFourcc(header->fourcc) || header->modelsize < 24)
			return sawEntry;
		sawEntry = true;
		if(!cb(header, offset, ctx))
			return false;

		size_t nextOffset = offset + 8 + (size_t)header->modelsize;
		if(nextOffset <= offset)
			return false;
		if(nextOffset > data.size())
			nextOffset = data.size();
		offset = nextOffset;
	}
	return sawEntry;
}

struct ColInspectContext
{
	const char *modelName;
	int count;
	bool allMatch;
	char firstName[25];
};

static bool
inspectColEntry(ColFileHeader *header, size_t, void *ctx)
{
	ColInspectContext *inspect = (ColInspectContext*)ctx;
	char entryName[25];
	memcpy(entryName, header->name, sizeof(header->name));
	entryName[sizeof(header->name)] = '\0';
	if(inspect->count == 0){
		strncpy(inspect->firstName, entryName, sizeof(inspect->firstName)-1);
		inspect->firstName[sizeof(inspect->firstName)-1] = '\0';
	}
	if(rw::strncmp_ci(entryName, inspect->modelName, MODELNAMELEN) != 0)
		inspect->allMatch = false;
	inspect->count++;
	return true;
}

static bool
inspectColFileForImport(const char *path, int *entryCount, bool *allEntriesMatchModel,
                        bool *singleEntryNeedsRename, const char *modelName)
{
	std::vector<char> data;
	if(!readFileExact(path, data) || data.size() < 32)
		return false;

	ColInspectContext ctx = {};
	ctx.modelName = modelName;
	ctx.allMatch = true;
	ctx.firstName[0] = '\0';
	if(!forEachColEntry(data, inspectColEntry, &ctx) || ctx.count == 0)
		return false;

	if(entryCount) *entryCount = ctx.count;
	if(allEntriesMatchModel) *allEntriesMatchModel = ctx.allMatch;
	if(singleEntryNeedsRename) *singleEntryNeedsRename = ctx.count == 1 &&
		rw::strncmp_ci(ctx.firstName, modelName, MODELNAMELEN) != 0;
	return true;
}

static bool
copyColWithInternalRename(const char *src, const char *dst, const char *modelName)
{
	std::vector<char> data;
	if(!readFileExact(src, data) || data.size() < 32)
		return false;
	size_t offset = 0;
	bool sawEntry = false;
	while(offset + 32 <= data.size()){
		ColFileHeader *header = (ColFileHeader*)&data[offset];
		if(!isValidColFourcc(header->fourcc) || header->modelsize < 24)
			break;
		sawEntry = true;
		if(offset + 8 + (size_t)header->modelsize > data.size())
			header->modelsize = (uint32)(data.size() - offset - 8);
		size_t modelLen = strlen(modelName);
		if(modelLen >= sizeof(header->name))
			return false;
		memcpy(header->name, modelName, modelLen);
		header->name[modelLen] = '\0';

		size_t nextOffset = offset + 8 + (size_t)header->modelsize;
		if(nextOffset <= offset)
			return false;
		offset = nextOffset;
	}
	if(!sawEntry)
		return false;
	return writeFileExact(dst, data.data(), data.size());
}

static bool
ensureTextFileExists(const char *path, const char *contents)
{
	if(doesFileExist(path))
		return true;
	if(!EnsureParentDirectoriesForPath(path))
		return false;
	FILE *f = fopen(path, "w");
	if(f == nil)
		return false;
	fputs(contents, f);
	fclose(f);
	return true;
}

static bool
captureRollbackEntry(std::vector<FileRollbackEntry> &entries, const char *path)
{
	for(size_t i = 0; i < entries.size(); i++)
		if(entries[i].path == path)
			return true;

	FileRollbackEntry entry;
	entry.path = path;
	entry.existed = doesFileExist(path);
	if(entry.existed){
		FILE *f = fopen(path, "rb");
		if(f == nil)
			return false;
		if(fseek(f, 0, SEEK_END) != 0){
			fclose(f);
			return false;
		}
		long size = ftell(f);
		if(size < 0){
			fclose(f);
			return false;
		}
		if(fseek(f, 0, SEEK_SET) != 0){
			fclose(f);
			return false;
		}
		entry.data.resize((size_t)size);
		if(size > 0 && fread(entry.data.data(), 1, (size_t)size, f) != (size_t)size){
			fclose(f);
			return false;
		}
		fclose(f);
	}
	entries.push_back(entry);
	return true;
}

static void
rollbackTouchedFiles(const std::vector<FileRollbackEntry> &entries)
{
	for(size_t i = entries.size(); i > 0; i--){
		const FileRollbackEntry &entry = entries[i-1];
		if(entry.existed)
			writeFileExact(entry.path.c_str(), entry.data.data(), entry.data.size());
		else
			remove(entry.path.c_str());
	}
}

static void
trimLineEnding(char *line)
{
	char *p = line + strlen(line);
	while(p > line && (p[-1] == '\n' || p[-1] == '\r'))
		*--p = '\0';
}

static bool
appendUniqueLine(const char *path, const char *line)
{
	char existing[1024];
	FILE *f = fopen(path, "r");
	if(f){
		while(fgets(existing, sizeof(existing), f)){
			trimLineEnding(existing);
			if(strcmp(existing, line) == 0){
				fclose(f);
				return true;
			}
		}
		fclose(f);
	}
	if(!EnsureParentDirectoriesForPath(path))
		return false;
	f = fopen(path, "a");
	if(f == nil)
		return false;
	bool needNewline = false;
	if(fseek(f, 0, SEEK_END) == 0 && ftell(f) > 0){
		if(fseek(f, -1, SEEK_END) == 0)
			needNewline = fgetc(f) != '\n';
		fseek(f, 0, SEEK_END);
	}
	if(needNewline)
		fputc('\n', f);
	fprintf(f, "%s\n", line);
	fclose(f);
	return true;
}

static void
resetCustomImportPreview(void)
{
	memset(&gCustomImport.previewObj, 0, sizeof(gCustomImport.previewObj));
	gCustomImport.previewObj.m_type = ObjectDef::ATOMIC;
	gCustomImport.previewObj.m_numAtomics = 1;
	gCustomImport.previewObj.m_drawDist[0] = gCustomImport.drawDist;
}

static void
resetCustomImportState(void)
{
	memset(&gCustomImport, 0, sizeof(gCustomImport));
	gCustomImport.active = true;
	gCustomImport.objectId = findSuggestedCustomImportId();
	gCustomImport.drawDist = 300.0f;
	resetCustomImportPreview();
}

static void
beginEmptyCustomImport(void)
{
	resetCustomImportState();
	gOpenCustomImport = true;
}

static void
clearCustomImportMessages(void)
{
	gCustomImport.error[0] = '\0';
	gCustomImport.warning[0] = '\0';
}

static void
clearCustomImportColSelection(void)
{
	gCustomImport.colSource[0] = '\0';
	gCustomImport.hasCol = false;
	gCustomImport.preferAutoCol = true;
	clearCustomImportMessages();
}

static void
setCustomImportColPath(const char *path)
{
	if(path == nil || path[0] == '\0'){
		clearCustomImportColSelection();
		return;
	}
	strncpy(gCustomImport.colSource, path, sizeof(gCustomImport.colSource)-1);
	gCustomImport.colSource[sizeof(gCustomImport.colSource)-1] = '\0';
	gCustomImport.hasCol = true;
	gCustomImport.preferAutoCol = false;
	clearCustomImportMessages();
}

static void
autofillCustomImportSiblingPaths(const char *baseName)
{
	char txdPath[1024];
	char colPath[1024];
	if(gCustomImport.sourceDir[0] == '\0' || baseName == nil || baseName[0] == '\0')
		return;
	if(buildSiblingPath(txdPath, sizeof(txdPath), gCustomImport.sourceDir, baseName, ".txd") &&
	   doesFileExist(txdPath)){
		strncpy(gCustomImport.txdSource, txdPath, sizeof(gCustomImport.txdSource)-1);
		gCustomImport.txdSource[sizeof(gCustomImport.txdSource)-1] = '\0';
	}
	if(!gCustomImport.preferAutoCol &&
	   buildSiblingPath(colPath, sizeof(colPath), gCustomImport.sourceDir, baseName, ".col") &&
	   doesFileExist(colPath))
		setCustomImportColPath(colPath);
}

static void
setCustomImportDffPath(const char *path)
{
	char detectedBase[MODELNAMELEN];
	if(path == nil || path[0] == '\0')
		return;
	strncpy(gCustomImport.dffSource, path, sizeof(gCustomImport.dffSource)-1);
	gCustomImport.dffSource[sizeof(gCustomImport.dffSource)-1] = '\0';
	if(getDirectoryCopy(path, gCustomImport.sourceDir, sizeof(gCustomImport.sourceDir))){
		stripExtensionCopy(path, detectedBase, sizeof(detectedBase));
		strncpy(gCustomImport.sourceBase, detectedBase, sizeof(gCustomImport.sourceBase)-1);
		gCustomImport.sourceBase[sizeof(gCustomImport.sourceBase)-1] = '\0';
		strncpy(gCustomImport.modelName, detectedBase, sizeof(gCustomImport.modelName)-1);
		gCustomImport.modelName[sizeof(gCustomImport.modelName)-1] = '\0';
		gCustomImport.txdSource[0] = '\0';
		strncpy(gCustomImport.txdName, detectedBase, sizeof(gCustomImport.txdName)-1);
		gCustomImport.txdName[sizeof(gCustomImport.txdName)-1] = '\0';
		if(!gCustomImport.preferAutoCol){
			gCustomImport.colSource[0] = '\0';
			gCustomImport.hasCol = false;
		}
		autofillCustomImportSiblingPaths(detectedBase);
	}
	clearCustomImportMessages();
}

static void
setCustomImportTxdPath(const char *path)
{
	char detectedBase[MODELNAMELEN];
	if(path == nil || path[0] == '\0')
		return;
	strncpy(gCustomImport.txdSource, path, sizeof(gCustomImport.txdSource)-1);
	gCustomImport.txdSource[sizeof(gCustomImport.txdSource)-1] = '\0';
	stripExtensionCopy(path, detectedBase, sizeof(detectedBase));
	strncpy(gCustomImport.txdName, detectedBase, sizeof(gCustomImport.txdName)-1);
	gCustomImport.txdName[sizeof(gCustomImport.txdName)-1] = '\0';
	clearCustomImportMessages();
}

static bool
chooseCustomImportFile(const char *expectedExt, char *pickedPath, size_t pickedPathSize)
{
	char path[1024];
	path[0] = '\0';
	if(!pickFileDialog(path, sizeof(path), expectedExt))
		return false;
	if(!pathHasExtensionCi(path, expectedExt)){
		snprintf(gCustomImport.error, sizeof(gCustomImport.error),
		         _("Please choose a %s file."), expectedExt);
		return false;
	}
	strncpy(pickedPath, path, pickedPathSize-1);
	pickedPath[pickedPathSize-1] = '\0';
	return true;
}

static int
computeFlagsFromObjectDef(const ObjectDef *obj)
{
	int flags = 0;
	switch(params.objFlagset){
	case GAME_III:
		if(obj->m_normalCull) flags |= 1;
		if(obj->m_noFade) flags |= 2;
		if(obj->m_drawLast) flags |= obj->m_additive ? 8 : 4;
		if(obj->m_isSubway) flags |= 0x10;
		if(obj->m_ignoreLight) flags |= 0x20;
		if(obj->m_noZwrite) flags |= 0x40;
		break;
	case GAME_VC:
		if(obj->m_wetRoadReflection) flags |= 1;
		if(obj->m_noFade) flags |= 2;
		if(obj->m_drawLast) flags |= obj->m_additive ? 8 : 4;
		if(obj->m_isSubway) flags |= 0x10;
		if(obj->m_ignoreLight) flags |= 0x20;
		if(obj->m_noZwrite) flags |= 0x40;
		if(obj->m_noShadows) flags |= 0x80;
		if(obj->m_ignoreDrawDist) flags |= 0x100;
		if(obj->m_isCodeGlass) flags |= 0x200;
		if(obj->m_isArtistGlass) flags |= 0x400;
		break;
	case GAME_SA:
		if(obj->m_drawLast) flags |= obj->m_additive ? 8 : 4;
		if(obj->m_noZwrite) flags |= 0x40;
		if(obj->m_noShadows) flags |= 0x80;
		if(obj->m_noBackfaceCulling) flags |= 0x200000;
		if(obj->m_type == ObjectDef::ATOMIC){
			if(obj->m_wetRoadReflection) flags |= 1;
			if(obj->m_dontCollideWithFlyer) flags |= 0x8000;
			if(obj->m_isCodeGlass) flags |= 0x200;
			if(obj->m_isArtistGlass) flags |= 0x400;
			if(obj->m_isGarageDoor) flags |= 0x800;
			if(obj->m_isDamageable && !obj->m_isTimed) flags |= 0x1000;
			if(obj->m_isTree) flags |= 0x2000;
			if(obj->m_isPalmTree) flags |= 0x4000;
			if(obj->m_isTag) flags |= 0x100000;
			if(obj->m_noCover) flags |= 0x400000;
			if(obj->m_wetOnly) flags |= 0x800000;
		}else if(obj->m_isDoor)
			flags |= 0x20;
		break;
	}
	return flags;
}

static void
uiObjectFlagsEditor(ObjectDef *obj)
{
	switch(params.objFlagset){
	case GAME_III:
		UiCheckbox(_("Normal cull"), &obj->m_normalCull);
		UiCheckbox(_("No Fade"), &obj->m_noFade);
		UiCheckbox(_("Draw Last"), &obj->m_drawLast);
		UiCheckbox(_("Additive Blend"), &obj->m_additive);
		if(obj->m_additive) obj->m_drawLast = true;
		UiCheckbox(_("Is Subway"), &obj->m_isSubway);
		UiCheckbox(_("Ignore Light"), &obj->m_ignoreLight);
		UiCheckbox(_("No Z-write"), &obj->m_noZwrite);
		break;

	case GAME_VC:
		UiCheckbox(_("Wet Road Effect"), &obj->m_wetRoadReflection);
		UiCheckbox(_("No Fade"), &obj->m_noFade);
		UiCheckbox(_("Draw Last"), &obj->m_drawLast);
		UiCheckbox(_("Additive Blend"), &obj->m_additive);
		if(obj->m_additive) obj->m_drawLast = true;
		UiCheckbox(_("Ignore Light"), &obj->m_ignoreLight);
		UiCheckbox(_("No Z-write"), &obj->m_noZwrite);
		UiCheckbox(_("No shadows"), &obj->m_noShadows);
		UiCheckbox(_("Ignore Draw Dist"), &obj->m_ignoreDrawDist);
		UiCheckbox(_("Code Glass"), &obj->m_isCodeGlass);
		UiCheckbox(_("Artist Glass"), &obj->m_isArtistGlass);
		break;

	case GAME_SA: {
		UiCheckbox(_("Draw Last"), &obj->m_drawLast);
		UiCheckbox(_("Additive Blend"), &obj->m_additive);
		if(obj->m_additive) obj->m_drawLast = true;
		UiCheckbox(_("No Z-write"), &obj->m_noZwrite);
		UiCheckbox(_("No shadows"), &obj->m_noShadows);
		UiCheckbox(_("No Backface Culling"), &obj->m_noBackfaceCulling);
		if(obj->m_type == ObjectDef::ATOMIC){
			UiCheckbox(_("Wet Road Effect"), &obj->m_wetRoadReflection);
			UiCheckbox(_("Don't collide with Flyer"), &obj->m_dontCollideWithFlyer);

			int flag = (int)obj->m_isCodeGlass |
				(int)obj->m_isArtistGlass<<1 |
				(int)obj->m_isGarageDoor<<2 |
				(int)obj->m_isDamageable<<3 |
				(int)obj->m_isTree<<4 |
				(int)obj->m_isPalmTree<<5 |
				(int)obj->m_isTag<<6 |
				(int)obj->m_noCover<<7 |
				(int)obj->m_wetOnly<<8;
			ImGui::RadioButton(_("None"), &flag, 0);
			ImGui::RadioButton(_("Code Glass"), &flag, 1);
			ImGui::RadioButton(_("Artist Glass"), &flag, 2);
			ImGui::RadioButton(_("Garage Door"), &flag, 4);
			if(!obj->m_isTimed)
				ImGui::RadioButton(_("Damageable"), &flag, 8);
			ImGui::RadioButton(_("Tree"), &flag, 0x10);
			ImGui::RadioButton(_("Palm Tree"), &flag, 0x20);
			ImGui::RadioButton(_("Tag"), &flag, 0x40);
			ImGui::RadioButton(_("No Cover"), &flag, 0x80);
			ImGui::RadioButton(_("Wet Only"), &flag, 0x100);
			obj->m_isCodeGlass = !!(flag & 1);
			obj->m_isArtistGlass = !!(flag & 2);
			obj->m_isGarageDoor = !!(flag & 4);
			obj->m_isDamageable = !!(flag & 8);
			obj->m_isTree = !!(flag & 0x10);
			obj->m_isPalmTree = !!(flag & 0x20);
			obj->m_isTag = !!(flag & 0x40);
			obj->m_noCover = !!(flag & 0x80);
			obj->m_wetOnly = !!(flag & 0x100);
		}else if(obj->m_type == ObjectDef::CLUMP)
			UiCheckbox(_("Door"), &obj->m_isDoor);
		break;
	}
	}
}

static int
findSuggestedCustomImportId(void)
{
	int limit = NUMOBJECTDEFS;
	int start = gCustomImportPreferredStartId;
	if(start < 0)
		start = 0;
	if(start >= limit)
		start = limit - 1;
	int maxExisting = start - 1;
	for(int i = start; i < limit; i++)
		if(GetObjectDef(i))
			maxExisting = i;
	for(int i = maxExisting + 1; i < limit; i++)
		if(GetObjectDef(i) == nil)
			return i;
	for(int i = start; i < limit; i++)
		if(GetObjectDef(i) == nil)
			return i;
	return -1;
}

static void
beginCustomImportFromPath(const char *path)
{
	char detectedBase[MODELNAMELEN];
	char dffPath[1024];
	char txdPath[1024];
	char colPath[1024];

	resetCustomImportState();
	stripExtensionCopy(path, detectedBase, sizeof(detectedBase));
	if(!getDirectoryCopy(path, gCustomImport.sourceDir, sizeof(gCustomImport.sourceDir)))
		return;
	if(!buildSiblingPath(dffPath, sizeof(dffPath), gCustomImport.sourceDir, detectedBase, ".dff") ||
	   !buildSiblingPath(txdPath, sizeof(txdPath), gCustomImport.sourceDir, detectedBase, ".txd") ||
	   !buildSiblingPath(colPath, sizeof(colPath), gCustomImport.sourceDir, detectedBase, ".col"))
		return;
	if(!doesFileExist(dffPath) || !doesFileExist(txdPath)){
		Toast(TOAST_SPAWN, _("Custom import needs matching .dff and .txd in the same folder"));
		return;
	}

	strncpy(gCustomImport.sourceBase, detectedBase, sizeof(gCustomImport.sourceBase)-1);
	strncpy(gCustomImport.modelName, detectedBase, sizeof(gCustomImport.modelName)-1);
	strncpy(gCustomImport.txdName, detectedBase, sizeof(gCustomImport.txdName)-1);
	strncpy(gCustomImport.dffSource, dffPath, sizeof(gCustomImport.dffSource)-1);
	strncpy(gCustomImport.txdSource, txdPath, sizeof(gCustomImport.txdSource)-1);
	if(doesFileExist(colPath)){
		strncpy(gCustomImport.colSource, colPath, sizeof(gCustomImport.colSource)-1);
		gCustomImport.hasCol = true;
	}
	gOpenCustomImport = true;
}

static bool
hasInvalidModelTokenChars(const char *s)
{
	if(s == nil || s[0] == '\0')
		return true;
	for(const char *p = s; *p; p++)
		if(!isalnum((unsigned char)*p) && *p != '_')
			return true;
	return false;
}

static GameFile*
getOrCreateCustomImportGameFile(GameFile **cache, const char *logicalPath)
{
	if(*cache){
		if((*cache)->sourcePath == nil){
			const char *src = ModloaderGetSourcePath(logicalPath);
			if(src)
				(*cache)->sourcePath = strdup(src);
			else{
				char exportPath[1024];
				if(BuildModloaderLogicalExportPath(logicalPath, exportPath, sizeof(exportPath)))
					(*cache)->sourcePath = strdup(exportPath);
			}
		}
		return *cache;
	}
	char mutablePath[256];
	strncpy(mutablePath, logicalPath, sizeof(mutablePath)-1);
	mutablePath[sizeof(mutablePath)-1] = '\0';
	*cache = NewGameFile(mutablePath);
	return *cache;
}

static bool
spawnCustomImportedObject(int objectId)
{
	ObjectDef *obj = GetObjectDef(objectId);
	if(obj == nil)
		return false;

	rw::V3d position = GetPlacementPosition();
	GameFile *file = IsIplMapDocumentOpen() ?
		GetOrCreateCurrentPlacementIplFile() :
		getOrCreateCustomImportGameFile(&gCustomImportIplFile, CUSTOM_IMPORT_IPL_LOGICAL_PATH);
	int maxIplIndex = -1;
	for(CPtrNode *p = instances.first; p; p = p->next){
		ObjectInst *other = (ObjectInst*)p->item;
		if(other->m_file && file &&
		   LogicalPathEquals(other->m_file->name, file->name) &&
		   other->m_imageIndex < 0 && other->m_iplIndex > maxIplIndex)
			maxIplIndex = other->m_iplIndex;
	}

	ObjectInst *inst = AddInstance();
	inst->m_objectId = objectId;
	inst->m_area = currentArea;
	inst->m_rotation.x = 0.0f;
	inst->m_rotation.y = 0.0f;
	inst->m_rotation.z = 0.0f;
	inst->m_rotation.w = 1.0f;
	inst->m_translation = position;
	inst->m_lodId = -1;
	inst->m_lod = nil;
	inst->m_numChildren = 0;
	inst->m_file = file;
	inst->m_imageIndex = -1;
	inst->m_binInstIndex = -1;
	inst->m_iplIndex = maxIplIndex + 1;
	SetInstIplFilterKey(inst, file ? file->name : nil);
	inst->m_isAdded = true;
	inst->m_iplRotation = IsIplMapDocumentOpen();
	inst->m_isDirty = true;
	inst->m_savedStateValid = false;
	inst->m_wasSavedDeleted = false;
	inst->m_gameEntityExists = false;
	StampChangeSeq(inst);

	if(obj->m_isBigBuilding)
		inst->SetupBigBuilding();
	inst->UpdateMatrix();
	if(!obj->IsLoaded()){
		RequestObject(objectId);
		LoadAllRequestedObjects();
	}

	inst->CreateRwObject();
	if(obj->m_colModel)
		InsertInstIntoSectors(inst);
	else{
		CPtrList *list = inst->m_isBigBuilding
			? &outOfBoundsSector.bigbuildings : &outOfBoundsSector.buildings;
		list->InsertItem(inst);
	}

	ClearSelection();
	inst->Select();
	ObjectInst *pasted[1] = { inst };
	UndoRecordPaste(pasted, 1);
	return true;
}

void
HandleCustomImportDrop(const char *path)
{
	if(path == nil)
		return;
	// The old import wrote into the game's modloader/ folder, which SA-MP
	// players don't have.
	if(InTextDrawMode() && (pathHasExtensionCi(path, ".png") || pathHasExtensionCi(path, ".bmp") ||
	   pathHasExtensionCi(path, ".tga"))){
		AddTextDrawImageLayer(path);
		return;
	}
	if(pathHasExtensionCi(path, ".dff") ||
	   pathHasExtensionCi(path, ".txd") ||
	   pathHasExtensionCi(path, ".col"))
		OpenAddCustomModelDialog(path);
}

static void uiResetPanelLayout(void);

static void
uiUndo(void)
{
	if(InPawnIdeMode()){ PawnEditorRequest(PAWN_EDITOR_UNDO); return; }
	if(InClientScreensMode()){ ClientScreensDo(CLIENT_SCREENS_UNDO); return; }
	if(TextDrawModeShortcut(SC_UNDO))
		return;
	finishTransformPanelEdit();
	Undo();
	Toast(TOAST_UNDO_REDO, _("Undo"));
}

static void
uiRedo(void)
{
	if(InPawnIdeMode()){ PawnEditorRequest(PAWN_EDITOR_REDO); return; }
	if(InClientScreensMode()){ ClientScreensDo(CLIENT_SCREENS_REDO); return; }
	if(TextDrawModeShortcut(SC_REDO))
		return;
	finishTransformPanelEdit();
	Redo();
	Toast(TOAST_UNDO_REDO, _("Redo"));
}

// Flat icon button for the bars; a tool or option that is on is filled
// with the accent, like the tools of a creative suite.
static bool
uiToolbarButton(const char *label, bool active, const char *tooltip, bool enabled = true, ImVec2 size = ImVec2(0, 0))
{
	ImVec4 fill = UiAccentFill();
	ImVec4 hovered = ImGui::GetStyleColorVec4(ImGuiCol_ButtonHovered);
	ImGui::PushStyleColor(ImGuiCol_Button, active ? fill : ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
	ImGui::PushStyleColor(ImGuiCol_ButtonHovered, active ? ImVec4(fill.x, fill.y, fill.z, 0.85f) : hovered);
	ImGui::PushStyleColor(ImGuiCol_ButtonActive, active ? fill : ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));
	ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0, 0, 0, 0));
	if(active) ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1,1,1,1));
	ImGui::BeginDisabled(!enabled);
	bool pressed = ImGui::Button(label, size);
	ImGui::EndDisabled();
	if(active) ImGui::PopStyleColor();
	ImGui::PopStyleColor(4);
	if(tooltip && tooltip[0])
		ImGui::SetItemTooltip("%s", tooltip);
	return pressed;
}

// A thin upright line between groups on a horizontal bar.
static void
uiBarDivider(void)
{
	ImGui::SameLine();
	ImVec2 p = ImGui::GetCursorScreenPos();
	float h = ImGui::GetFrameHeight();
	// A clear but quiet line between the groups, with room on both sides.
	ImVec4 c = ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled);
	c.w *= 0.35f;
	ImGui::GetWindowDrawList()->AddLine(ImVec2(p.x + 6.0f, p.y + h*0.2f), ImVec2(p.x + 6.0f, p.y + h*0.8f),
		ImGui::GetColorU32(c));
	ImGui::Dummy(ImVec2(13.0f, h));
	ImGui::SameLine();
}

// Two or more buttons that work as one choice, in a sunken track.
static bool
uiSegment(const char *label, bool selected)
{
	ImGui::PushStyleColor(ImGuiCol_Button, selected ? ImGui::GetStyleColorVec4(ImGuiCol_Button) : ImVec4(0, 0, 0, 0));
	ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0, 0, 0, 0));
	if(!selected) ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
	bool pressed = ImGui::Button(label);
	if(!selected) ImGui::PopStyleColor();
	ImGui::PopStyleColor(2);
	return pressed;
}

static void
uiToolbarSnapSteps(void)
{
	ImGui::TextDisabled(_("Move step (hold Shift)"));
	static const float intervals[] = { 0.25f, 0.5f, 1, 2, 5, 10, 25, 50 };
	for(float step : intervals){
		char buf[16];
		snprintf(buf, sizeof(buf), "%g m", step);
		if(ImGui::MenuItem(buf, nil, gGizmoSnapTranslate == step))
			gGizmoSnapTranslate = step;
	}
	ImGui::Separator();
	ImGui::TextDisabled(_("Rotate step (hold Shift)"));
	static const float angles[] = { 5, 10, 15, 30, 45, 90 };
	for(float step : angles){
		char buf[16];
		snprintf(buf, sizeof(buf), "%g\xC2\xB0", step);
		if(ImGui::MenuItem(buf, nil, gGizmoSnapAngle == step))
			gGizmoSnapAngle = step;
	}
}

// A small drop-down of fixed steps, for the options bar.
static void
uiStepCombo(const char *id, float *value, const float *steps, int numSteps, const char *unit, const char *tooltip)
{
	char preview[24];
	snprintf(preview, sizeof(preview), "%g%s", *value, unit);
	ImGui::SetNextItemWidth(ImGui::CalcTextSize("000.00 m").x + ImGui::GetFrameHeight());
	if(ImGui::BeginCombo(id, preview)){
		for(int i = 0; i < numSteps; i++){
			char buf[24];
			snprintf(buf, sizeof(buf), "%g%s", steps[i], unit);
			if(ImGui::Selectable(buf, *value == steps[i]))
				*value = steps[i];
		}
		ImGui::EndCombo();
	}
	ImGui::SetItemTooltip("%s", tooltip);
}

static ImRect uiPanelWorkArea(void);

// ---- The ribbon and the 3D view's pills ----
//
// The bar under the menus is a ribbon of grouped commands: a tile (an icon
// over its name, the ribbon's full height) for the commands worth aiming at,
// a stack (three rows of icon beside name) for those that belong to the tile
// beside it or are really a readout, like the snap steps, and the tools in
// one card. Groups are split by a hairline. Measures are in 14px-font units.
// The tool in use's settings, and what is selected, float over the 3D view
// in rounded pills.

static float
uiRibbonUnit(void)
{
	return ImGui::GetFontSize() / 14.0f;
}

// When the window is too narrow for the whole ribbon, whole groups leave it,
// never its sizes or names; each is in a menu too. Picked from the measured
// width (uiCommandBar). Map: 2 no clipboard; 3 undo, redo and history as
// icons only; 4 no To ground and
// Focus; 5 no Open (1 is as 0: the panels are always one tile). TextDraws: 1 no guides
// stack; 2 no zoom; 3 no gap and sizes; 4 no align-to and spacing; 5 no undo.
// Past that it scrolls.
static int gRibbonDensity;
enum { RIBBON_DENSITY_MAX = 5 };

static float
uiMainToolbarHeight(void)
{
	return floorf(80.0f * uiRibbonUnit());
}

// The ribbon's contents: its height less the padding.
static float
uiRibbonInner(void)
{
	return uiMainToolbarHeight() - 10.0f*uiRibbonUnit();
}

// White over a dark theme, black over a light one, at this opacity.
static ImU32
uiRibbonWash(float alpha)
{
	return UiThemeIsLight() ? IM_COL32(0, 0, 0, (int)(alpha*255.0f)) : IM_COL32(255, 255, 255, (int)(alpha*255.0f));
}

static ImVec4
uiRibbonAccent(void)
{
	return ImGui::GetStyleColorVec4(ImGuiCol_CheckMark);
}

// The background a ribbon button wears for its state.
static ImU32
uiRibbonStateFill(bool open, bool hovered, bool held)
{
	// On shows on the icon (the accent), not as a fill: only the pointer washes.
	(void)open;
	if(held) return uiRibbonWash(0.12f);
	if(hovered) return uiRibbonWash(0.06f);
	return 0;
}

// A ribbon icon: Lucide's thin outlines (LU_*).
static void
uiRibbonIcon(ImDrawList *dl, const char *icon, float size, ImVec2 centre, ImU32 col)
{
	ImFont *font = gIconFont ? gIconFont : ImGui::GetFont();
	ImVec2 s = font->CalcTextSizeA(size, FLT_MAX, 0.0f, icon);
	dl->AddText(font, size, ImVec2(floorf(centre.x - s.x*0.5f), floorf(centre.y - s.y*0.5f)), col, icon);
}

// A tile's width: its name's, with room either side, never under 56 (nor
// under gRibbonTileMinWidth, which keeps the editor's tile one width).
static float gRibbonTileMinWidth;
static float
uiRibbonTileWidth(const char *label)
{
	float u = uiRibbonUnit();
	ImVec2 ls = ImGui::GetFont()->CalcTextSizeA(11.5f*u, FLT_MAX, 0.0f, label);
	return floorf(std::max(std::max(56.0f*u, ls.x + 12.0f*u), gRibbonTileMinWidth));
}

// A tile: an icon over a short name. open: its panel is showing (or its mode
// is on); accent: the call to action (Test in game); dot: an amber mark
// (unsaved changes).
// tool: a tool's own colour; while it is the tool in use the tile wears it as
// a 12% wash, a 1.5px border and the icon's and name's colour. Any other tile
// that is on (its panel showing) gets a faint wash and the accent on its icon.
static bool
uiRibbonTile(const char *id, const char *icon, const char *label, const char *tip,
	bool enabled = true, bool open = false, bool accent = false, bool dot = false, ImU32 tool = 0)
{
	float u = uiRibbonUnit();
	ImFont *font = ImGui::GetFont();
	float labelSize = 11.5f*u, iconSize = 24.0f*u;
	ImVec2 ls = font->CalcTextSizeA(labelSize, FLT_MAX, 0.0f, label);
	float w = uiRibbonTileWidth(label);
	float h = uiRibbonInner();
	ImGui::BeginDisabled(!enabled);
	ImVec2 p = ImGui::GetCursorScreenPos();
	// Its name is the button's label, for UI scripts; the id keeps it unique.
	char button[160];
	snprintf(button, sizeof(button), "%s###%s", label, id);
	bool pressed = ImGui::InvisibleButton(button, ImVec2(w, h));
	bool hovered = ImGui::IsItemHovered(), held = ImGui::IsItemActive();
	ImDrawList *dl = ImGui::GetWindowDrawList();
	ImVec2 q(p.x + w, p.y + h);
	ImU32 text = enabled ? ImGui::GetColorU32(ImGuiCol_Text, 0.88f) : ImGui::GetColorU32(ImGuiCol_TextDisabled, 0.6f);
	ImU32 iconCol = enabled ? ImGui::GetColorU32(ImGuiCol_Text) : text;
	if(accent){
		ImVec4 fill = UiAccentFill();
		float k = held ? 0.88f : hovered ? 1.12f : 1.0f;
		dl->AddRectFilled(p, q, ImGui::GetColorU32(ImVec4(fill.x*k, fill.y*k, fill.z*k, 1.0f)), 5.0f*u);
		text = iconCol = IM_COL32_WHITE;
	}else if(tool && open){
		ImVec4 v = ImGui::ColorConvertU32ToFloat4(tool);
		dl->AddRectFilled(p, q, ImGui::GetColorU32(ImVec4(v.x, v.y, v.z, held ? 0.20f : hovered ? 0.16f : 0.12f)), 5.0f*u);
		dl->AddRect(p, q, tool, 5.0f*u, 0, std::max(1.5f, 1.5f*u));
		text = iconCol = tool;
	}else{
		if(ImU32 bg = uiRibbonStateFill(open, hovered, held))
			dl->AddRectFilled(p, q, bg, 5.0f*u);
		if(open && enabled)
			iconCol = ImGui::GetColorU32(ImGuiCol_CheckMark);
	}
	// Icon over name, the pair centred in the tile, 6 apart.
	float top = p.y + (h - iconSize - 6.0f*u - ls.y)*0.5f;
	ImVec2 iconCentre(p.x + w*0.5f, top + iconSize*0.5f);
	uiRibbonIcon(dl, icon, iconSize, iconCentre, iconCol);
	dl->AddText(font, labelSize, ImVec2(floorf(p.x + (w - ls.x)*0.5f), floorf(top + iconSize + 6.0f*u)), text, label);
	if(dot)
		dl->AddCircleFilled(ImVec2(iconCentre.x + iconSize*0.55f, iconCentre.y - iconSize*0.4f), 3.5f*u, IM_COL32(240, 160, 40, 255));
	ImGui::EndDisabled();
	if(tip && tip[0])
		ImGui::SetItemTooltip("%s", tip);
	return pressed;
}

// One row of a stack: an icon beside a name, at (x, y), w by h.
static bool
uiRibbonRow(const char *id, const char *icon, const char *label, const char *tip, ImVec2 at, float w, float h,
	bool enabled = true, bool open = false)
{
	float u = uiRibbonUnit();
	ImFont *font = ImGui::GetFont();
	float size = 11.5f*u, iconSize = 15.0f*u;
	ImGui::SetCursorScreenPos(at);
	ImGui::BeginDisabled(!enabled);
	// Its name and id are the button's label, for UI scripts: they find it by
	// either, in English or translated.
	char button[192];
	snprintf(button, sizeof(button), "%s###%s", label, id);
	bool pressed = ImGui::InvisibleButton(button, ImVec2(w, h));
	bool hovered = ImGui::IsItemHovered(), held = ImGui::IsItemActive();
	ImDrawList *dl = ImGui::GetWindowDrawList();
	if(ImU32 bg = uiRibbonStateFill(open, hovered, held))
		dl->AddRectFilled(at, ImVec2(at.x + w, at.y + h), bg, 5.0f*u);
	ImU32 col = enabled ? ImGui::GetColorU32(ImGuiCol_Text, 0.88f) : ImGui::GetColorU32(ImGuiCol_TextDisabled, 0.6f);
	// On (its panel showing, its option set): the accent on the icon.
	ImU32 iconCol = open && enabled ? ImGui::GetColorU32(ImGuiCol_CheckMark) : col;
	uiRibbonIcon(dl, icon, iconSize, ImVec2(at.x + 6.0f*u + iconSize*0.5f, at.y + h*0.5f), iconCol);
	ImVec2 ls = font->CalcTextSizeA(size, FLT_MAX, 0.0f, label);
	float x = at.x + 6.0f*u + iconSize + 6.0f*u;
	dl->PushClipRect(at, ImVec2(at.x + w - 4.0f*u, at.y + h), true);
	dl->AddText(font, size, ImVec2(floorf(x), floorf(at.y + (h - ls.y)*0.5f)), col, label);
	dl->PopClipRect();
	ImGui::EndDisabled();
	if(tip && tip[0])
		ImGui::SetItemTooltip("%s", tip);
	return pressed;
}

// A stack's geometry: its column, and the size of each of its three rows.
struct RibbonStack
{
	ImVec2 at;
	float w, h;
	ImVec2 row(int i) const { return ImVec2(at.x, at.y + i*(h + 4.0f*uiRibbonUnit())); }
};

static RibbonStack
uiBeginRibbonStack(void)
{
	float u = uiRibbonUnit();
	RibbonStack s;
	s.at = ImGui::GetCursorScreenPos();
	s.w = floorf(100.0f*u);
	s.h = floorf((uiRibbonInner() - 8.0f*u) / 3.0f);
	return s;
}

static void
uiEndRibbonStack(const RibbonStack &s)
{
	ImGui::SetCursorScreenPos(s.at);
	ImGui::Dummy(ImVec2(s.w, uiRibbonInner()));
}

// The space between two things in a group, and the hairline between groups.
static void
uiRibbonGap(void)
{
	ImGui::SameLine(0.0f, floorf(4.0f*uiRibbonUnit()));
}

static void
uiRibbonSeparator(void)
{
	float u = uiRibbonUnit();
	ImGui::SameLine(0.0f, floorf(10.0f*u));
	ImVec2 p = ImGui::GetCursorScreenPos();
	float h = uiRibbonInner(), line = std::min(58.0f*u, h);
	ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(p.x, p.y + (h - line)*0.5f), ImVec2(p.x + 1.0f, p.y + (h + line)*0.5f),
		uiRibbonWash(0.11f));
	ImGui::Dummy(ImVec2(1.0f, h));
	ImGui::SameLine(0.0f, floorf(10.0f*u));
}

// A snap step as a readout pill (RbxNative's snap_readout): the axis's icon
// and the step on the field grey, dim while snapping is off. A click opens
// the steps to pick from, with the switch for snapping at the top.
static void
uiRibbonSnapRow(const char *id, const char *icon, float *value, const float *steps, int n, const char *unit,
	const char *stepTip, const char *snapTip, const RibbonStack &s, int row)
{
	float u = uiRibbonUnit();
	ImVec2 at = s.row(row);
	char popup[64];
	snprintf(popup, sizeof(popup), "%s_steps", id);
	bool showing = ImGui::IsPopupOpen(popup);
	ImGui::SetCursorScreenPos(at);
	if(ImGui::InvisibleButton(id, ImVec2(s.w, s.h))){
		ImGui::SetNextWindowPos(ImVec2(at.x, at.y + s.h + 2.0f));
		ImGui::OpenPopup(popup);
	}
	bool hovered = ImGui::IsItemHovered();
	ImGui::SetItemTooltip("%s\n%s", stepTip, snapTip);
	ImDrawList *dl = ImGui::GetWindowDrawList();
	ImVec2 f1(at.x + s.w, at.y + s.h);
	float r = 5.0f*u;
	dl->AddRectFilled(at, f1, ImGui::GetColorU32(hovered ? ImGuiCol_FrameBgHovered : ImGuiCol_FrameBg), r);
	dl->AddRect(at, f1, showing ? ImGui::GetColorU32(ImGuiCol_CheckMark, 0.55f) : uiRibbonWash(0.07f), r);
	ImU32 col = showing || hovered ? ImGui::GetColorU32(ImGuiCol_Text) :
		gGizmoSnap ? ImGui::GetColorU32(ImGuiCol_Text, 0.88f) : ImGui::GetColorU32(ImGuiCol_TextDisabled);
	float iconSize = 14.0f*u;
	uiRibbonIcon(dl, icon, iconSize, ImVec2(at.x + 9.0f*u + iconSize*0.5f, at.y + s.h*0.5f), gGizmoSnap ? ImGui::GetColorU32(ImGuiCol_CheckMark) : col);
	char label[32];
	snprintf(label, sizeof(label), "%g%s", *value, unit);
	ImFont *font = ImGui::GetFont();
	float size = 11.5f*u;
	ImVec2 ls = font->CalcTextSizeA(size, FLT_MAX, 0.0f, label);
	dl->AddText(font, size, ImVec2(floorf(at.x + 9.0f*u + iconSize + 7.0f*u), floorf(at.y + (s.h - ls.y)*0.5f)), col, label);
	uiRibbonIcon(dl, LU_CHEVRON_DOWN, 12.0f*u, ImVec2(f1.x - 11.0f*u, at.y + s.h*0.5f), ImGui::GetColorU32(ImGuiCol_Text, 0.45f));
	if(ImGui::BeginPopup(popup)){
		UiCheckbox(_("Snap to steps"), &gGizmoSnap);
		ImGui::SetItemTooltip("%s", snapTip);
		ImGui::Separator();
		ImGui::TextDisabled("%s", stepTip);
		for(int i = 0; i < n; i++){
			char buf[24];
			snprintf(buf, sizeof(buf), "%g%s", steps[i], unit);
			if(ImGui::MenuItem(buf, nil, *value == steps[i]))
				*value = steps[i];
		}
		ImGui::EndPopup();
	}
}

// Square icon buttons in a grid, rows of the ribbon's height: commands
// whose pictures say what they do, their names in the tooltips.
struct RibbonIconCell { const char *id, *icon, *tip; bool enabled; bool open = false; };
static int
uiRibbonIconGrid(const RibbonIconCell *cells, int columns, int rows)
{
	float u = uiRibbonUnit(), gap = floorf(4.0f*u);
	float cell = floorf((uiRibbonInner() - gap*(rows - 1)) / rows);
	cell = std::min(cell, floorf(30.0f*u));
	float top = floorf((uiRibbonInner() - (cell*rows + gap*(rows - 1)))*0.5f);
	ImVec2 origin = ImGui::GetCursorScreenPos();
	ImDrawList *dl = ImGui::GetWindowDrawList();
	int clicked = -1;
	for(int i = 0; i < columns*rows; i++){
		const RibbonIconCell &c = cells[i];
		if(c.id == nil)
			continue;
		ImVec2 at(origin.x + (i % columns)*(cell + gap), origin.y + top + (i / columns)*(cell + gap));
		ImGui::SetCursorScreenPos(at);
		ImGui::BeginDisabled(!c.enabled);
		if(ImGui::InvisibleButton(c.id, ImVec2(cell, cell)))
			clicked = i;
		bool hovered = ImGui::IsItemHovered(), held = ImGui::IsItemActive();
		ImGui::EndDisabled();
		if(c.tip)
			ImGui::SetItemTooltip("%s", c.tip);
		if(ImU32 bg = uiRibbonStateFill(c.open, hovered && c.enabled, held))
			dl->AddRectFilled(at, ImVec2(at.x + cell, at.y + cell), bg, 5.0f*u);
		ImU32 col = c.enabled ? ImGui::GetColorU32(ImGuiCol_Text, 0.88f) : ImGui::GetColorU32(ImGuiCol_TextDisabled, 0.6f);
		if(c.open && c.enabled)
			col = ImGui::GetColorU32(ImGuiCol_CheckMark);
		uiRibbonIcon(dl, c.icon, 17.0f*u, ImVec2(at.x + cell*0.5f, at.y + cell*0.5f), col);
	}
	ImGui::SetCursorScreenPos(origin);
	ImGui::Dummy(ImVec2(cell*columns + gap*(columns - 1), uiRibbonInner()));
	return clicked;
}

// Brush mode with the Asset Browser's object, or a hint to pick one.
static void
uiStartBrush(void)
{
	int id = GetSpawnObjectId();
	if(id >= 0)
		EnterBrushMode(id);
	else{
		showBrowserWindow = true;
		Toast(TOAST_SPAWN, _("Pick the object to paint in the Asset Browser first."));
	}
}

static void
uiMainToolbar(void)
{
	char tip[320];
	bool selected = selection.first != nil;

	// File and history. Undo and redo never leave: when the window is
	// narrow they keep only their icons.
	// Open leaves last of all (File > Open Map and its shortcut stay).
	if(gRibbonDensity < 5){
		snprintf(tip, sizeof(tip), "%s (%s)", _("Open Map..."), ShortcutLabel(SC_OPEN_MAP));
		if(uiRibbonTile("open", LU_FOLDER_OPEN, _("Open"), tip, isSA()))
			requestMapAction(MAP_ACTION_OPEN);
		uiRibbonGap();
	}
	snprintf(tip, sizeof(tip), "%s (%s)", _("Save"), ShortcutLabel(SC_SAVE_MAP));
	if(uiRibbonTile("save", LU_SAVE, _("Save"), tip, isSA(), false, false, mapHasUnsavedChanges()))
		savePawnMap();
	uiRibbonGap();
	char undoTip[160], redoTip[160];
	snprintf(undoTip, sizeof(undoTip), "%s (%s)", _("Undo"), ShortcutLabel(SC_UNDO));
	snprintf(redoTip, sizeof(redoTip), "%s (%s)", _("Redo"), ShortcutLabel(SC_REDO));
	if(gRibbonDensity < 3){
		RibbonStack s = uiBeginRibbonStack();
		if(uiRibbonRow("undo", LU_UNDO_2, _("Undo"), undoTip, s.row(0), s.w, s.h)) uiUndo();
		if(uiRibbonRow("redo", LU_REDO_2, _("Redo"), redoTip, s.row(1), s.w, s.h)) uiRedo();
		if(uiRibbonRow("history", LU_HISTORY, _("History"), _("History"), s.row(2), s.w, s.h, true, showHistoryWindow))
			showHistoryWindow ^= 1;
		uiEndRibbonStack(s);
	}else{
		const RibbonIconCell cells[] = {
			{ "undo_icon", LU_UNDO_2, undoTip, true },
			{ "redo_icon", LU_REDO_2, redoTip, true },
			{ "history_icon", LU_HISTORY, _("History"), true, showHistoryWindow },
		};
		switch(uiRibbonIconGrid(cells, 1, 3)){
		case 0: uiUndo(); break;
		case 1: uiRedo(); break;
		case 2: showHistoryWindow ^= 1; break;
		}
	}

	// The clipboard.
	if(gRibbonDensity < 2){
		uiRibbonSeparator();
		snprintf(tip, sizeof(tip), "%s (%s)", _(GetShortcutInfo(SC_COPY)->name), ShortcutLabel(SC_COPY));
		if(uiRibbonTile("copy", LU_COPY, _("Copy"), tip, selected))
			uiRunShortcut(SC_COPY);
		uiRibbonGap();
		RibbonStack s = uiBeginRibbonStack();
		static const struct { const char *id, *icon, *label; int action; bool needsSelection; } rows[] = {
			{ "paste", LU_CLIPBOARD_PASTE, N_("Paste"), SC_PASTE, false },
			{ "cut", LU_SCISSORS, N_("Cut"), SC_CUT, true },
			{ "duplicate", LU_COPY_PLUS, N_("Duplicate"), SC_DUPLICATE, true },
		};
		for(int i = 0; i < IM_ARRAYSIZE(rows); i++){
			snprintf(tip, sizeof(tip), "%s (%s)", _(GetShortcutInfo(rows[i].action)->name), ShortcutLabel(rows[i].action));
			if(uiRibbonRow(rows[i].id, rows[i].icon, _(rows[i].label), tip, s.row(i), s.w, s.h, !rows[i].needsSelection || selected))
				uiRunShortcut(rows[i].action);
		}
		uiEndRibbonStack(s);
	}

	// The tools, and the steps a Shift+drag snaps to.
	uiRibbonSeparator();
	{
		char selectTip[160], moveTip[160], rotateTip[160], brushTip[200];
		snprintf(selectTip, sizeof(selectTip), "%s", _("Select\nClick objects to select them, drag them to move along the ground."));
		snprintf(moveTip, sizeof(moveTip), _("Move (%s)\nDrag the arrows on the selected object."), ShortcutLabel(SC_GIZMO_MOVE));
		snprintf(rotateTip, sizeof(rotateTip), _("Rotate (%s)\nDrag the rings on the selected object."), ShortcutLabel(SC_GIZMO_ROTATE));
		snprintf(brushTip, sizeof(brushTip), "%s",
			_("Brush\nPaint copies of the Asset Browser's object onto the world. Its settings are over the 3D view."));
		// Each tool's own pastel (RbxNative's tool accents), on its tile while in use.
		struct ToolTile { const char *id, *icon, *label, *tip; bool active; ImU32 colour; };
		const ToolTile tools[] = {
			{ "select", LU_MOUSE_POINTER_2, N_("Select"), selectTip, !gBrushMode && !gGizmoEnabled, IM_COL32(0x8F, 0xB8, 0xFF, 255) },
			{ "move", LU_MOVE, N_("Move"), moveTip, !gBrushMode && gGizmoEnabled && gGizmoMode == GIZMO_TRANSLATE, IM_COL32(0x8F, 0xE0, 0xB0, 255) },
			{ "rotate", LU_ROTATE_CW, N_("Rotate"), rotateTip, !gBrushMode && gGizmoEnabled && gGizmoMode == GIZMO_ROTATE, IM_COL32(0xFF, 0xC9, 0x8F, 255) },
			{ "brush", LU_PAINTBRUSH, N_("Brush"), brushTip, gBrushMode, IM_COL32(0xFF, 0x9B, 0xE0, 255) },
		};
		int pick = -1;
		for(int i = 0; i < IM_ARRAYSIZE(tools); i++){
			if(i) uiRibbonGap();
			if(uiRibbonTile(tools[i].id, tools[i].icon, _(tools[i].label), tools[i].tip, true, tools[i].active, false, false,
			   UiThemeIsLight() ? ImGui::GetColorU32(ImGuiCol_CheckMark) : tools[i].colour))
				pick = i;
		}
		// Beside the brush: which virtual world and interior the view shows,
		// as the box at the top right of the 3D view has them.
		if(isSA()){
			uiRibbonGap();
			bool elsewhere = gPlayerViewWorld != 0 || currentArea != 0;
			char viewTip[256];
			snprintf(viewTip, sizeof(viewTip), _("World and interior shown\nVirtual world %d, interior %d.\n"
				"Other interiors' objects are hidden; the virtual world counts in Player view, as in game."),
				gPlayerViewWorld, currentArea);
			if(uiRibbonTile("view_world", LU_EYE, _("World"), viewTip, true, ImGui::IsPopupOpen("##view_world"), false, elsewhere))
				ImGui::OpenPopup("##view_world");
			if(ImGui::BeginPopup("##view_world")){
				ImGui::TextDisabled("%s", _("What the 3D view shows"));
				ImGui::TextDisabled("%s", _("The virtual world counts in Player view."));
				ImGui::SetNextItemWidth(ImGui::GetFontSize() * 6.0f);
				if(ImGui::InputInt(_("Virtual world"), &gPlayerViewWorld))
					gPlayerViewWorld = std::max(0, gPlayerViewWorld);
				ImGui::SetNextItemWidth(ImGui::GetFontSize() * 6.0f);
				if(ImGui::InputInt(_("Interior"), &currentArea))
					currentArea = clamp(currentArea, 0, MAX_INTERIOR_AREA_CODE);
				ImGui::BeginDisabled(!elsewhere);
				if(ImGui::Button(_("Back to the outside world (0, 0)"), ImVec2(-FLT_MIN, 0))){
					gPlayerViewWorld = 0;
					currentArea = 0;
				}
				ImGui::EndDisabled();
				ImGui::TextDisabled("%s", _("Game > Interiors lists GTA's interiors to go to."));
				ImGui::EndPopup();
			}
		}
		if(pick == 3){
			if(gBrushMode) ExitBrushMode();
			else uiStartBrush();
		}else if(pick >= 0){
			if(gBrushMode) ExitBrushMode();
			if(pick == 0) gGizmoEnabled = false;
			else uiRunShortcut(pick == 1 ? SC_GIZMO_MOVE : SC_GIZMO_ROTATE);
		}
	}
	uiRibbonSeparator();
	{
		// The steps a Shift+drag snaps to, each with the switch for snapping.
		RibbonStack s = uiBeginRibbonStack();
		s.w = floorf(100.0f*uiRibbonUnit());
		s.h = floorf(28.0f*uiRibbonUnit());
		float pairH = s.h*2.0f + 4.0f*uiRibbonUnit();
		ImVec2 stackTop = s.at;
		s.at.y += floorf((uiRibbonInner() - pairH)*0.5f);
		static const float intervals[] = { 0.25f, 0.5f, 1, 2, 5, 10, 25, 50 };
		static const float angles[] = { 5, 10, 15, 30, 45, 90 };
		snprintf(tip, sizeof(tip), _("Step snapping: hold Shift while dragging the gizmo\n"
			"to move in %g m steps or rotate in %g\xC2\xB0 steps.\nRight-click to change the steps."),
			gGizmoSnapTranslate, gGizmoSnapAngle);
		uiRibbonSnapRow("move_step", LU_MOVE, &gGizmoSnapTranslate, intervals, IM_ARRAYSIZE(intervals),
			" m", _("Move step (hold Shift)"), tip, s, 0);
		uiRibbonSnapRow("rotate_step", LU_ROTATE_CW, &gGizmoSnapAngle, angles, IM_ARRAYSIZE(angles),
			"\xC2\xB0", _("Rotate step (hold Shift)"), tip, s, 1);
		s.at = stackTop;
		uiEndRibbonStack(s);
	}

	// What to do with the selection, and how the view draws.
	uiRibbonSeparator();
	if(gRibbonDensity < 4){
		snprintf(tip, sizeof(tip), "%s (%s)", _(GetShortcutInfo(SC_SNAP_TO_GROUND)->name), ShortcutLabel(SC_SNAP_TO_GROUND));
		if(uiRibbonTile("drop", LU_ARROW_DOWN_TO_LINE, _("To ground"), tip, selected))
			uiRunShortcut(SC_SNAP_TO_GROUND);
		uiRibbonGap();
		snprintf(tip, sizeof(tip), "%s (%s)", _(GetShortcutInfo(SC_FOCUS_SELECTION)->name), ShortcutLabel(SC_FOCUS_SELECTION));
		if(uiRibbonTile("focus", LU_LOCATE_FIXED, _("Focus"), tip, selected))
			uiRunShortcut(SC_FOCUS_SELECTION);
		uiRibbonGap();
	}
	{
		RibbonStack s = uiBeginRibbonStack();
		snprintf(tip, sizeof(tip), "%s (%s)", _(GetShortcutInfo(SC_PLAYER_VIEW)->name), ShortcutLabel(SC_PLAYER_VIEW));
		if(uiRibbonRow("player", LU_USER, _("Player view"), tip, s.row(0), s.w, s.h, true, gPlayerView))
			uiRunShortcut(SC_PLAYER_VIEW);
		snprintf(tip, sizeof(tip), "%s (%s)", _(GetShortcutInfo(SC_OUTLINE_OBJECTS)->name), ShortcutLabel(SC_OUTLINE_OBJECTS));
		if(uiRibbonRow("outline", LU_SQUARE_DASHED, _("Outlines"), tip, s.row(1), s.w, s.h, true, gOutlineMapObjects))
			uiRunShortcut(SC_OUTLINE_OBJECTS);
		if(uiRibbonRow("outline_selection", LU_MOUSE_POINTER_2, _("Selection outline"),
		   _("Draws the edges of selected and hovered objects, so invisible ones\n"
		   "can be seen. Off leaves only the tint above."), s.row(2), s.w, s.h, true, gOutlineSelection))
			gOutlineSelection = !gOutlineSelection;
		uiEndRibbonStack(s);
	}

	// The panels, lit while they show.
	uiRibbonSeparator();
	struct PanelTile { const char *id, *icon, *label; int action; bool *open; };
	const PanelTile panels[] = {
		{ "objects", LU_BOX, N_("Objects"), SC_WINDOW_BROWSER, &showBrowserWindow },
		{ "textures", LU_IMAGE, N_("Textures"), SC_WINDOW_TEXTURES, &showTextureBrowserWindow },
	};
	for(int i = 0; i < IM_ARRAYSIZE(panels); i++){
		const PanelTile &t = panels[i];
		snprintf(tip, sizeof(tip), "%s (%s)", _(GetShortcutInfo(t.action)->name), ShortcutLabel(t.action));
		if(i) uiRibbonGap();
		if(uiRibbonTile(t.id, t.icon, _(t.label), tip, true, *t.open))
			uiRunShortcut(t.action);
	}

	// The smaller panels, in three groups: the selection's, the world's and
	// the view's, then the checks and logs.
	struct PanelRow { const char *id, *icon, *menuIcon, *label; int action; bool *open; };
	const PanelRow details[] = {
		{ "map_objects", LU_LAYERS, ICON_FA_LAYER_GROUP, N_("Map Objects"), SC_WINDOW_MAP_OBJECTS, &showMapObjectsWindow },
		{ "object_info", LU_INFO, ICON_FA_CIRCLE_INFO, N_("Object Info"), SC_WINDOW_OBJECT_INFO, &showInstanceWindow },
		{ "tools", LU_WRENCH, ICON_FA_WRENCH, N_("Tools"), SC_WINDOW_TOOLS, &showToolsWindow },
	};
	const PanelRow world[] = {
		{ "time_weather", LU_CLOUD_SUN, ICON_FA_CLOUD_SUN, N_("Time & Weather"), SC_WINDOW_TIME_WEATHER, &showTimeWeatherWindow },
		{ "view", LU_EYE, ICON_FA_SLIDERS, N_("View"), SC_WINDOW_VIEW, &showViewWindow },
		{ "camera", LU_VIDEO, ICON_FA_VIDEO, N_("Camera"), SC_WINDOW_CAMERA, &showEditorWindow },
	};
	const PanelRow checks[] = {
		{ "map_check", LU_LIST_CHECKS, ICON_FA_LIST_CHECK, N_("Map Check"), SC_WINDOW_MAP_CHECK, &showMapCheckWindow },
		{ "changes", LU_FILE_DIFF, ICON_FA_CODE_COMPARE, N_("Changes"), SC_WINDOW_CHANGES, &showDiffWindow },
		{ "log", LU_SCROLL_TEXT, ICON_FA_LIST, N_("Log"), SC_WINDOW_LOG, &showLogWindow },
	};
	// One Panels tile lists them all: the stacks of small rows were cramped.
	uiRibbonGap();
	ImVec2 at = ImGui::GetCursorScreenPos();
	char label[64];
	snprintf(label, sizeof(label), "%s " ICON_FA_CARET_DOWN, _("Panels"));
	if(uiRibbonTile("panels", LU_APP_WINDOW, label, _("Open or close a panel."))){
		ImGui::SetNextWindowPos(ImVec2(at.x, at.y + uiRibbonInner() + 2.0f));
		ImGui::OpenPopup("##ribbon_panels");
	}
	if(ImGui::BeginPopup("##ribbon_panels")){
		auto items = [&](const PanelRow *rows, int n){
			for(int i = 0; i < n; i++){
				char item[96];
				snprintf(item, sizeof(item), "%s###%s", _(rows[i].label), rows[i].id);
				if(ImGui::MenuItemEx(item, rows[i].menuIcon, ShortcutLabel(rows[i].action), *rows[i].open))
					uiRunShortcut(rows[i].action);
			}
		};
		items(details, IM_ARRAYSIZE(details));
		ImGui::Separator();
		items(world, IM_ARRAYSIZE(world));
		ImGui::Separator();
		items(checks, IM_ARRAYSIZE(checks));
		ImGui::Separator();
		if(ImGui::MenuItemEx(L("Reset Panel Layout"), ICON_FA_TABLE_COLUMNS))
			uiResetPanelLayout();
		ImGui::SetItemTooltip(_("Restores the panels to one column on the right: the browser above Object Info."));
		ImGui::EndPopup();
	}
}

// The ribbon's right end, outside its scrolling: the session (multiplayer)
// and the call to action, Test in game. Its width, then the tiles.
static float
uiRibbonRightEndWidth(void)
{
	// The same in every editor, so the right end never comes and goes;
	// TextDraws adds its Canvas in front.
	float u = uiRibbonUnit();
	float canvas = InTextDrawMode() ? uiRibbonTileWidth(_("Canvas")) + floorf(4.0f*u) : 0.0f;
	if(!isSA())
		return canvas > 0.0f ? canvas + floorf(6.0f*u) : 0.0f;
	return canvas + uiRibbonTileWidth(_("Multiplayer")) + floorf(4.0f*u) + uiRibbonTileWidth(_("Test in game")) + floorf(10.0f*u);
}

// TextDraws' canvas settings: the screen, previews, background, HUD, guides.
static void
uiTextDrawsCanvasTile(void)
{
	ImVec2 at = ImGui::GetCursorScreenPos();
	if(uiRibbonTile("canvas", LU_MONITOR, _("Canvas"), _("The screen, previews, background, HUD, guides and nudging."))){
		// Under the tile, kept inside the window near its right edge.
		float popupW = ImGui::GetFontSize() * 24.0f;
		float x = std::min(at.x, ImGui::GetMainViewport()->Pos.x + ImGui::GetMainViewport()->Size.x - popupW - 8.0f);
		ImGui::SetNextWindowPos(ImVec2(x, at.y + uiRibbonInner() + 2.0f));
		ImGui::OpenPopup("##canvas_settings");
	}
	// A fixed width: its rows fill the popup, and an auto-sized popup grows
	// with them past the window's edge.
	ImGui::SetNextWindowSizeConstraints(ImVec2(ImGui::GetFontSize() * 24.0f, 0),
		ImVec2(ImGui::GetFontSize() * 24.0f, FLT_MAX));
	if(ImGui::BeginPopup("##canvas_settings")){
		TextDrawsCanvasSettings();
		ImGui::EndPopup();
	}
}

static void
uiRibbonRightEnd(void)
{
	char tip[160];
	if(InTextDrawMode()){
		uiTextDrawsCanvasTile();
		uiRibbonGap();
	}
	if(!isSA())
		return;
	if(uiRibbonTile("multiplayer", LU_USERS, _("Multiplayer"),
	   _("Edit this map together with others: host it, or join someone's."), true, showMultiplayerWindow))
		showMultiplayerWindow ^= 1;
	uiRibbonGap();
	snprintf(tip, sizeof(tip), "%s (%s)", _("Test in game"), ShortcutLabel(SC_TEST_IN_GAME));
	if(uiRibbonTile("test", LU_PLAY, _("Test in game"), tip, true, false, true))
		uiRunShortcut(SC_TEST_IN_GAME);
}

// A rounded, see-through pill over the 3D view.
static bool
uiBeginOverlayPill(const char *id, ImVec2 pos, ImVec2 pivot)
{
	ImGui::SetNextWindowPos(pos, ImGuiCond_Always, pivot);
	ImGui::SetNextWindowBgAlpha(0.85f);
	ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 10.0f);
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(6.0f, 5.0f));
	ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(4.0f, 4.0f));
	ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(8.0f, 4.0f));
	ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.0f);
	ImGui::PushStyleColor(ImGuiCol_WindowBg, ImGui::GetStyleColorVec4(ImGuiCol_TitleBg));
	ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(1.0f, 1.0f, 1.0f, UiThemeIsLight() ? 0.0f : 0.07f));
	return ImGui::Begin(id, nil, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize |
		ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoFocusOnAppearing |
		ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoMove);
}

static void
uiEndOverlayPill(void)
{
	ImGui::End();
	ImGui::PopStyleColor(2);
	ImGui::PopStyleVar(5);
}

// How much of the 3D view's bottom the selection pill takes, for the key
// display to stand above it rather than under it (last frame's).
static float gViewportBottomInset;

float
ViewportBottomOverlayInset(void)
{
	return gViewportBottomInset;
}

// The Getting started checklist: each step ticks itself off when done, and
// the next one says how. Closed with its X, back from Help. Whether it shows.
static bool
uiGettingStarted(const ImRect &view, float margin)
{
	bool closed = (gGettingStarted & GS_CLOSED) || (!gGettingStartedRead && IsAutomatedRun());
	if(closed || !isSA() || StartScreenOpen() || BuildReplayActive())
		return false;
	// What has been done, from what the editor sees.
	int before = gGettingStarted;
	if(gCameraHintDone)
		gGettingStarted |= GS_LOOK;
	int objects, removed;
	countMapContents(&objects, &removed);
	if(objects > 0)
		gGettingStarted |= GS_PLACE;
	// The selected object moved or turned, out of placing.
	static ObjectInst *watched;
	static rw::V3d watchedAt;
	static rw::Quat watchedTurn;
	ObjectInst *selected = selection.first ? (ObjectInst*)selection.first->item : nil;
	if(selected != watched || gPlaceMode || gPrefabPlaceMode || gBrushMode){
		watched = selected;
		if(selected){
			watchedAt = selected->m_translation;
			watchedTurn = selected->m_rotation;
		}
	}else if(selected && (memcmp(&watchedAt, &selected->m_translation, sizeof(watchedAt)) != 0 ||
	         memcmp(&watchedTurn, &selected->m_rotation, sizeof(watchedTurn)) != 0))
		gGettingStarted |= GS_MOVE;
	if(gGettingStarted != before)
		saveSaveSettings();

	float width = ImGui::GetFontSize()*19.0f;
	if(view.GetWidth() < width + margin*4.0f || view.GetHeight() < ImGui::GetFontSize()*16.0f)
		return false;
	bool shown = uiBeginOverlayPill("##overlay_getting_started", ImVec2(view.Max.x - margin, view.Max.y - margin), ImVec2(1, 1));
	if(shown){
		struct Step { int bit; const char *name; };
		static const Step steps[] = {
			{ GS_LOOK, N_("Look around") }, { GS_PLACE, N_("Place an object") }, { GS_MOVE, N_("Move it") },
			{ GS_SAVE, N_("Save the map") }, { GS_SEARCH, N_("Find any command") },
		};
		int done = 0;
		for(const Step &st : steps)
			done += (gGettingStarted & st.bit) != 0;
		ImGui::AlignTextToFramePadding();
		ImGui::Text(ICON_FA_LIST_CHECK " %s", _("Getting started"));
		ImGui::SameLine();
		ImGui::TextDisabled("%d/%d", done, (int)IM_ARRAYSIZE(steps));
		ImGui::SameLine(width - ImGui::GetFrameHeight());
		if(ImGui::SmallButton(ICON_FA_XMARK "##getting_started_close")){
			gGettingStarted |= GS_CLOSED;
			saveSaveSettings();
		}
		ImGui::SetItemTooltip("%s", _("Hide the checklist. Help shows it again."));
		ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + width);
		bool next = true;
		for(const Step &st : steps){
			if(gGettingStarted & st.bit){
				ImGui::TextDisabled(ICON_FA_CHECK " %s", _(st.name));
				continue;
			}
			if(!next){
				ImGui::Text("   %s", _(st.name));
				continue;
			}
			// The first step not done: how to do it.
			next = false;
			ImGui::Text(ICON_FA_ARROW_POINTER " %s", _(st.name));
			ImGui::Indent();
			switch(st.bit){
			case GS_LOOK: {
				int look = cameraActiveLookButton();
				const char *button = look == 1 ? _("Left") : look == 2 ? _("Middle") : _("Right");
				ImGui::TextDisabled(_("Hold the %s mouse button in the 3D view and drag; W A S D fly while it's held."), button);
				break;
			}
			case GS_PLACE:
				ImGui::TextDisabled("%s", _("In the Asset Browser, pick an object, press Place, then click in the world."));
				if(ImGui::SmallButton(TI(ICON_FA_MAGNIFYING_GLASS, "Browse objects")))
					showBrowserWindow = true;
				break;
			case GS_MOVE:
				ImGui::TextDisabled(_("Click it, then drag the gizmo's arrows. %s moves, %s turns; Object Info has the rest."),
					uiKey(SC_GIZMO_MOVE), uiKey(SC_GIZMO_ROTATE));
				break;
			case GS_SAVE:
				ImGui::TextDisabled(_("%s writes a .pwn: its first lines say what your gamemode calls."), uiKey(SC_SAVE_MAP));
				if(ImGui::SmallButton(TI(ICON_FA_FLOPPY_DISK, "Save")))
					uiRunShortcut(SC_SAVE_MAP);
				break;
			case GS_SEARCH:
				ImGui::TextDisabled(_("Don't know where something is? %s searches every command and how-to."), uiKey(SC_COMMAND_SEARCH));
				if(ImGui::SmallButton(TI(ICON_FA_MAGNIFYING_GLASS, "Search")))
					gOpenCommandSearch = true;
				break;
			}
			ImGui::Unindent();
		}
		if(next){
			ImGui::TextWrapped("%s", _("All done. Help > How Do I... has more, and the search finds the rest."));
			if(ImGui::SmallButton(_("Close"))){
				gGettingStarted |= GS_CLOSED;
				saveSaveSettings();
			}
		}
		ImGui::PopTextWrapPos();
	}
	uiEndOverlayPill();
	return true;
}

int
GettingStartedSteps(void)
{
	return gGettingStarted;
}

static void
uiViewportOverlay(void)
{
	gViewportBottomInset = 0.0f;
	if(!InMapMode())
		return;
	ImRect view = uiPanelWorkArea();
#ifdef IMGUI_HAS_DOCK
	if(ImGuiDockNode *central = ImGui::DockBuilderGetCentralNode(ImHashStr("HaumeaDockSpace")))
		view = ImRect(central->Pos, ImVec2(central->Pos.x + central->Size.x, central->Pos.y + central->Size.y));
#endif
	float margin = ImGui::GetFontSize()*0.6f;
	char tip[320];

	// Left: the settings of the tool in use (the ribbon picks the tool).
	if(uiBeginOverlayPill("##overlay_transform", ImVec2(view.Min.x + margin, view.Min.y + margin), ImVec2(0, 0))){
		const char *toolName = gBrushMode ? TI(ICON_FA_PAINTBRUSH, "Brush") : !gGizmoEnabled ? TI(ICON_FA_ARROW_POINTER, "Select") :
			gGizmoMode == GIZMO_ROTATE ? TI(ICON_FA_ROTATE, "Rotate") : TI(ICON_FA_ARROWS_UP_DOWN_LEFT_RIGHT, "Move");
		const char *toolKey = gBrushMode || !gGizmoEnabled ? "" : gGizmoMode == GIZMO_ROTATE ? ShortcutLabel(SC_GIZMO_ROTATE) : ShortcutLabel(SC_GIZMO_MOVE);
		ImGui::AlignTextToFramePadding();
		ImGui::TextUnformatted(toolName);
		if(toolKey[0]){
			ImGui::SameLine(0.0f, 4.0f);
			ImGui::TextDisabled("%s", toolKey);
		}

		if(gBrushMode){
			// The brush's settings; the rest are in the Tools panel.
			float field = ImGui::GetFontSize() * 3.6f;
			uiBarDivider();
			ImGui::AlignTextToFramePadding();
			ImGui::TextUnformatted(_("Radius:"));
			ImGui::SameLine();
			ImGui::SetNextItemWidth(field);
			if(ImGui::InputFloat("##brush_radius", &gBrushRadius, 0.0f, 0.0f, "%.1f m"))
				gBrushRadius = clamp(gBrushRadius, 0.0f, 500.0f);
			ImGui::SetItemTooltip(_("Brush disc size. 0 = single object under cursor."));
			ImGui::SameLine();
			ImGui::BeginDisabled(gBrushRadius <= 0.01f);
			ImGui::TextUnformatted(_("Count:"));
			ImGui::SameLine();
			ImGui::SetNextItemWidth(field);
			if(ImGui::InputInt("##brush_count", &gBrushCount, 0, 0))
				gBrushCount = clamp(gBrushCount, 1, 128);
			ImGui::SetItemTooltip(_("Number of objects scattered per click when Radius > 0."));
			ImGui::EndDisabled();
			ImGui::SameLine();
			ImGui::TextUnformatted(_("Spacing:"));
			ImGui::SameLine();
			ImGui::SetNextItemWidth(field);
			if(ImGui::InputFloat("##brush_spacing", &gBrushSpacing, 0.0f, 0.0f, "%.1f m"))
				gBrushSpacing = max(gBrushSpacing, 0.0f);
			ImGui::SameLine();
			UiCheckbox(_("Align to surface##brush_bar"), &gBrushAlignToSurface);
			ImGui::SameLine();
			if(uiToolbarButton(ICON_FA_GEAR "##brush_more", false, _("All brush settings")))
				showToolsWindow = true;
			ImGui::SameLine();
			char exitLabel[64];
			snprintf(exitLabel, sizeof(exitLabel), _("Exit Brush (%s)##exit_brush_bar"), uiKey(SC_CANCEL));
			if(ImGui::Button(exitLabel))
				ExitBrushMode();
		}

		if(gGizmoEnabled && !gBrushMode){
			uiBarDivider();
			bool world = gGizmoSpace == GIZMO_WORLD;
			snprintf(tip, sizeof(tip), world ? _("Gizmo follows the map axes. Click or press %s for the object's own axes.") :
				_("Gizmo follows the object's own axes. Click or press %s for the map axes."), ShortcutLabel(SC_GIZMO_SPACE));
			if(uiSegment(TI(ICON_FA_GLOBE, "World"), world)) gGizmoSpace = GIZMO_WORLD;
			ImGui::SetItemTooltip("%s", tip);
			ImGui::SameLine(0.0f, 1.0f);
			if(uiSegment(TI(ICON_FA_CUBE, "Local"), !world)) gGizmoSpace = GIZMO_LOCAL;
			ImGui::SetItemTooltip("%s", tip);
			if(gGizmoSnap){
				// The step a Shift+drag rounds to (set on the ribbon).
				uiBarDivider();
				ImGui::AlignTextToFramePadding();
				if(gGizmoMode == GIZMO_ROTATE)
					ImGui::TextDisabled(ICON_FA_MAGNET " %g\xC2\xB0", gGizmoSnapAngle);
				else
					ImGui::TextDisabled(ICON_FA_MAGNET " %g m", gGizmoSnapTranslate);
				ImGui::SetItemTooltip("%s", gGizmoMode == GIZMO_ROTATE ? _("Rotate step (hold Shift)") : _("Move step (hold Shift)"));
			}
		}

		uiBarDivider();
		if(isSA()){
			snprintf(tip, sizeof(tip), "%s\n%s", _("Object snap"), _("Line up edges and faces with nearby objects while moving."));
			if(uiToolbarButton(ICON_FA_LOCATION_CROSSHAIRS "##overlay_object_snap", gObjectSnapMode, tip))
				gObjectSnapMode = !gObjectSnapMode;
			ImGui::SameLine(0.0f, 2.0f);
		}
		snprintf(tip, sizeof(tip), "%s\n%s", _("Follow ground"), _("Keep dragged objects on the ground surface."));
		if(uiToolbarButton(ICON_FA_MOUNTAIN "##overlay_follow_ground", gDragFollowGround, tip))
			gDragFollowGround = !gDragFollowGround;

	}
	uiEndOverlayPill();

	// Bottom left: what is selected, and where.
	if(selection.first && !gBrushMode){
		int count = 0;
		ObjectInst *one = nil;
		for(CPtrNode *p = selection.first; p; p = p->next){
			ObjectInst *inst = (ObjectInst*)p->item;
			if(inst && !inst->m_isDeleted){
				one = inst;
				count++;
			}
		}
		if(count > 0 && uiBeginOverlayPill("##overlay_selection", ImVec2(view.Min.x + margin, view.Max.y - margin), ImVec2(0, 1))){
			ImGui::AlignTextToFramePadding();
			if(count == 1){
				ObjectDef *def = GetObjectDef(one->m_objectId);
				ImGui::Text(ICON_FA_CUBE " %s", def ? def->m_name : "?");
				ImGui::SameLine(0.0f, 6.0f);
				ImGui::TextDisabled("%d", PawnModelId(one->m_objectId));
				ImGui::SameLine(0.0f, 10.0f);
				ImGui::TextDisabled("%.2f, %.2f, %.2f", one->m_translation.x, one->m_translation.y, one->m_translation.z);
				ImGui::SetItemTooltip("%s", _("Position"));
			}else{
				char text[96];
				snprintf(text, sizeof(text), _("%d object(s) selected."), count);
				ImGui::Text(ICON_FA_CUBE " %s", text);
			}
			gViewportBottomInset = ImGui::GetWindowHeight() + margin;
		}
		if(count > 0)
			uiEndOverlayPill();
	}

	// Bottom right: the first steps, ticked off as they're done.
	bool checklist = uiGettingStarted(view, margin);

	// Bottom, in the middle, until the camera has been moved once: how to
	// (the checklist says it while it's there).
	if(!gCameraHintDone && !BuildReplayActive()){
		static int lookedFrames;
		if(gCameraLooking && ++lookedFrames > 30){
			gCameraHintDone = true;
			saveSaveSettings();
		}
		// Wrapped to the 3D view's width, so it never covers the panels beside it.
		float hintW = std::min(view.GetWidth() - margin*4.0f, ImGui::GetFontSize()*26.0f);
		// Too narrow a view has none: no pill begun, none to end.
		bool fits = !checklist && hintW > ImGui::GetFontSize()*10.0f;
		if(fits &&
		   uiBeginOverlayPill("##overlay_camera_hint", ImVec2((view.Min.x + view.Max.x)*0.5f, view.Max.y - margin - gViewportBottomInset), ImVec2(0.5f, 1))){
			int look = cameraActiveLookButton();
			const char *button = look == 1 ? _("Left") : look == 2 ? _("Middle") : _("Right");
			if(ImGui::SmallButton(ICON_FA_XMARK "##camera_hint_close")){
				gCameraHintDone = true;
				saveSaveSettings();
			}
			ImGui::SetItemTooltip("%s", _("Hide this hint. Help > How Do I... has it again."));
			ImGui::SameLine();
			ImGui::TextUnformatted(ICON_FA_VIDEO);
			ImGui::SameLine();
			ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + hintW);
			ImGui::Text(_("Camera: hold %s mouse button and drag to look; W A S D fly while held (Shift faster)."), button);
			ImGui::TextDisabled("%s", _("Middle-drag pans, the wheel zooms, F focuses the selection."));
			ImGui::PopTextWrapPos();
		}
		if(fits)
			uiEndOverlayPill();
	}

	// Bottom, in the middle: the build replay's playback.
	if(BuildReplayActive()){
		if(uiBeginOverlayPill("##overlay_replay", ImVec2((view.Min.x + view.Max.x)*0.5f, view.Max.y - margin), ImVec2(0.5f, 1)))
			BuildReplayControls();
		uiEndOverlayPill();
	}

	// Right: which world and interior the view shows.
	if(!isSA())
		return;
	if(uiBeginOverlayPill("##overlay_world", ImVec2(view.Max.x - margin, view.Min.y + margin), ImVec2(1, 0))){
		float field = ImGui::GetFontSize() * 2.8f;
		ImGui::AlignTextToFramePadding();
		ImGui::TextDisabled(ICON_FA_LAYER_GROUP);
		ImGui::SetItemTooltip("%s", _("Virtual world"));
		ImGui::SameLine();
		ImGui::SetNextItemWidth(field);
		if(ImGui::InputInt("##overlay_world_value", &gPlayerViewWorld, 0, 0))
			gPlayerViewWorld = std::max(0, gPlayerViewWorld);
		ImGui::SetItemTooltip("%s", _("Virtual world"));
		ImGui::SameLine(0.0f, ImGui::GetFontSize()*0.6f);
		ImGui::TextDisabled(ICON_FA_MAP_PIN);
		ImGui::SetItemTooltip("%s", _("Interior"));
		ImGui::SameLine();
		ImGui::SetNextItemWidth(field);
		if(ImGui::InputInt("##overlay_interior_value", &currentArea, 0, 0))
			currentArea = clamp(currentArea, 0, MAX_INTERIOR_AREA_CODE);
		ImGui::SetItemTooltip("%s", _("Interior"));
	}
	uiEndOverlayPill();
}

static bool gShowWorkspaceWindow;

// File > Workspace: the server being mapped, and recent ones.
static void
uiWorkspaceMenu(void)
{
	if(!ImGui::BeginMenuEx(L("Workspace"), ICON_FA_FOLDER_OPEN))
		return;
	const char *current = GetWorkspaceDir();
	ImGui::TextDisabled("%s", current[0] ? current : _("No workspace"));
	const std::vector<std::string> &recent = GetRecentWorkspaces();
	if(!recent.empty())
		ImGui::Separator();
	for(size_t i = 0; i < recent.size(); i++){
		ImGui::PushID((int)i);
		if(ImGui::MenuItem(pathFilename(recent[i].c_str()), nil, recent[i] == current))
			SetWorkspaceDir(recent[i].c_str());
		ImGui::SetItemTooltip("%s", recent[i].c_str());
		ImGui::PopID();
	}
	ImGui::Separator();
	if(ImGui::MenuItem(_("Workspace Settings...")))
		gShowWorkspaceWindow = true;
	ImGui::EndMenu();
}

static void
uiWorkspaceWindow(void)
{
	if(!gShowWorkspaceWindow)
		return;
	ImGui::SetNextWindowSize(ImVec2(ImGui::GetFontSize() * 34.0f, 0.0f), ImGuiCond_FirstUseEver);
	if(ImGui::Begin(LI(ICON_FA_GLOBE, "Workspace"), &gShowWorkspaceWindow)){
		uiFitItemsToPanel();
		uiWorkspaceSettings();
	}
	ImGui::End();
}

static void uiMaterialTexturePopup(void);
static void uiViewportObjectMenu(void);

// History: every step Undo can take, oldest first. Click one to go back
// (or forward) to it, like a creative suite's History panel.
static const char*
uiUndoStepName(int type)
{
	switch(type){
	case UNDO_MOVE: return _("Move");
	case UNDO_ROTATE: return _("Rotate");
	case UNDO_DELETE: return _("Delete");
	case UNDO_PASTE: return _("Paste");
	case UNDO_RESTORE: return _("Restore");
	case UNDO_TRANSFORM_BATCH: return _("Transform");
	case UNDO_MATERIAL: return _("Materials");
	case UNDO_PROPERTIES: return _("Edit");
	case UNDO_WORLD_CONVERSION: return _("Convert to map object");
	case UNDO_VEHICLE: return _("Vehicle");
	case UNDO_MODEL_ID: return _("Model ID");
	case UNDO_NODES: return _("Nodes");
	case UNDO_RADAR_ART: return _("Radar art from objects");
	case UNDO_LAYOUT_PATHS: return _("Paths & curves");
	case UNDO_INTERIOR: return _("Interior");
	case UNDO_AREA_REMOVALS: return _("Delete");
	case UNDO_MAP_SETTINGS: return _("Map Settings");
	}
	return "?";
}

static void
uiHistoryWindow(void)
{
	uiNextPanelSizeConstraints();
	if(!ImGui::Begin(LI(ICON_FA_CLOCK_ROTATE_LEFT, "History"), &showHistoryWindow)){
		ImGui::End();
		return;
	}
	uiFitItemsToPanel();
	std::vector<UndoHistoryStep> steps;
	int done = GetUndoHistory(steps);
	// Undo and Redo as an even pair, then the steps.
	float half = floorf((ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) * 0.5f);
	ImGui::BeginDisabled(done == 0);
	char label[96];
	snprintf(label, sizeof(label), "%s %s##history_undo", ICON_FA_ROTATE_LEFT, _("Undo"));
	if(ImGui::Button(label, ImVec2(half, 0))) uiUndo();
	ImGui::SetItemTooltip("%s", ShortcutLabel(SC_UNDO));
	ImGui::EndDisabled();
	ImGui::SameLine();
	ImGui::BeginDisabled(done >= (int)steps.size());
	snprintf(label, sizeof(label), "%s %s##history_redo", ICON_FA_ROTATE_RIGHT, _("Redo"));
	if(ImGui::Button(label, ImVec2(half, 0))) uiRedo();
	ImGui::SetItemTooltip("%s", ShortcutLabel(SC_REDO));
	ImGui::EndDisabled();
	ImGui::Spacing();
	ImGui::BeginChild("##history_steps", UiFillRest(UiListMinHeight()));
	static int lastDone = -1;
	for(int i = 0; i <= (int)steps.size(); i++){
		// Row 0 is the map as it was before the first step.
		char label[128];
		if(i == 0)
			snprintf(label, sizeof(label), "%s##step0", _("Original"));
		else if(steps[i-1].objects > 1)
			snprintf(label, sizeof(label), "%s (%d)##step%d", uiUndoStepName(steps[i-1].type), steps[i-1].objects, i);
		else
			snprintf(label, sizeof(label), "%s##step%d", uiUndoStepName(steps[i-1].type), i);
		bool undone = i > done;
		if(undone) ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
		if(ImGui::Selectable(label, i == done) && i != done){
			finishTransformPanelEdit();
			GoToUndoStep(i);
		}
		if(undone) ImGui::PopStyleColor();
		if(i == done && lastDone != done)
			ImGui::SetScrollHereY(0.5f);
	}
	lastDone = done;
	ImGui::EndChild();
	ImGui::End();
}

// The menus open from the ribbon, one at a time: gRibbonMenu is the one
// being drawn (0 File, 1 Edit, 2 Windows, 3 Help), its items straight in
// the ribbon's popup.
static int gRibbonMenu = -1, gRibbonMenuCounter;

static bool
uiTopMenu(const char *label)
{
	int index = gRibbonMenuCounter++;
	if(gRibbonMenu < 0)
		return ImGui::BeginMenu(label);
	return index == gRibbonMenu;
}

static void
uiEndTopMenu(void)
{
	if(gRibbonMenu < 0)
		ImGui::EndMenu();
}

// A menu's row: its icon in the menu's icon column, so every label lines up
// whether or not its row has one.
static bool
uiMenuItem(const char *icon, const char *label, const char *shortcut = nil, bool selected = false, bool enabled = true)
{
	return ImGui::MenuItemEx(label, icon ? icon : "", shortcut, selected, enabled);
}

// The menus' items.
static void
uiMainMenuItems(void)
{
	gRibbonMenuCounter = 0;
	{
		// File: the map and its files. Playing it is in Game.
		if(uiTopMenu(L("File"))){
			bool code = InPawnIdeMode();
			if(uiMenuItem(ICON_FA_FILE, code ? L("New Script") : L("New Map"), ShortcutLabel(SC_NEW_MAP), false, isSA()))
				requestMapAction(MAP_ACTION_NEW);
			if(uiMenuItem(ICON_FA_FOLDER_OPEN, code ? L("Open Script...") : L("Open Map..."), ShortcutLabel(SC_OPEN_MAP), false, isSA()))
				requestMapAction(MAP_ACTION_OPEN);
			if(!code) ImGui::SetItemTooltip(_("Open a .pwn map. The current scene is replaced by its objects,\nremoved buildings and materials."));
			if(ImGui::BeginMenuEx(L("Open Recent"), ICON_FA_CLOCK_ROTATE_LEFT, isSA() && !code && gNumRecentMaps > 0)){
				for(int i = 0; i < gNumRecentMaps; i++){
					ImGui::PushID(i);
					if(ImGui::MenuItem(pathFilename(gRecentMaps[i]))){
						char path[1024];
						strncpy(path, gRecentMaps[i], sizeof(path));
						requestMapAction(MAP_ACTION_OPEN, path);
					}
					ImGui::SetItemTooltip("%s", gRecentMaps[i]);
					ImGui::PopID();
				}
				ImGui::Separator();
				if(ImGui::MenuItem(L("Reopen Last Map on Startup"), nil, gReopenLastMap)){
					gReopenLastMap = !gReopenLastMap;
					saveSaveSettings();
				}
				if(ImGui::MenuItem(L("Clear List"))){
					gNumRecentMaps = 0;
					saveSaveSettings();
				}
				ImGui::EndMenu();
			}
			if(ImGui::BeginMenuEx(L("Recover Autosave"), ICON_FA_CLOCK, isSA() && !code)){
				std::vector<std::string> autosaves;
				listAutosaves(autosaves);
				for(size_t i = 0; i < autosaves.size(); i++){
					ImGui::PushID((int)i);
					if(ImGui::MenuItem(pathFilename(autosaves[i].c_str())))
						requestMapAction(MAP_ACTION_OPEN, autosaves[i].c_str());
					ImGui::PopID();
				}
				if(autosaves.empty())
					ImGui::TextDisabled(_("No autosaves yet"));
				ImGui::EndMenu();
			}
			ImGui::SetItemTooltip(_("Opens an autosaved copy. Use Save As to keep it as your map."));
			ImGui::Separator();
			if(uiMenuItem(ICON_FA_FLOPPY_DISK, L("Save"), ShortcutLabel(SC_SAVE_MAP), false, isSA()))
				if(code) PawnEditorRequest(PAWN_EDITOR_SAVE); else savePawnMap();
			if(isSA() && !code && gPawnSavePath[0]){
				ImGui::SetItemTooltip(gPawnSaveFormat == PAWN_CODE_STREAMER ? _("%s\nStreamer code, %s text") :
					_("%s\nNative code, %s text"), gPawnSavePath, PawnTextEncodingName(GetPawnTextEncoding()));
			}
			if(uiMenuItem(nil, L("Save As..."), ShortcutLabel(SC_SAVE_MAP_AS), false, isSA()))
				if(code) PawnEditorRequest(PAWN_EDITOR_SAVE_AS); else gOpenSavePawnAs = true;
			ImGui::Separator();
			if(ImGui::BeginMenuEx(L("Import"), ICON_FA_FILE_IMPORT)){
				if(uiMenuItem(ICON_FA_FILE_IMPORT, L("Merge Pawn File..."), nil, false, isSA()))
					gOpenImportPawn = true;
				ImGui::SetItemTooltip(_("Adds the objects from another .pwn/.inc file, a Texture Studio .db,\nan MTA:SA .map or an IPL file to this map."));
				if(uiMenuItem(ICON_FA_CUBE, L("Prefab..."), ShortcutLabel(SC_IMPORT_PREFAB)))
					gOpenImportPrefab = true;
				ImGui::SetItemTooltip(_("Places the objects of a prefab file (.haumea) in this map."));
				if(uiMenuItem(ICON_FA_PLUS, L("Custom Model..."), nil, false, isSA()))
					OpenAddCustomModelDialog(nil);
				ImGui::SetItemTooltip(_("Puts your DFF and TXD in the server's models folder; maps that use it register it\nin their own code. Players on the SA-MP 0.3.DL client download it. The game folder isn't touched."));
				ImGui::EndMenu();
			}
			if(ImGui::BeginMenuEx(L("Export"), ICON_FA_FILE_EXPORT)){
				bool haveSelection = selection.first != nil;
				if(uiMenuItem(ICON_FA_CODE, L("Selection as Pawn..."), nil, false, isSA() && haveSelection))
					gOpenExportPawn = true;
				ImGui::SetItemTooltip("%s", haveSelection ? _("Writes the selection to a separate Pawn file, e.g. to paste into\nanother script. Save writes the whole map.") :
					_("Selection as Pawn needs a selection."));
				if(uiMenuItem(ICON_FA_CUBE, L("Selection as Prefab..."), ShortcutLabel(SC_EXPORT_PREFAB), false, haveSelection))
					gOpenExportPrefab = true;
				ImGui::SetItemTooltip("%s", haveSelection ? _("Saves the selection as a prefab file (.haumea) to place again or share.") :
					_("Selection as Prefab needs a selection."));
				if(uiMenuItem(ICON_FA_FILE_EXPORT, L("Map as Texture Studio .db..."), nil, false, isSA()))
					gOpenExportTStudio = true;
				ImGui::SetItemTooltip(_("Writes the whole map as a Texture Studio map (.db), to open with its /loadmap."));
				ImGui::EndMenu();
			}
			ImGui::Separator();
			if(uiMenuItem(ICON_FA_GLOBE, L("Switch Workspace...")))
				ShowStartScreen();
			ImGui::SetItemTooltip(_("The start screen: workspaces, their maps and the game folder."));
			uiWorkspaceMenu();
			if(uiMenuItem(ICON_FA_ROTATE, L("Reload Game Files..."))){
				finishTransformPanelEdit();
				if(!gConfirmReloadGame && !mapHasUnsavedChanges() &&
				   !TextDrawFileHasUnsavedChanges() && !SAPaths::HasDirtyAreas())
					restartHaumeaFromUi();
				else
					gOpenReloadGame = true;
			}
			ImGui::SetItemTooltip(_("Restarts Haumea and reloads the game files from disk."));
			ImGui::Separator();
			if(uiMenuItem(ICON_FA_RIGHT_FROM_BRACKET, L("Exit"), "Alt+F4")) requestMapAction(MAP_ACTION_QUIT);
			uiEndTopMenu();
		}
		// Edit: the selection, and what changes it.
		if(uiTopMenu(L("Edit"))){
			if(InPawnIdeMode()){
				if(uiMenuItem(ICON_FA_ROTATE_LEFT, L("Undo"), "Ctrl+Z")) PawnEditorRequest(PAWN_EDITOR_UNDO);
				if(uiMenuItem(ICON_FA_ROTATE_RIGHT, L("Redo"), "Ctrl+Y")) PawnEditorRequest(PAWN_EDITOR_REDO);
				ImGui::Separator();
				if(uiMenuItem(ICON_FA_SCISSORS, L("Cut"), "Ctrl+X")) PawnEditorRequest(PAWN_EDITOR_CUT);
				if(uiMenuItem(ICON_FA_COPY, L("Copy"), "Ctrl+C")) PawnEditorRequest(PAWN_EDITOR_COPY);
				if(uiMenuItem(ICON_FA_PASTE, L("Paste"), "Ctrl+V")) PawnEditorRequest(PAWN_EDITOR_PASTE);
				ImGui::Separator();
				if(uiMenuItem(nil, L("Select All"), "Ctrl+A")) PawnEditorRequest(PAWN_EDITOR_SELECT_ALL);
			}else if(InClientScreensMode()){
				auto item = [](const char *icon, const char *label, int shortcut, int command){
					if(uiMenuItem(icon, label, shortcut >= 0 ? ShortcutLabel(shortcut) : nil, false, ClientScreensCan(command)))
						ClientScreensDo(command);
				};
				item(ICON_FA_ROTATE_LEFT, L("Undo"), SC_UNDO, CLIENT_SCREENS_UNDO);
				item(ICON_FA_ROTATE_RIGHT, L("Redo"), SC_REDO, CLIENT_SCREENS_REDO);
				ImGui::Separator();
				item(ICON_FA_COPY, L("Copy Pawn"), -1, CLIENT_SCREENS_COPY_PAWN);
				item(ICON_FA_CLONE, L("Duplicate"), SC_DUPLICATE, CLIENT_SCREENS_DUPLICATE);
				item(ICON_FA_TRASH, L("Delete"), SC_DELETE, CLIENT_SCREENS_REMOVE);
			}else{
				bool hasSelection = selection.first != nil;
				if(uiMenuItem(ICON_FA_ROTATE_LEFT, L("Undo"), ShortcutLabel(SC_UNDO))) uiUndo();
				if(uiMenuItem(ICON_FA_ROTATE_RIGHT, L("Redo"), ShortcutLabel(SC_REDO))) uiRedo();
				if(uiMenuItem(ICON_FA_CLOCK_ROTATE_LEFT, L("History"), nil, showHistoryWindow)) showHistoryWindow ^= 1;
				ImGui::Separator();
				if(uiMenuItem(ICON_FA_SCISSORS, L("Cut"), ShortcutLabel(SC_CUT), false, hasSelection)) uiRunShortcut(SC_CUT);
				if(uiMenuItem(ICON_FA_COPY, L("Copy"), ShortcutLabel(SC_COPY), false, hasSelection)) uiRunShortcut(SC_COPY);
				if(uiMenuItem(ICON_FA_PASTE, L("Paste"), ShortcutLabel(SC_PASTE))) uiRunShortcut(SC_PASTE);
				if(uiMenuItem(nil, L("Paste in Place"), ShortcutLabel(SC_PASTE_IN_PLACE))) uiRunShortcut(SC_PASTE_IN_PLACE);
				if(uiMenuItem(ICON_FA_CLONE, L("Duplicate"), ShortcutLabel(SC_DUPLICATE), false, hasSelection)) uiRunShortcut(SC_DUPLICATE);
				if(uiMenuItem(ICON_FA_TRASH, L("Delete"), ShortcutLabel(SC_DELETE), false, hasSelection)) uiRunShortcut(SC_DELETE);
				ImGui::Separator();
				if(uiMenuItem(ICON_FA_LAYER_GROUP, L("Group Selection..."), ShortcutLabel(SC_GROUP_SELECTION), false, hasSelection)) uiRunShortcut(SC_GROUP_SELECTION);
				ImGui::SetItemTooltip(_("Puts the selection in a named group, shown together in Map Objects."));
				if(uiMenuItem(ICON_FA_ARROW_DOWN, L("Drop to Ground"), ShortcutLabel(SC_SNAP_TO_GROUND), false, hasSelection)) uiRunShortcut(SC_SNAP_TO_GROUND);
				if(uiMenuItem(nil, L("Drop and Align to Ground"), ShortcutLabel(SC_ALIGN_TO_GROUND), false, hasSelection)) uiRunShortcut(SC_ALIGN_TO_GROUND);
				ImGui::Separator();
				if(uiMenuItem(ICON_FA_STAR, L("Save Selection..."), nil, false, hasSelection)) gOpenSaveSelection = true;
				ImGui::SetItemTooltip(_("Keep the selected objects under a name, to select them again later."));
				if(ImGui::BeginMenuEx(L("Saved Selections"), ICON_FA_STAR, !gSavedSelections.empty())){
					std::unordered_set<ObjectInst*> live = uiLiveInstances();
					for(size_t i = 0; i < gSavedSelections.size(); i++){
						ImGui::PushID((int)i);
						char count[16];
						snprintf(count, sizeof(count), "%d", uiSavedSelectionCount(gSavedSelections[i], live));
						if(ImGui::MenuItem(gSavedSelections[i].name.c_str(), count))
							uiSelectSavedSelection(gSavedSelections[i], ImGui::GetIO().KeyCtrl);
						ImGui::PopID();
					}
					ImGui::Separator();
					if(uiMenuItem(nil, L("Manage..."), nil, showSavedSelectionsWindow)) showSavedSelectionsWindow ^= 1;
					ImGui::EndMenu();
				}
				ImGui::SetItemTooltip(_("Ctrl+click a name to add it to the selection."));
			}
			uiEndTopMenu();
		}
		// View: what the 3D view shows and where the camera is.
		if(!InPawnIdeMode() && !InClientScreensMode() && uiTopMenu(L("View"))){
			bool hasSelection = selection.first != nil;
			if(uiMenuItem(ICON_FA_CROSSHAIRS, L("Focus on Selection"), ShortcutLabel(SC_FOCUS_SELECTION), false, hasSelection)) uiRunShortcut(SC_FOCUS_SELECTION);
			if(uiMenuItem(ICON_FA_LOCATION_CROSSHAIRS, L("Go to Coordinates..."), ShortcutLabel(SC_GO_TO_COORDINATES))) uiRunShortcut(SC_GO_TO_COORDINATES);
			ImGui::SetItemTooltip(_("Moves the camera to look at a point: paste x, y, z or a SetPlayerPos line."));
			if(uiMenuItem(ICON_FA_COPY, L("Copy Camera Position"), ShortcutLabel(SC_COPY_CAMERA_POSITION))) uiRunShortcut(SC_COPY_CAMERA_POSITION);
			ImGui::SetItemTooltip(_("Copies where the camera is as \"x, y, z\", ready for SetPlayerPos."));
			ImGui::Separator();
			if(uiMenuItem(ICON_FA_EYE_SLASH, L("Hide Selection"), ShortcutLabel(SC_HIDE_SELECTION), false, hasSelection)) uiRunShortcut(SC_HIDE_SELECTION);
			ImGui::SetItemTooltip(_("Hiding is only for editing: hidden objects stay in the map and are saved as usual."));
			if(uiMenuItem(nil, L("Isolate Selection"), ShortcutLabel(SC_ISOLATE_SELECTION), false, hasSelection)) uiRunShortcut(SC_ISOLATE_SELECTION);
			if(uiMenuItem(ICON_FA_EYE, L("Show All"), ShortcutLabel(SC_SHOW_ALL), false, CountHiddenInstances() > 0)) uiRunShortcut(SC_SHOW_ALL);
			ImGui::Separator();
			if(uiMenuItem(ICON_FA_USER, L("Player View"), ShortcutLabel(SC_PLAYER_VIEW), gPlayerView)) uiRunShortcut(SC_PLAYER_VIEW);
			ImGui::SetItemTooltip(_("What a player at the camera would see: draw distances, interiors and the virtual world as in game."));
			if(uiMenuItem(ICON_FA_VECTOR_SQUARE, L("Outline Map Objects"), ShortcutLabel(SC_OUTLINE_OBJECTS), gOutlineMapObjects)) uiRunShortcut(SC_OUTLINE_OBJECTS);
			if(isSA() && uiMenuItem(ICON_FA_MAP_PIN, L("Show Radar"), nil, RadarEnabled())){
				RadarSetEnabled(!RadarEnabled());
				saveSaveSettings();
			}
			if(isSA()) ImGui::SetItemTooltip(_("The game's radar in the corner of the 3D view, with the map's gang zones.\nClick it for the full map."));
			if(uiMenuItem(ICON_FA_GAMEPAD, L("Show Pressed Keys"), nil, KeycastEnabled())){
				KeycastSetEnabled(!KeycastEnabled());
				saveSaveSettings();
			}
			ImGui::SetItemTooltip(_("Shows the keys and mouse buttons you press over the 3D view, for tutorials and recordings."));
			ImGui::Separator();
			if(uiMenuItem(ICON_FA_CLOUD_SUN, L("Time & Weather"), ShortcutLabel(SC_WINDOW_TIME_WEATHER), showTimeWeatherWindow)) showTimeWeatherWindow ^= 1;
			if(uiMenuItem(ICON_FA_SLIDERS, L("View Options"), ShortcutLabel(SC_WINDOW_VIEW), showViewWindow)) showViewWindow ^= 1;
			ImGui::SetItemTooltip(_("The View panel: draw distance, what is drawn, particles, collision and more."));
			if(uiMenuItem(ICON_FA_VIDEO, L("Camera Settings"), ShortcutLabel(SC_WINDOW_CAMERA), showEditorWindow)) showEditorWindow ^= 1;
			ImGui::Separator();
			bool hasElements = false;
			for(CPtrNode *p = instances.first; p && !hasElements; p = p->next){
				ObjectInst *inst = (ObjectInst*)p->item;
				hasElements = !inst->m_isDeleted && IsUserMapObject(inst);
			}
			if(uiMenuItem(ICON_FA_PLAY, L("Build Replay"), nil, BuildReplayActive(), hasElements || BuildReplayActive())){
				if(BuildReplayActive())
					BuildReplayStop();
				else
					BuildReplayStart();
			}
			ImGui::SetItemTooltip(_("Plays the map being built, element by element in the order they were added, while the camera circles it."));
			uiEndTopMenu();
		}
		// Game: the map in the game, and the game's own tools.
		if(isSA() && !InPawnIdeMode() && uiTopMenu(L("Game"))){
			if(uiMenuItem(ICON_FA_PLAY, L("Test in Game"), ShortcutLabel(SC_TEST_IN_GAME))){
				uiMapCheckBefore("testing");
				TestServerRunMap(gPawnSaveFormat);
				showTestServerWindow = true;
			}
			ImGui::SetItemTooltip(_("Runs the map as it is now on a private open.mp test server.\nYour map file and your own server are not touched."));
			if(uiMenuItem(ICON_FA_GAMEPAD, L("Launch Game")))
				TestServerLaunchGame();
			ImGui::SetItemTooltip(_("Starts the game (open.mp's launcher, or SA-MP) and joins the test server.\n"
				"Which one: Preferences > Test server."));
			if(uiMenuItem(ICON_FA_WRENCH, L("Test Server"), nil, showTestServerWindow)) showTestServerWindow ^= 1;
			ImGui::Separator();
			if(uiMenuItem(ICON_FA_USERS, L("Multiplayer..."), nil, showMultiplayerWindow)) showMultiplayerWindow ^= 1;
			ImGui::SetItemTooltip(_("Edit this map together with others: host it, or join someone's."));
			ImGui::Separator();
			if(uiMenuItem(ICON_FA_GLOBE, L("Full Map"), nil, RadarMapOpen())){
				if(RadarMapOpen()) RadarCloseMap();
				else RadarOpenMap(0);
			}
			ImGui::SetItemTooltip("%s", _("The game's map, to draw gang zones and put map icons on it."));
			if(uiMenuItem(ICON_FA_SLIDERS, L("Map Settings"), nil, showMapSettingsWindow)) showMapSettingsWindow ^= 1;
			ImGui::SetItemTooltip("%s", _("What the map sets for the whole server: gravity, name tags, player markers, world bounds."));
			if(uiMenuItem(ICON_FA_MAP_PIN, L("Interiors"), nil, showInteriorsWindow)) showInteriorsWindow ^= 1;
			if(uiMenuItem(ICON_FA_VIDEO, L("Camera Path"), nil, showCameraPathWindow)) showCameraPathWindow ^= 1;
			ImGui::SetItemTooltip("%s", _("Camera shots for a cutscene or login screen, as InterpolateCameraPos code."));
			if(uiMenuItem(ICON_FA_LIST, L("Client Screens"), nil, InClientScreensMode())) SetEditorWorkspaceMode(InClientScreensMode() ? 0 : 3);
			ImGui::SetItemTooltip("%s", _("Dialogs, menus, game text and chat messages: designed as the player sees them, saved as Pawn."));
			if(uiMenuItem(ICON_FA_LOCATION_DOT, L("Nodes (open.mp only)"), ShortcutLabel(SC_WINDOW_NODES), showNodesWindow)) showNodesWindow ^= 1;
			if(uiMenuItem(ICON_FA_LINK, L("Attachment Workspace"), nil, IsAttachmentWorkspaceActive())){
				if(IsAttachmentWorkspaceActive())
					CloseAttachmentWorkspace();
				else{
					ObjectInst *target = selection.first ? (ObjectInst*)selection.first->item : nil;
					if(target && !target->m_isVehicle && !IsPlayerAttachmentTarget(target))
						target = GetAttachParent(target);
					OpenAttachmentWorkspace(target, false);
				}
			}
			ImGui::SetItemTooltip(_("Attach objects to a player, a vehicle or another object and see them move together."));
			uiEndTopMenu();
		}
		// Windows: every panel, in one list.
		if(uiTopMenu(L("Windows"))){
			if(uiMenuItem(ICON_FA_MAGNIFYING_GLASS, L("Asset Browser"), ShortcutLabel(SC_WINDOW_BROWSER), showBrowserWindow)) showBrowserWindow ^= 1;
			if(uiMenuItem(ICON_FA_CIRCLE_INFO, L("Object Info"), ShortcutLabel(SC_WINDOW_OBJECT_INFO), showInstanceWindow)) showInstanceWindow ^= 1;
			if(uiMenuItem(ICON_FA_LAYER_GROUP, L("Map Objects"), ShortcutLabel(SC_WINDOW_MAP_OBJECTS), showMapObjectsWindow)) showMapObjectsWindow ^= 1;
			if(uiMenuItem(ICON_FA_PAINTBRUSH, L("Texture Browser"), ShortcutLabel(SC_WINDOW_TEXTURES), showTextureBrowserWindow)) showTextureBrowserWindow ^= 1;
			if(uiMenuItem(ICON_FA_WRENCH, L("Tools"), ShortcutLabel(SC_WINDOW_TOOLS), showToolsWindow)) showToolsWindow ^= 1;
			ImGui::Separator();
			if(uiMenuItem(ICON_FA_LIST_CHECK, L("Map Check"), ShortcutLabel(SC_WINDOW_MAP_CHECK), showMapCheckWindow)) showMapCheckWindow ^= 1;
			if(uiMenuItem(ICON_FA_CODE_COMPARE, L("Changes"), ShortcutLabel(SC_WINDOW_CHANGES), showDiffWindow)) showDiffWindow ^= 1;
			if(uiMenuItem(ICON_FA_LIST, L("Log"), ShortcutLabel(SC_WINDOW_LOG), showLogWindow)) showLogWindow ^= 1;
			ImGui::Separator();
			if(uiMenuItem(ICON_FA_BOLT, L("Namaka (AI Assistant)"), nil, showNamakaWindow)) showNamakaWindow ^= 1;
			ImGui::SetItemTooltip(_("Namaka lets an AI assistant (Claude, Codex…) work in Haumea: install it and connect one."));
			if(uiMenuItem(ICON_FA_TERMINAL, L("Terminal"), ShortcutLabel(SC_WINDOW_TERMINAL), showTerminalWindow)) showTerminalWindow ^= 1;
			ImGui::SetItemTooltip(_("Your own shell, inside Haumea: run any AI assistant, a server or anything else."));
			ImGui::Separator();
			if(ImGui::BeginMenuEx(L("Panel Layout"), ICON_FA_TABLE_COLUMNS)){
				if(uiMenuItem(nil, L("Reset Panel Layout")))
					uiResetPanelLayout();
				ImGui::SetItemTooltip(_("Restores the panels to one column on the right: the browser above Object Info."));
				if(uiMenuItem(ICON_FA_MAGNET, L("Snap Panels"), nil, gPanelSnap)){
					gPanelSnap = !gPanelSnap;
					saveSaveSettings();
				}
				ImGui::SetItemTooltip(_("Dragged panels stick to the screen edges and to each other.\nHold Alt while dragging to place a panel freely."));
#if defined(_WIN32) && defined(RW_D3D9)
				if(uiMenuItem(nil, L("Bring Panels Back to Main Window")))
					BringEditorPanelsHome();
				ImGui::SetItemTooltip(_("Drag a panel by its title bar onto another screen.\nUse this command to recover panels after disconnecting a monitor."));
#endif
				ImGui::EndMenu();
			}
			if(uiMenuItem(ICON_FA_GEAR, L("Preferences..."), ShortcutLabel(SC_WINDOW_PREFERENCES), showPreferencesWindow)) showPreferencesWindow ^= 1;
			uiEndTopMenu();
		}
		if(uiTopMenu(L("Help"))){
			if(uiMenuItem(ICON_FA_MAGNIFYING_GLASS, L("Search Commands and Help"), ShortcutLabel(SC_COMMAND_SEARCH)))
				gOpenCommandSearch = true;
			if(uiMenuItem(ICON_FA_LIST_CHECK, L("Getting Started"))){
				gShowStartGuide = true;
				gGettingStarted = 0;
				gGettingStartedRead = true;
				saveSaveSettings();
			}
			ImGui::SetItemTooltip("%s", _("Shows the first steps again, in the corner of the 3D view."));
			if(uiMenuItem(ICON_FA_CIRCLE_QUESTION, L("How Do I..."), nil, showHelpWindow)) showHelpWindow ^= 1;
			ImGui::SetItemTooltip("%s", _("Answers to common questions, each with the place in Haumea that does it."));
			if(uiMenuItem(ICON_FA_LIST, L("Keyboard Shortcuts"), ShortcutLabel(SC_WINDOW_SHORTCUTS), showShortcutsWindow)) showShortcutsWindow ^= 1;
			ImGui::Separator();
			UpdaterHelpMenuItems();
			uiEndTopMenu();
		}

	}
}

// The menus' popups and windows; the menus themselves are on the ribbon.
static void
uiMainmenu(void)
{
	uiExportPrefabPopup();
	uiImportPrefabPopup();
	uiSavePawnAsPopup();
	// Object Info's "Browse textures", whichever panels are open.
	uiMaterialTexturePopup();
	uiViewportObjectMenu();
	uiExportPawnPopup();
	uiImportPawnPopup();
	uiExportTStudioPopup();
	uiOpenReportWindow();
	uiSaveSelectionPopup();
	uiSharePrefabPopup();
	uiCustomImportPopup();
	uiReloadGamePopup();
}

// The options bar under the menus: the settings of the tool in use (map)
// or the TextDraw tools. The Code editor has its own.
static void uiWorkspaceNavigation(void);

// A stack row with a checkbox: a switch with its name.
static bool
uiRibbonCheckRow(const char *id, const char *label, bool on, const char *tip, ImVec2 at, float w, float h)
{
	float u = uiRibbonUnit();
	ImGui::SetCursorScreenPos(at);
	bool pressed = ImGui::InvisibleButton(id, ImVec2(w, h));
	bool hovered = ImGui::IsItemHovered(), held = ImGui::IsItemActive();
	if(tip && tip[0])
		ImGui::SetItemTooltip("%s", tip);
	ImDrawList *dl = ImGui::GetWindowDrawList();
	if(ImU32 bg = uiRibbonStateFill(false, hovered, held))
		dl->AddRectFilled(at, ImVec2(at.x + w, at.y + h), bg, 5.0f*u);
	float box = floorf(13.0f*u);
	ImVec2 b0(at.x + 6.0f*u, at.y + floorf((h - box)*0.5f)), b1(b0.x + box, b0.y + box);
	if(on){
		dl->AddRectFilled(b0, b1, ImGui::GetColorU32(ImGuiCol_Text, 0.92f), 3.0f*u);
		float t = std::max(1.5f, 1.8f*u);
		ImU32 ink = ImGui::GetColorU32(ImGuiCol_WindowBg);
		dl->AddLine(ImVec2(b0.x + box*0.22f, b0.y + box*0.52f), ImVec2(b0.x + box*0.42f, b0.y + box*0.72f), ink, t);
		dl->AddLine(ImVec2(b0.x + box*0.42f, b0.y + box*0.72f), ImVec2(b0.x + box*0.78f, b0.y + box*0.30f), ink, t);
	}else
		dl->AddRect(b0, b1, ImGui::GetColorU32(ImGuiCol_Text, hovered ? 0.8f : 0.5f), 3.0f*u, 0, 1.2f*u);
	ImFont *font = ImGui::GetFont();
	float size = 11.5f*u;
	ImVec2 ls = font->CalcTextSizeA(size, FLT_MAX, 0.0f, label);
	dl->AddText(font, size, ImVec2(floorf(b1.x + 7.0f*u), floorf(at.y + (h - ls.y)*0.5f)),
		ImGui::GetColorU32(ImGuiCol_Text, 0.88f), label);
	return pressed;
}

// The TextDraw editor's commands, in its working order: the file, what to
// add, the board it goes on, arranging it, and how the canvas shows.
static void
uiTextDrawsRibbon(void)
{
	char tip[160];
	float u = uiRibbonUnit();

	// File.
	if(uiRibbonTile("td_new", LU_FILE_PLUS, _("New"), _("New textdraw file")))
		TextDrawsFileCommand(0);
	uiRibbonGap();
	{
		RibbonStack s = uiBeginRibbonStack();
		s.h = floorf((uiRibbonInner() - 12.0f*u) / 4.0f);
		if(uiRibbonRow("td_open", LU_FOLDER_OPEN, _("Open..."), _("Open a textdraw file"), s.row(0), s.w, s.h))
			TextDrawsFileCommand(1);
		snprintf(tip, sizeof(tip), "%s (%s)", _("Save"), ShortcutLabel(SC_SAVE_MAP));
		if(uiRibbonRow("td_save", LU_SAVE, _("Save"), tip, s.row(1), s.w, s.h))
			TextDrawsFileCommand(2);
		if(uiRibbonRow("td_save_as", LU_SAVE, _("Save As..."), nil, s.row(2), s.w, s.h))
			TextDrawsFileCommand(3);
		if(uiRibbonRow("td_file_options", LU_SETTINGS, _("File options"), _("File options"), s.row(3), s.w, s.h)){
			ImGui::SetNextWindowPos(ImVec2(s.row(3).x, s.row(3).y + s.h + 2.0f));
			ImGui::OpenPopup("##td_file_options");
		}
		if(ImGui::BeginPopup("##td_file_options")){
			TextDrawsFileOptionsItems();
			ImGui::EndPopup();
		}
		uiEndRibbonStack(s);
	}
	// Narrowest: undo and redo leave (Ctrl+Z, the Edit menu).
	if(gRibbonDensity < 5){
		uiRibbonGap();
		RibbonStack s = uiBeginRibbonStack();
		s.w = floorf(80.0f*u);
		snprintf(tip, sizeof(tip), "%s (%s)", _("Undo"), ShortcutLabel(SC_UNDO));
		if(uiRibbonRow("td_undo", LU_UNDO_2, _("Undo"), tip, s.row(0), s.w, s.h))
			TextDrawsFileCommand(4);
		snprintf(tip, sizeof(tip), "%s (%s)", _("Redo"), ShortcutLabel(SC_REDO));
		if(uiRibbonRow("td_redo", LU_REDO_2, _("Redo"), tip, s.row(1), s.w, s.h))
			TextDrawsFileCommand(5);
		uiEndRibbonStack(s);
	}

	// Insert.
	uiRibbonSeparator();
	static const char *names[] = { N_("Text"), N_("Box"), N_("Sprite"), N_("Model"), N_("Image") };
	static const char *icons[] = { LU_TYPE, LU_SQUARE, LU_SQUARE_DASHED, LU_BOX, LU_IMAGE };
	for(int i = 0; i < 5; i++){
		char id[16];
		snprintf(id, sizeof(id), "add_%d", i);
		if(i) uiRibbonGap();
		if(uiRibbonTile(id, icons[i], _(names[i]), i == 4 ?
		   _("A picture to build on: a mock-up or a screenshot (PNG, BMP or TGA).\n"
		     "It is a layer like the others, only the editor shows it; the eyedropper picks its colours.") : nil))
			TextDrawsAdd(i);
	}
	uiRibbonGap();
	ImVec2 at = ImGui::GetCursorScreenPos();
	if(uiRibbonTile("add_shape", LU_SHAPES, _("Shape"),
	   _("Boxes, circles, outlines, triangles, arrows, gradients, bars and rings, made\n"
	     "of sprite textdraws and added as a group. Select it later to change it."))){
		ImGui::SetNextWindowPos(ImVec2(at.x, at.y + uiRibbonInner() + 2.0f));
		ImGui::OpenPopup("##shape");
	}
	if(ImGui::BeginPopup("##shape")){
		TextDrawsShapeMenu();
		ImGui::EndPopup();
	}

	// The board the new ones go on.
	uiRibbonSeparator();
	char label[96];
	snprintf(label, sizeof(label), "%s " ICON_FA_CARET_DOWN, TextDrawsBoardName());
	at = ImGui::GetCursorScreenPos();
	if(uiRibbonTile("board", LU_LAYERS, label, _("An artboard: a screen of its own, shown and hidden in Pawn with\n"
	   "<prefix>_Show<Board>(playerid) and _Hide<Board>(playerid). Right-click for more."))){
		ImGui::SetNextWindowPos(ImVec2(at.x, at.y + uiRibbonInner() + 2.0f));
		ImGui::OpenPopup("##boards");
	}
	ImGui::SetNextWindowSizeConstraints(ImVec2(ImGui::GetFontSize()*12.0f, 0), ImVec2(FLT_MAX, FLT_MAX));
	if(ImGui::BeginPopup("##boards")){
		TextDrawsBoardMenu();
		ImGui::EndPopup();
	}

	// Arrange: the edges and the flips as pictures, then what they line up
	// with, spacing and sizes.
	uiRibbonSeparator();
	{
		const RibbonIconCell cells[] = {
			{ "td_align_left", LU_ALIGN_START_VERTICAL, _("Left edges"), TextDrawsCanArrange(0) },
			{ "td_align_centre", LU_ALIGN_CENTER_VERTICAL, _("Centres across"), TextDrawsCanArrange(1) },
			{ "td_align_right", LU_ALIGN_END_VERTICAL, _("Right edges"), TextDrawsCanArrange(2) },
			{ "td_flip_across", LU_FLIP_HORIZONTAL_2, _("Flip across: sprites mirror, shapes point the other way"), TextDrawsCanArrange(10) },
			{ "td_align_top", LU_ALIGN_START_HORIZONTAL, _("Top edges"), TextDrawsCanArrange(3) },
			{ "td_align_middle", LU_ALIGN_CENTER_HORIZONTAL, _("Middles"), TextDrawsCanArrange(4) },
			{ "td_align_bottom", LU_ALIGN_END_HORIZONTAL, _("Bottom edges"), TextDrawsCanArrange(5) },
			{ "td_flip_down", LU_FLIP_VERTICAL_2, _("Flip upside down"), TextDrawsCanArrange(11) },
		};
		static const int commands[] = { 0, 1, 2, 10, 3, 4, 5, 11 };
		int pick = uiRibbonIconGrid(cells, 4, 2);
		if(pick >= 0)
			TextDrawsArrange(commands[pick]);
	}
	uiRibbonGap();
	uiRibbonGap();
	// Narrow: these leave the ribbon, last group first (gRibbonDensity).
	if(gRibbonDensity < 4){
		RibbonStack s = uiBeginRibbonStack();
		s.w = floorf(132.0f*u);
		const char *tos[] = { _("To the selection"), _("To the key one"), _("To the screen") };
		int to = TextDrawsAlignTo();
		if(uiRibbonRow("td_align_to", LU_TARGET, tos[to < 0 || to > 2 ? 0 : to],
		   _("What aligning lines them up with. The key one is the one clicked last\n"
		     "(outlined thicker), and it stays put. One on its own aligns to the screen.\n"
		     "A group moves as one, and a shape aligns by its own edges."), s.row(0), s.w, s.h)){
			ImGui::SetNextWindowPos(ImVec2(s.row(0).x, s.row(0).y + s.h + 2.0f));
			ImGui::OpenPopup("##td_align_to");
		}
		if(ImGui::BeginPopup("##td_align_to")){
			for(int i = 0; i < 3; i++)
				if(ImGui::MenuItem(tos[i], nil, to == i))
					TextDrawsSetAlignTo(i);
			ImGui::EndPopup();
		}
		if(uiRibbonRow("td_space_across", LU_ALIGN_HORIZONTAL_DISTRIBUTE_CENTER, _("Space evenly across"), nil,
		   s.row(1), s.w, s.h, TextDrawsCanArrange(6)))
			TextDrawsArrange(6);
		if(uiRibbonRow("td_space_down", LU_ALIGN_VERTICAL_DISTRIBUTE_CENTER, _("Space evenly down"), nil,
		   s.row(2), s.w, s.h, TextDrawsCanArrange(7)))
			TextDrawsArrange(7);
		uiEndRibbonStack(s);
		uiRibbonGap();
	}
	if(gRibbonDensity < 3){
		RibbonStack s = uiBeginRibbonStack();
		s.w = floorf(112.0f*u);
		// The gap: a checkbox, and its distance in a field beside it.
		bool *fixed = TextDrawsFixedGap();
		float field = floorf(48.0f*u);
		if(uiRibbonCheckRow("td_gap", _("Gap"), *fixed, _("Off: the outer ones stay and the gaps between come out equal.\n"
		   "On: each is this far from the one before, from the first."), s.row(0), s.w - field - 4.0f*u, s.h))
			*fixed = !*fixed;
		ImGui::SetCursorScreenPos(ImVec2(s.row(0).x + s.w - field, s.row(0).y));
		ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(4.0f*u, floorf((s.h - ImGui::GetFontSize())*0.5f)));
		ImGui::SetNextItemWidth(field);
		ImGui::BeginDisabled(!*fixed);
		ImGui::DragFloat("##td_gap_value", TextDrawsGap(), 0.25f, 0.0f, 640.0f, "%.1f");
		ImGui::EndDisabled();
		ImGui::SetItemTooltip("%s", _("The gap, in canvas units. Drag or double-click to type."));
		ImGui::PopStyleVar();
		if(uiRibbonRow("td_same_width", LU_MOVE_HORIZONTAL, _("Same width"), _("Same width as the key one"),
		   s.row(1), s.w, s.h, TextDrawsCanArrange(8)))
			TextDrawsArrange(8);
		if(uiRibbonRow("td_same_height", LU_MOVE_VERTICAL, _("Same height"), _("Same height as the key one"),
		   s.row(2), s.w, s.h, TextDrawsCanArrange(9)))
			TextDrawsArrange(9);
		uiEndRibbonStack(s);
	}

	// View: zoom, the canvas's guides, its settings. Narrow: the zoom (the
	// wheel zooms) and the guides (also in Canvas) leave first.
	uiRibbonSeparator();
	if(gRibbonDensity < 2){
		RibbonStack s = uiBeginRibbonStack();
		if(uiRibbonRow("zoom_in", LU_ZOOM_IN, _("Zoom in"), nil, s.row(0), s.w, s.h)) TextDrawsZoom(1);
		if(uiRibbonRow("zoom_out", LU_ZOOM_OUT, _("Zoom out"), nil, s.row(1), s.w, s.h)) TextDrawsZoom(-1);
		char fit[48];
		snprintf(fit, sizeof(fit), "%s  %.0f%%", _("Fit"), TextDrawsZoomPercent());
		if(uiRibbonRow("Fit", LU_MAXIMIZE, fit,
		   _("The wheel zooms round the cursor, the middle button pans.\nCtrl+wheel sizes the interface instead."),
		   s.row(2), s.w, s.h))
			TextDrawsZoom(0);
		uiEndRibbonStack(s);
		uiRibbonGap();
	}
	if(gRibbonDensity < 1){
		RibbonStack s = uiBeginRibbonStack();
		s.w = floorf(80.0f*u);
		static const char *options[] = { N_("Grid"), N_("Snap"), N_("Rulers") };
		static const char *ids[] = { "td_grid", "td_snap", "td_rulers" };
		for(int i = 0; i < 3; i++)
			if(uiRibbonCheckRow(ids[i], _(options[i]), TextDrawsCanvasOption(i), nil, s.row(i), s.w, s.h))
				TextDrawsToggleCanvasOption(i);
		uiEndRibbonStack(s);
		uiRibbonGap();
	}
	// Canvas is at the bar's right end (uiRibbonRightEnd), so it never
	// scrolls away.
}

// Client Screens' commands: what to add, the one selected, its Pawn.
static void
uiClientScreensRibbon(void)
{
	static const char *icons[] = { LU_APP_WINDOW, LU_LIST_CHECKS, LU_TYPE, LU_SCROLL_TEXT, LU_USER };
	char id[32], tip[160];
	for(int k = 0; k < ClientScreenKinds(); k++){
		if(k > 0) uiRibbonGap();
		snprintf(id, sizeof(id), "client_screen_add_%d", k);
		snprintf(tip, sizeof(tip), _("Add: %s"), _(ClientScreenKindName(k)));
		if(uiRibbonTile(id, icons[k], _(ClientScreenKindName(k)), tip))
			ClientScreensDo(CLIENT_SCREENS_ADD + k);
	}
	uiRibbonSeparator();
	auto tile = [&](const char *name, const char *icon, const char *label, const char *about, int shortcut, int command){
		if(shortcut >= 0) snprintf(tip, sizeof(tip), "%s (%s)", about, ShortcutLabel(shortcut));
		else snprintf(tip, sizeof(tip), "%s", about);
		if(uiRibbonTile(name, icon, label, tip, ClientScreensCan(command)))
			ClientScreensDo(command);
	};
	tile("client_screen_undo", LU_UNDO_2, _("Undo"), _("Undo"), SC_UNDO, CLIENT_SCREENS_UNDO);
	uiRibbonGap();
	tile("client_screen_redo", LU_REDO_2, _("Redo"), _("Redo"), SC_REDO, CLIENT_SCREENS_REDO);
	uiRibbonSeparator();
	tile("client_screen_duplicate", LU_COPY_PLUS, _("Duplicate"), _("Duplicate"), SC_DUPLICATE, CLIENT_SCREENS_DUPLICATE);
	uiRibbonGap();
	tile("client_screen_remove", LU_TRASH_2, _("Remove"), _("Remove"), SC_DELETE, CLIENT_SCREENS_REMOVE);
	uiRibbonSeparator();
	tile("client_screen_copy", LU_COPY, _("Copy Pawn"), _("The selected one's code, to paste into your gamemode."), -1, CLIENT_SCREENS_COPY_PAWN);
	uiRibbonGap();
	tile("client_screen_save", LU_SAVE, _("Save .pwn..."), _("All of them in one file your gamemode includes."), -1, CLIENT_SCREENS_SAVE_PAWN);
}

// The Code editor's commands: the document, finding, the code's format.
static void
uiCodeRibbon(void)
{
	if(uiRibbonTile("new_script", LU_FILE_PLUS, _("New script"), nil))
		PawnEditorRequest(PAWN_EDITOR_NEW);
	uiRibbonGap();
	{
		RibbonStack s = uiBeginRibbonStack();
		s.w = floorf(120.0f*uiRibbonUnit());
		if(uiRibbonRow("Open script...", LU_FOLDER_OPEN, _("Open script..."), nil, s.row(0), s.w, s.h))
			PawnEditorRequest(PAWN_EDITOR_OPEN);
		if(uiRibbonRow("Save script", LU_SAVE, _("Save script"), nil, s.row(1), s.w, s.h))
			PawnEditorRequest(PAWN_EDITOR_SAVE);
		if(uiRibbonRow("Save As...", LU_SAVE, _("Save As..."), nil, s.row(2), s.w, s.h))
			PawnEditorRequest(PAWN_EDITOR_SAVE_AS);
		uiEndRibbonStack(s);
	}
	uiRibbonSeparator();
	if(uiRibbonTile("find", LU_SEARCH, _("Find / Replace"), nil))
		PawnEditorFindReplace();
	uiRibbonGap();
	if(uiRibbonTile("refresh", LU_ROTATE_CW, _("Refresh from map"),
	   _("Replace this document with generated map code. Manual edits are saved as a separate script.")))
		PawnEditorRequest(PAWN_EDITOR_REFRESH);
	uiRibbonSeparator();
	{
		RibbonStack s = uiBeginRibbonStack();
		s.w = floorf(120.0f*uiRibbonUnit());
		int format = PawnEditorFormat();
		if(uiRibbonRow("Native", LU_BOX, _("Native"), nil, s.row(0), s.w, s.h, true, format == PAWN_CODE_NATIVE))
			PawnEditorSetFormat(PAWN_CODE_NATIVE);
		if(uiRibbonRow("Streamer", LU_LAYERS, _("Streamer"), nil, s.row(1), s.w, s.h, true, format == PAWN_CODE_STREAMER))
			PawnEditorSetFormat(PAWN_CODE_STREAMER);
		// The text's encoding (PAWN_TEXT_CP1252, PAWN_TEXT_UTF8).
		static const char *encodings[] = { "Windows-1252", "UTF-8" };
		int enc = PawnEditorEncoding() == 1 ? 1 : 0;
		if(uiRibbonRow("##ScriptEncoding", LU_TYPE, encodings[enc], nil, s.row(2), s.w, s.h)){
			ImGui::SetNextWindowPos(ImVec2(s.row(2).x, s.row(2).y + s.h + 2.0f));
			ImGui::OpenPopup("##script_encoding");
		}
		if(ImGui::BeginPopup("##script_encoding")){
			for(int i = 0; i < 2; i++)
				if(ImGui::MenuItem(encodings[i], nil, enc == i))
					PawnEditorSetEncoding(i);
			ImGui::EndPopup();
		}
		uiEndRibbonStack(s);
	}
	// Which document, and whether it is saved.
	ImGui::SameLine(0.0f, floorf(10.0f*uiRibbonUnit()));
	ImVec2 at = ImGui::GetCursorPos();
	ImGui::SetCursorPos(ImVec2(at.x, at.y + floorf((uiRibbonInner() - ImGui::GetTextLineHeight())*0.5f)));
	ImGui::TextDisabled("%s", PawnEditorDocumentName().c_str());
}

// The bar at the top of every editor: the title row (logo, menus, the map's
// name, the window's buttons), then the ribbon: which editor, and its commands.
static void
uiCommandBar(void)
{
	// The top row: the logo, the menus, the map's name in the middle and the
	// window's buttons (our own title bar, titlebar.cpp); with the system's
	// title bar, just the menus.
	{
		float u = uiRibbonUnit();
		bool own = TitleBarOwned();
		if(own)
			TitleBarInstall();
		ImGuiViewport *viewport = ImGui::GetMainViewport();
		float h = floorf((own ? 32.0f : 28.0f)*u);
		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
		ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(floorf(8.0f*u), floorf((h - ImGui::GetFontSize())*0.5f)));
		ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
		ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(floorf(2.0f*u), ImGui::GetStyle().ItemSpacing.y));
		ImGui::PushStyleColor(ImGuiCol_MenuBarBg, ImGui::GetStyleColorVec4(ImGuiCol_TitleBg));
		bool open = ImGui::BeginViewportSideBar("##MenuBar", viewport, ImGuiDir_Up, h,
			ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_MenuBar | ImGuiWindowFlags_NoSavedSettings |
			ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
		ImGui::PopStyleVar(4);
		ImGui::PopStyleColor();
		if(open && ImGui::BeginMenuBar()){
			ImVec2 top = ImGui::GetWindowPos();
			float right = top.x + ImGui::GetWindowWidth();
			ImDrawList *dl = ImGui::GetWindowDrawList();
			float x = top.x + floorf(10.0f*u);
			if(own){
				float logo = floorf(18.0f*u);
				if(rw::Texture *tex = GetHaumeaLogoTexture())
					dl->AddImage((ImTextureID)tex, ImVec2(x, top.y + floorf((h - logo)*0.5f)),
						ImVec2(x + logo, top.y + floorf((h - logo)*0.5f) + logo));
				x += logo + floorf(6.0f*u);
			}
			// The menus' names on the row's middle, like the title and the buttons.
			ImGui::SetCursorScreenPos(ImVec2(x, top.y + floorf((h - ImGui::GetTextLineHeight())*0.5f) - ImGui::GetStyle().FramePadding.y));
			uiMainMenuItems();
			// The search, where everyone looks first: finds any command or how-to.
			if(!InPawnIdeMode()){
				ImGui::SameLine(0.0f, floorf(8.0f*u));
				ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 0, 0, 0));
				char searchLabel[96];
				snprintf(searchLabel, sizeof(searchLabel), "%s  %s##menu_search", ICON_FA_MAGNIFYING_GLASS, ShortcutLabel(SC_COMMAND_SEARCH));
				if(ImGui::Button(searchLabel))
					gOpenCommandSearch = true;
				ImGui::PopStyleColor();
				ImGui::SetItemTooltip("%s", _("Search commands and help"));
			}
			float menusEnd = ImGui::GetItemRectMax().x;
			float buttonW = floorf(46.0f*u), buttonsStart = own ? right - 3.0f*buttonW : right;
			// The map's name in the middle, or as near it as the menus allow.
			if(!gWindowTitle.empty()){
				ImVec2 ts = ImGui::CalcTextSize(gWindowTitle.c_str());
				float lo = menusEnd + floorf(16.0f*u), hi = buttonsStart - floorf(16.0f*u);
				float tx = floorf(clamp(top.x + (right - top.x - ts.x)*0.5f, lo, std::max(lo, hi - ts.x)));
				dl->PushClipRect(ImVec2(lo, top.y), ImVec2(std::max(lo, hi), top.y + h), true);
				dl->AddText(ImVec2(tx, top.y + floorf((h - ts.y)*0.5f)), ImGui::GetColorU32(ImGuiCol_TextDisabled), gWindowTitle.c_str());
				dl->PopClipRect();
			}
			if(own){
				// Minimize, maximize or restore, close: thin strokes, Windows' sizes.
				enum { BUTTON_MIN, BUTTON_MAX, BUTTON_CLOSE };
				static const char *ids[] = { "##window_minimize", "##window_maximize", "##window_close" };
				const char *tips[] = { _("Minimize"), TitleBarMaximized() ? _("Restore") : _("Maximize"), _("Close") };
				for(int i = 0; i < 3; i++){
					ImVec2 p(buttonsStart + i*buttonW, top.y);
					ImGui::SetCursorScreenPos(p);
					bool pressed = ImGui::InvisibleButton(ids[i], ImVec2(buttonW, h));
					bool hovered = ImGui::IsItemHovered(), held = ImGui::IsItemActive();
					ImGui::SetItemTooltip("%s", tips[i]);
					ImU32 ink = ImGui::GetColorU32(ImGuiCol_Text, 0.85f);
					if(i == BUTTON_CLOSE && (hovered || held)){
						ImVec4 red = UiSemanticColor(UI_COLOR_ERROR);
						dl->AddRectFilled(p, ImVec2(p.x + buttonW, p.y + h), ImGui::GetColorU32(held ? ImVec4(red.x*0.85f, red.y*0.85f, red.z*0.85f, 1.0f) : red));
						ink = IM_COL32_WHITE;
					}else if(ImU32 bg = uiRibbonStateFill(false, hovered, held))
						dl->AddRectFilled(p, ImVec2(p.x + buttonW, p.y + h), bg);
					ImVec2 c(floorf(p.x + buttonW*0.5f) + 0.5f, floorf(p.y + h*0.5f) + 0.5f);
					float r = floorf(5.0f*u), t = std::max(1.0f, floorf(u));
					if(i == BUTTON_MIN)
						dl->AddLine(ImVec2(c.x - r, c.y), ImVec2(c.x + r, c.y), ink, t);
					else if(i == BUTTON_MAX){
						if(TitleBarMaximized()){
							float o = floorf(2.0f*u);
							dl->AddRect(ImVec2(c.x - r, c.y - r + o), ImVec2(c.x + r - o, c.y + r), ink, 0.0f, 0, t);
							dl->AddLine(ImVec2(c.x - r + o, c.y - r + o), ImVec2(c.x - r + o, c.y - r), ink, t);
							dl->AddLine(ImVec2(c.x - r + o, c.y - r), ImVec2(c.x + r, c.y - r), ink, t);
							dl->AddLine(ImVec2(c.x + r, c.y - r), ImVec2(c.x + r, c.y + r - o), ink, t);
							dl->AddLine(ImVec2(c.x + r, c.y + r - o), ImVec2(c.x + r - o, c.y + r - o), ink, t);
						}else
							dl->AddRect(ImVec2(c.x - r, c.y - r), ImVec2(c.x + r, c.y + r), ink, 0.0f, 0, t);
					}else{
						dl->AddLine(ImVec2(c.x - r, c.y - r), ImVec2(c.x + r, c.y + r), ink, t);
						dl->AddLine(ImVec2(c.x - r, c.y + r), ImVec2(c.x + r, c.y - r), ink, t);
					}
					if(pressed){
						if(i == BUTTON_MIN) TitleBarMinimize();
						else if(i == BUTTON_MAX) TitleBarToggleMaximize();
						else requestMapAction(MAP_ACTION_QUIT);
					}
				}
				TitleBarSetLayout(h, menusEnd - viewport->Pos.x, buttonsStart - viewport->Pos.x);
			}
			ImGui::EndMenuBar();
		}
		ImGui::End();
		if(own)
			TitleBarUpdate();
	}
	ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(8.0f, 3.0f));
	ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(6.0f, 6.0f));
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(8.0f, 5.0f));
	ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
	ImGui::PushStyleColor(ImGuiCol_WindowBg, ImGui::GetStyleColorVec4(ImGuiCol_TitleBg));
	ImGui::BeginViewportSideBar("##EditorCommands", ImGui::GetMainViewport(), ImGuiDir_Up, uiMainToolbarHeight(),
		ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoDocking |
		ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
	float u = uiRibbonUnit();
	// The commands scroll sideways when the window is too narrow for them
	// (the wheel scrolls them); the right end stays put.
	float rightEnd = uiRibbonRightEndWidth();
	float left = floorf(10.0f*u), top = floorf(5.0f*u);
	ImGui::SetCursorPos(ImVec2(left, 0.0f));
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
	ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarSize, 3.0f);
	ImGui::BeginChild("##ribbon_scroll", ImVec2(ImGui::GetWindowWidth() - left - rightEnd - floorf(8.0f*u), uiMainToolbarHeight()),
		ImGuiChildFlags_None, ImGuiWindowFlags_HorizontalScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
	ImGui::PopStyleVar(2);
	if(ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows) && ImGui::GetIO().MouseWheel != 0.0f && !ImGui::IsAnyItemActive())
		ImGui::SetScrollX(ImGui::GetScrollX() - ImGui::GetIO().MouseWheel*ImGui::GetFontSize()*4.0f);
	ImGui::SetCursorPos(ImVec2(0.0f, top));
	uiWorkspaceNavigation();
	if(InTextDrawMode()){
		uiRibbonSeparator();
		uiTextDrawsRibbon();
	}else if(InPawnIdeMode()){
		uiRibbonSeparator();
		uiCodeRibbon();
	}else if(InClientScreensMode()){
		uiRibbonSeparator();
		uiClientScreensRibbon();
	}else{
		// The big commands; the tool's settings float over the 3D view (uiViewportOverlay).
		uiRibbonSeparator();
		uiMainToolbar();
	}
	// Whole groups leave while the contents overflow (each is in a menu
	// too); they come back once the width last measured one step looser
	// fits. Each editor and font size keeps its own measures.
	{
		ImGuiWindow *child = ImGui::GetCurrentWindow();
		float used = child->DC.CursorMaxPos.x - (child->Pos.x - child->Scroll.x);
		float room = child->Size.x;
		int mode = GetEditorWorkspaceMode();
		static int densities[4];
		static float widths[4][RIBBON_DENSITY_MAX + 1];
		static float measuredAt;
		if(measuredAt != ImGui::GetFontSize()){
			measuredAt = ImGui::GetFontSize();
			memset(widths, 0, sizeof(widths));
		}
		int &d = densities[mode];
		if(d == gRibbonDensity)
			widths[mode][d] = used;
		if(used > room + 1.0f && d < RIBBON_DENSITY_MAX)
			d++;
		else if(d > 0 && (widths[mode][d - 1] == 0.0f || widths[mode][d - 1] <= room))
			d--;
		ImGui::EndChild();
		gRibbonDensity = d;
	}
	if(rightEnd > 0.0f){
		ImGui::SetCursorPos(ImVec2(ImGui::GetWindowWidth() - rightEnd + floorf(10.0f*u) - floorf(8.0f*u), top));
		uiRibbonRightEnd();
	}
	// A dark line under the bar, where the work area starts.
	ImVec2 lo = ImGui::GetWindowPos(), sz = ImGui::GetWindowSize();
	// Docked panels can start a pixel below the bar; fill that row so the
	// 3D view never shows through between them.
	ImDrawList *bar = ImGui::GetWindowDrawList();
	bar->PushClipRect(lo, ImVec2(lo.x + sz.x, lo.y + sz.y + 1.0f), false);
	bar->AddRectFilled(ImVec2(lo.x, lo.y + sz.y - 1.0f), ImVec2(lo.x + sz.x, lo.y + sz.y + 1.0f),
		ImGui::GetColorU32(ImGuiCol_TitleBg));
	bar->PopClipRect();
	ImGui::GetWindowDrawList()->AddLine(ImVec2(lo.x, lo.y + sz.y - 1.0f), ImVec2(lo.x + sz.x, lo.y + sz.y - 1.0f),
		ImGui::GetColorU32(ImGuiCol_Separator));
	ImGui::End();
	ImGui::PopStyleColor();
	ImGui::PopStyleVar(4);
}

// A dialog's buttons: at its bottom right, the main one solid accent.
static float
uiDialogButtonWidth(void)
{
	return floorf(ImGui::GetFontSize() * 7.0f);
}

static void
uiDialogButtonsStart(int count)
{
	ImGui::Spacing();
	float w = uiDialogButtonWidth(), spacing = ImGui::GetStyle().ItemSpacing.x;
	float x = ImGui::GetWindowContentRegionMax().x - count*w - (count - 1)*spacing;
	if(x > ImGui::GetCursorPosX())
		ImGui::SetCursorPosX(x);
}

static bool
uiDialogPrimary(const char *label)
{
	ImVec4 fill = UiAccentFill();
	ImGui::PushStyleColor(ImGuiCol_Button, fill);
	ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(fill.x*1.12f, fill.y*1.12f, fill.z*1.12f, 1.0f));
	ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(fill.x*0.9f, fill.y*0.9f, fill.z*0.9f, 1.0f));
	ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1, 1, 1, 1));
	bool pressed = ImGui::Button(label, ImVec2(uiDialogButtonWidth(), 0));
	ImGui::PopStyleColor(4);
	return pressed;
}

static bool
uiDialogSecondary(const char *label)
{
	return ImGui::Button(label, ImVec2(uiDialogButtonWidth(), 0));
}

// Save selection as prefab: a name, where (Mine or the workspace, and a
// subfolder), tags, and the point it is held by when placed.
static void
uiExportPrefabPopup(void)
{
	static char prefabName[128] = "";
	static char folder[128] = "";
	static char tags[160] = "";
	static int origin = PREFAB_ORIGIN_LOWEST;
	static int where = 0;	// 0 Mine, 1 the workspace

	if(gOpenExportPrefab){
		gShowExportPrefab = true;
		gOpenExportPrefab = false;
		prefabName[0] = '\0';
		ImGui::SetNextWindowFocus();
	}
	if(!BeginEditorDialog(L("Save Prefab"), &gShowExportPrefab))
		return;
	int selected = uiSelectionCount();
	ImGui::TextDisabled(_("Save %d selected as a prefab"), selected);
	if(ImGui::IsWindowAppearing())
		ImGui::SetKeyboardFocusHere();
	UiInputTextWithHint(_("Name"), _("e.g. bus stop"), prefabName, sizeof(prefabName));
	bool workspace = GetWorkspaceDir()[0] != '\0';
	if(!workspace)
		where = 0;
	ImGui::BeginDisabled(!workspace);
	const char *places[] = { _("Mine (Haumea's config folder)"), _("The workspace's prefabs folder") };
	UiCombo(_("Save in"), &where, places, IM_ARRAYSIZE(places));
	ImGui::EndDisabled();
	ImGui::SetItemTooltip(workspace ? _("The workspace's prefabs are shared with everyone who maps for that server.") :
		_("Set a workspace (File > Workspace) to save prefabs with the server."));
	// The subfolders already there, or a new one.
	const char *root = where == 1 ? "Workspace" : "Mine";
	char folderId[64];
	UiFieldLabel(_("Folder"), folderId, sizeof(folderId));
	ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - ImGui::GetFrameHeight() - ImGui::GetStyle().ItemInnerSpacing.x);
	ImGui::InputTextWithHint("##folder", _("no folder"), folder, sizeof(folder));
	ImGui::SameLine(0.0f, ImGui::GetStyle().ItemInnerSpacing.x);
	if(ImGui::BeginCombo("##folders", "", ImGuiComboFlags_NoPreview)){
		if(ImGui::Selectable(_("(no folder)"), folder[0] == '\0'))
			folder[0] = '\0';
		std::set<std::string> folders;
		for(const PrefabListing &prefab : gBrowserPrefabs)
			if(prefab.folder.compare(0, strlen(root) + 1, std::string(root) + "/") == 0)
				folders.insert(prefab.folder.substr(strlen(root) + 1));
		for(const std::string &f : folders)
			if(ImGui::Selectable(f.c_str(), f == folder))
				snprintf(folder, sizeof(folder), "%s", f.c_str());
		ImGui::EndCombo();
	}
	UiInputTextWithHint(_("Tags"), _("e.g. street, LS"), tags, sizeof(tags));
	ImGui::SetItemTooltip(_("Comma-separated words the prefab search finds it by."));
	char heldId[64];
	UiFieldLabel(_("Held by"), heldId, sizeof(heldId));
	ImGui::RadioButton(_("Lowest point"), &origin, PREFAB_ORIGIN_LOWEST);
	ImGui::SetItemTooltip(_("The middle, at the bottom: it stands on the ground where you click."));
	ImGui::SameLine();
	ImGui::RadioButton(_("Centre"), &origin, PREFAB_ORIGIN_CENTRE);
	ImGui::SameLine();
	ImGui::RadioButton(_("First object"), &origin, PREFAB_ORIGIN_FIRST);
	ImGui::SetItemTooltip(_("The first selected object goes where you click."));
	if(selected > 256)
		ImGui::TextColored(UiSemanticColor(UI_COLOR_WARNING), _("Only the first 256 are saved."));

	bool validName = prefabName[0] != '\0' && strpbrk(prefabName, "/\\:*?\"<>|") == nil &&
		strstr(folder, "..") == nil && selected > 0;
	uiDialogButtonsStart(2);
	if(uiDialogSecondary(_("Cancel")))
		gShowExportPrefab = false;
	ImGui::SameLine();
	ImGui::BeginDisabled(!validName);
	bool save = uiDialogPrimary(_("Save"));
	ImGui::EndDisabled();
	if(save){
		std::string dir = PrefabSaveDir(where == 1, folder);
		std::string path = dir + "/" + prefabName + ".haumea";
		int exported = dir.empty() ? 0 : ExportPrefabEx(path.c_str(), origin, tags);
		if(exported > 0){
			Toast(TOAST_SAVE, _("Saved %d instance(s) as %s"), exported, prefabName);
			refreshBrowserPrefabList();
		}else
			Toast(TOAST_SAVE, _("Couldn't save the prefab"));
		gShowExportPrefab = false;
	}
	EndEditorDialog();
}

static void
scanPrefabDir(const char *dir, char files[][256], char fullPaths[][512], int *numFiles, int maxFiles)
{
#ifdef _WIN32
	{
		char pattern[512];
		snprintf(pattern, sizeof(pattern), "%s\\*.haumea", dir);
		WIN32_FIND_DATAA fd;
		HANDLE h = FindFirstFileA(pattern, &fd);
		if(h == INVALID_HANDLE_VALUE)
			return;
		do {
			if(!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && *numFiles < maxFiles){
				bool duplicate = false;
				for(int i = 0; i < *numFiles; i++)
					if(strcmp(files[i], fd.cFileName) == 0){
						duplicate = true;
						break;
					}
				if(duplicate)
					continue;
				strncpy(files[*numFiles], fd.cFileName, 255);
				files[*numFiles][255] = '\0';
				snprintf(fullPaths[*numFiles], 512, "%s/%s", dir, fd.cFileName);
				fullPaths[*numFiles][511] = '\0';
				(*numFiles)++;
			}
		} while(FindNextFileA(h, &fd));
		FindClose(h);
	}
#else
	DIR *d = opendir(dir);
	if(!d) return;
	struct dirent *ent;
	while((ent = readdir(d)) != nil){
		if(ent->d_name[0] == '.') continue;
		if(pathHasExtensionCi(ent->d_name, ".haumea")){
			if(*numFiles < maxFiles){
				bool duplicate = false;
				for(int i = 0; i < *numFiles; i++)
					if(strcmp(files[i], ent->d_name) == 0){
						duplicate = true;
						break;
					}
				if(duplicate)
					continue;
				strncpy(files[*numFiles], ent->d_name, 255);
				files[*numFiles][255] = '\0';
				snprintf(fullPaths[*numFiles], 512, "%s/%s", dir, ent->d_name);
				fullPaths[*numFiles][511] = '\0';
				(*numFiles)++;
			}
		}
	}
	closedir(d);
#endif
}

static void
uiImportPrefabPopup(void)
{
	static char prefabFiles[128][256];
	static char prefabPaths[128][512];
	static int numPrefabFiles = 0;
	static char manualPath[512] = "";
	static int selectedFile = -1;

	if(gOpenImportPrefab){
		char prefabDir[512];
		gShowImportPrefab = true;
		gOpenImportPrefab = false;
		manualPath[0] = '\0';
		selectedFile = -1;
		numPrefabFiles = 0;
		if(GetHaumeaDataPath(prefabDir, sizeof(prefabDir), "prefabs"))
			scanPrefabDir(prefabDir, prefabFiles, prefabPaths, &numPrefabFiles, 128);
		scanPrefabDir(GamePath("prefabs").c_str(), prefabFiles, prefabPaths, &numPrefabFiles, 128);
		ImGui::SetNextWindowFocus();
	}

	if(BeginEditorDialog(L("Import Prefab"), &gShowImportPrefab)){
		ImGui::Text(_("Load prefab in front of camera"));

		if(numPrefabFiles > 0){
			ImGui::Text(_("Available prefabs:"));
			ImGui::BeginChild("PrefabList", ImVec2(350, 150), true);
			for(int i = 0; i < numPrefabFiles; i++)
				if(ImGui::Selectable(prefabFiles[i], selectedFile == i))
					selectedFile = i;
			ImGui::EndChild();
		}else
		ImGui::TextDisabled(_("No .haumea files found in the config folder's prefabs/"));

		ImGui::Separator();
		UiInputText(_("Or path"), manualPath, sizeof(manualPath));

		bool canImport = selectedFile >= 0 || manualPath[0] != '\0';
		if((uiDialogButtonsStart(2), uiDialogPrimary(_("Import"))) && canImport){
			char path[512];
			if(manualPath[0] != '\0')
				strncpy(path, manualPath, sizeof(path));
			else
				strncpy(path, prefabPaths[selectedFile], sizeof(path));
			path[sizeof(path)-1] = '\0';

			int imported = ImportPrefab(path);
			if(imported > 0)
				Toast(TOAST_SPAWN, _("Imported %d instance(s) from prefab"), imported);
			else
				Toast(TOAST_SPAWN, _("Failed to import prefab"));
			gShowImportPrefab = false;
		}
		ImGui::SameLine();
		if(uiDialogSecondary(_("Cancel")))
			gShowImportPrefab = false;

		EndEditorDialog();
	}
}

static bool
pawnExportNameValid(const char *name)
{
	if(name == nil || name[0] == '\0')
		return false;
	for(const char *p = name; *p; p++)
		if(*p == '/' || *p == '\\')
			return false;
	return true;
}

static bool
pawnPathWithExtension(const char *path, char *out, size_t size)
{
	if(path == nil || path[0] == '\0' || out == nil || size == 0)
		return false;
	if(snprintf(out, size, "%s", path) >= (int)size)
		return false;
	if(pathHasExtensionCi(out, ".pwn") || pathHasExtensionCi(out, ".inc"))
		return true;
	size_t len = strlen(out);
	if(len + 5 >= size)
		return false;
	strcat(out, ".pwn");
	return true;
}

/*
 * Map document: the Pawn file is the map.
 */

static int gPendingMapAction = MAP_ACTION_NONE;
static char gPendingMapPath[1024];
static bool gOpenUnsavedMapPrompt;
// The open map's file as Haumea last read or wrote it, to notice a script or
// another editor rewriting it while it is open.
struct MapDiskStamp { std::string path; long long size = -1, time = -1; };
static MapDiskStamp gMapDiskStamp;
static bool gOpenMapChangedOnDiskPrompt;
static bool gMapChangedOnDiskWarned;
static bool gOverwriteChangedMap;	// the user chose Overwrite: the next save goes ahead

static void
noteMapOnDisk(const char *path)
{
	gMapDiskStamp = MapDiskStamp();
	gMapChangedOnDiskWarned = false;
	struct stat st;
	if(path == nil || path[0] == '\0' || stat(path, &st) != 0)
		return;
	gMapDiskStamp.path = path;
	gMapDiskStamp.size = (long long)st.st_size;
	gMapDiskStamp.time = (long long)st.st_mtime;
}

// The open map's file was changed (or removed) by something else since
// Haumea opened or saved it.
static bool
mapChangedOnDisk(void)
{
	if(gMapDiskStamp.path.empty() || gMapDiskStamp.path != gPawnSavePath)
		return false;
	struct stat st;
	if(stat(gMapDiskStamp.path.c_str(), &st) != 0)
		return false;	// gone: saving puts it back, nothing to lose
	return (long long)st.st_size != gMapDiskStamp.size || (long long)st.st_mtime != gMapDiskStamp.time;
}
static bool gTextDrawsAskedBeforeQuit;
static bool gNodesAskedBeforeQuit, gOpenUnsavedNodesPrompt;
static bool gContinueMapActionAfterSave;
static bool gWindowCloseRequested;
static bool gShowOpenReport;
static char gOpenReportName[256];

static bool
mapHasUnsavedChanges(void)
{
	return GetLatestChangeSeq() != gPawnLastSavedChangeSeq;
}

static const char*
currentMapName(void)
{
	return gPawnSavePath[0] ? pathFilename(gPawnSavePath) : _("Untitled map");
}

static void
addRecentMap(const char *path)
{
	if(path == nil || path[0] == '\0')
		return;
	int existing = -1;
	for(int i = 0; i < gNumRecentMaps; i++)
		if(strcmp(gRecentMaps[i], path) == 0)
			existing = i;
	if(existing < 0)
		existing = gNumRecentMaps < MAX_RECENT_MAPS ? gNumRecentMaps++ : MAX_RECENT_MAPS - 1;
	for(int i = existing; i > 0; i--)
		strcpy(gRecentMaps[i], gRecentMaps[i-1]);
	strncpy(gRecentMaps[0], path, sizeof(gRecentMaps[0])-1);
	gRecentMaps[0][sizeof(gRecentMaps[0])-1] = '\0';
}

static void
removeRecentMap(const char *path)
{
	for(int i = 0; i < gNumRecentMaps; i++)
		if(strcmp(gRecentMaps[i], path) == 0){
			for(int j = i; j + 1 < gNumRecentMaps; j++)
				strcpy(gRecentMaps[j], gRecentMaps[j+1]);
			gNumRecentMaps--;
			return;
		}
}

#ifndef _WIN32
// Single-quoted for sh: ' becomes '\''.
static std::string
shellQuote(const char *text)
{
	std::string out = "'";
	for(const char *p = text ? text : ""; *p; p++){
		if(*p == '\'')
			out += "'\\''";
		else
			out += *p;
	}
	return out + "'";
}
#endif

// Where the workspace keeps maps: scriptfiles/maps, else scriptfiles/, else
// gamemodes/ or filterscripts/ (the workspace itself when it has none).
static std::string
workspaceMapsDir(void)
{
	static const char *folders[] = { "scriptfiles/maps", "scriptfiles", "gamemodes", "filterscripts" };
	for(const char *folder : folders){
		std::string dir = WorkspaceDefaultDir(folder);
		if(dir != GetWorkspaceDir())
			return dir;
	}
	return WorkspaceDefaultDir("");
}

// Native open/save dialog for Pawn files.
// Where map dialogs start: the suggested file's folder, else the workspace's maps.
static std::string
mapDialogStartDir(const char *suggested)
{
	if(suggested && (strchr(suggested, '/') || strchr(suggested, '\\'))){
		std::string dir = suggested;
		dir.resize(dir.find_last_of("/\\"));
		if(!dir.empty())
			return dir;
	}
	return workspaceMapsDir();
}

// tstudioMap: saving a Texture Studio map (.db) instead of Pawn.
static bool
pickMapFileDialog(char *dst, size_t size, bool save, const char *suggested, bool tstudioMap)
{
	if(dst == nil || size == 0)
		return false;
	bool db = save && tstudioMap;
	const char *defaultName = db ? "map.db" : "map.pwn";
	std::string startDir = mapDialogStartDir(suggested);
	std::string suggestedPath = suggested && suggested[0] ? suggested : "";
	if(!suggestedPath.empty() && suggestedPath.find_first_of("/\\") == std::string::npos && !startDir.empty())
		suggestedPath = startDir + "/" + suggestedPath;
#ifdef _WIN32
	char filename[MAX_PATH] = "";
	if(!suggestedPath.empty())
		strncpy(filename, suggestedPath.c_str(), sizeof(filename)-1);
	char previousDirectory[2048];
	DWORD previousDirectoryLen = GetCurrentDirectoryA(
		(DWORD)sizeof(previousDirectory), previousDirectory);
	OPENFILENAMEA ofn = {};
	ofn.lStructSize = sizeof(ofn);
	ofn.lpstrFilter = db ? "Texture Studio map (*.db)\0*.db\0All files\0*.*\0"
		: save ? "Pawn source (*.pwn, *.inc)\0*.pwn;*.inc\0All files\0*.*\0"
		: "Maps (*.pwn, *.inc, Texture Studio *.db, MTA *.map, *.ipl)\0*.pwn;*.inc;*.db;*.map;*.ipl\0All files\0*.*\0";
	ofn.lpstrFile = filename;
	ofn.nMaxFile = sizeof(filename);
	ofn.lpstrDefExt = db ? "db" : "pwn";
	(void)defaultName;	// the dialog names nothing itself here
	ofn.lpstrInitialDir = startDir.empty() ? nil : startDir.c_str();
	ofn.Flags = OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR |
		(save ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST);
	BOOL picked = save ? GetSaveFileNameA(&ofn) : GetOpenFileNameA(&ofn);
	if(previousDirectoryLen > 0 && previousDirectoryLen < sizeof(previousDirectory))
		SetCurrentDirectoryA(previousDirectory);
	if(!picked)
		return false;
	strncpy(dst, filename, size-1);
	dst[size-1] = '\0';
	return true;
#else
	if(!FileDialogAvailable())
		return false;
	std::string command;
#ifdef __APPLE__
	if(save)
		command = std::string("osascript -e 'POSIX path of (choose file name default name \"") +
			(suggested && suggested[0] ? pathFilename(suggested) : defaultName) + "\")'";
	else
		command = "osascript -e 'POSIX path of (choose file of type {\"pwn\", \"inc\", \"db\"})'";
#else
	std::string start = shellQuote(!suggestedPath.empty() ? suggestedPath.c_str() :
		(startDir.empty() ? std::string(defaultName) : startDir + "/" + defaultName).c_str());
	std::string openStart = shellQuote((startDir.empty() ? std::string(".") : startDir).c_str());
	if(save)
		command = "sh -lc " + shellQuote(("if command -v zenity >/dev/null 2>&1; then "
			"zenity --file-selection --save --confirm-overwrite --filename=" + start +
			(db ? " --file-filter='Texture Studio map | *.db'; " : " --file-filter='Pawn source | *.pwn *.inc'; ") +
			"elif command -v kdialog >/dev/null 2>&1; then kdialog --getsavefilename " + start +
			(db ? " '*.db'; fi" : " '*.pwn *.inc'; fi")).c_str());
	else
		command = "sh -lc " + shellQuote((std::string("if command -v zenity >/dev/null 2>&1; then "
			"zenity --file-selection --filename=") + openStart + "/ --file-filter='Maps | *.pwn *.inc *.db *.map *.ipl' "
			"--file-filter='All files | *'; "
			"elif command -v kdialog >/dev/null 2>&1; then kdialog --getopenfilename " + openStart +
			" '*.pwn *.inc *.db *.map *.ipl'; fi").c_str());
#endif
	FILE *pipe = popen(command.c_str(), "r");
	if(pipe == nil)
		return false;
	bool ok = fgets(dst, (int)size, pipe) != nil;
	pclose(pipe);
	if(!ok)
		return false;
	trimLineEnding(dst);
	return dst[0] != '\0';
#endif
}

static bool
pickPawnFileDialog(char *dst, size_t size, bool save, const char *suggested)
{
	return pickMapFileDialog(dst, size, save, suggested, false);
}

static bool
isTextureStudioMap(const char *path)
{
	return path && pathHasExtensionCi(path, ".db");
}

// A Pawn map, or a Texture Studio (.db), MTA:SA (.map) or IPL map
// converted to Pawn calls.
static int
importMapFile(const char *path, int *skipped)
{
	if(IsTextDrawFile(path)){
		log("%s is a textdraw file, not a map\n", path);
		return -1;
	}
	if(isTextureStudioMap(path))
		return ImportTextureStudioMap(path, skipped);
	if(IsForeignMapFile(path))
		return ImportForeignMap(path, skipped);
	return ImportPawnCode(path, skipped);
}

// ---- Saved selections ----
//
// A selection kept under a name, to pick the same objects again later (the
// walls of one building, say). They are kept per map in the config folder,
// by the objects' document ids, which the map's .pwn.xml keeps across saves.

static std::string
uiSavedSelectionKey(const char *mapPath)
{
	std::string key = mapPath ? mapPath : "";
	for(char &c : key){
		if(c == '\\')
			c = '/';
#ifdef _WIN32
		c = (char)tolower((unsigned char)c);
#endif
	}
	return key;
}

// The objects of the scene, to check a kept pointer still names one.
static std::unordered_set<ObjectInst*>
uiLiveInstances(void)
{
	std::unordered_set<ObjectInst*> live;
	for(CPtrNode *p = instances.first; p; p = p->next)
		live.insert((ObjectInst*)p->item);
	return live;
}

// One whole line, however long (a big set's line is), without its end.
static bool
uiReadWholeLine(FILE *in, std::string &s)
{
	s.clear();
	char chunk[4096];
	while(fgets(chunk, sizeof(chunk), in)){
		s += chunk;
		if(!s.empty() && s.back() == '\n')
			break;
	}
	if(s.empty())
		return false;
	while(!s.empty() && (s.back() == '\n' || s.back() == '\r'))
		s.pop_back();
	return true;
}

static void
uiWriteSavedSelections(const char *mapPath)
{
	char path[1024];
	if(mapPath == nil || mapPath[0] == '\0' || !GetHaumeaDataPath(path, sizeof(path), "saved_selections.txt"))
		return;
	std::string key = uiSavedSelectionKey(mapPath);
	// Keep the other maps' selections as they are.
	std::vector<std::string> kept;
	if(FILE *in = fopen(path, "r")){
		std::string s;
		bool mine = false;
		while(uiReadWholeLine(in, s)){
			if(s.compare(0, 4, "map\t") == 0)
				mine = uiSavedSelectionKey(s.c_str() + 4) == key;
			if(!mine && !s.empty())
				kept.push_back(s);
		}
		fclose(in);
	}
	std::unordered_set<ObjectInst*> live = uiLiveInstances();
	unsigned next = 0;
	for(ObjectInst *inst : live)
		next = std::max(next, inst->m_editorDocumentId);
	for(const SavedSelection &set : gSavedSelections)
		for(ObjectInst *inst : set.objects)
			if(live.count(inst) && !inst->m_isDeleted && inst->m_editorDocumentId == 0)
				inst->m_editorDocumentId = ++next;
	FILE *out = fopen(path, "w");
	if(out == nil)
		return;
	for(const std::string &s : kept)
		fprintf(out, "%s\n", s.c_str());
	bool wroteMap = false;
	for(const SavedSelection &set : gSavedSelections){
		std::string ids;
		for(ObjectInst *inst : set.objects)
			if(live.count(inst) && !inst->m_isDeleted && inst->m_editorDocumentId){
				char token[96];
				snprintf(token, sizeof(token), " %u@%d@%.3f,%.3f,%.3f", inst->m_editorDocumentId,
					PawnModelId(inst->m_objectId), inst->m_translation.x, inst->m_translation.y, inst->m_translation.z);
				ids += token;
			}
		if(ids.empty())
			continue;
		if(!wroteMap){
			fprintf(out, "map\t%s\n", mapPath);
			wroteMap = true;
		}
		std::string name = set.name;
		for(char &c : name)
			if(c == '\t' || c == '\n' || c == '\r')
				c = ' ';
		fprintf(out, "set\t%s\t%s\n", name.c_str(), ids.c_str() + 1);
	}
	fclose(out);
}

static void
uiLoadSavedSelections(const char *mapPath)
{
	gSavedSelections.clear();
	char path[1024];
	if(mapPath == nil || mapPath[0] == '\0' || !GetHaumeaDataPath(path, sizeof(path), "saved_selections.txt"))
		return;
	FILE *in = fopen(path, "r");
	if(in == nil)
		return;
	std::unordered_map<unsigned, ObjectInst*> byId;
	for(CPtrNode *p = instances.first; p; p = p->next){
		ObjectInst *inst = (ObjectInst*)p->item;
		if(inst->m_editorDocumentId && !inst->m_isDeleted)
			byId[inst->m_editorDocumentId] = inst;
	}
	std::string key = uiSavedSelectionKey(mapPath);
	std::string s;
	bool mine = false;
	while(uiReadWholeLine(in, s)){
		if(s.compare(0, 4, "map\t") == 0){
			mine = uiSavedSelectionKey(s.c_str() + 4) == key;
			continue;
		}
		if(!mine || s.compare(0, 4, "set\t") != 0)
			continue;
		size_t tab = s.find('\t', 4);
		if(tab == std::string::npos)
			continue;
		SavedSelection set;
		set.name = s.substr(4, tab - 4);
		const char *p = s.c_str() + tab + 1;
		while(*p){
			while(*p == ' ')
				p++;
			if(*p == '\0')
				break;
			char *end;
			unsigned long id = strtoul(p, &end, 10);
			if(end == p)
				break;
			p = end;
			int model = -1;
			float x = 0, y = 0, z = 0;
			bool placed = false;
			if(*p == '@'){
				model = (int)strtol(p + 1, &end, 10);
				p = end;
				if(*p == '@' && sscanf(p + 1, "%f,%f,%f", &x, &y, &z) == 3)
					placed = true;
				while(*p && *p != ' ')
					p++;
			}
			ObjectInst *found = nil;
			auto it = byId.find((unsigned)id);
			if(it != byId.end() && (model < 0 || PawnModelId(it->second->m_objectId) == model))
				found = it->second;
			if(found == nil && placed)
				for(CPtrNode *n = instances.first; n && found == nil; n = n->next){
					ObjectInst *inst = (ObjectInst*)n->item;
					if(!inst->m_isDeleted && PawnModelId(inst->m_objectId) == model &&
					   fabsf(inst->m_translation.x - x) < 0.01f && fabsf(inst->m_translation.y - y) < 0.01f &&
					   fabsf(inst->m_translation.z - z) < 0.01f)
						found = inst;
				}
			if(found && std::find(set.objects.begin(), set.objects.end(), found) == set.objects.end())
				set.objects.push_back(found);
		}
		if(!set.objects.empty())
			gSavedSelections.push_back(set);
	}
	fclose(in);
}

static std::vector<ObjectInst*>
uiCurrentSelectionObjects(void)
{
	std::vector<ObjectInst*> objects;
	for(CPtrNode *p = selection.first; p; p = p->next){
		ObjectInst *inst = (ObjectInst*)p->item;
		if(inst && !inst->m_isDeleted)
			objects.push_back(inst);
	}
	return objects;
}

static int
uiSavedSelectionCount(const SavedSelection &set, const std::unordered_set<ObjectInst*> &live)
{
	int n = 0;
	for(ObjectInst *inst : set.objects)
		if(live.count(inst) && !inst->m_isDeleted)
			n++;
	return n;
}

// add: keep what is selected and add these (Ctrl+click).
static void
uiSelectSavedSelection(const SavedSelection &set, bool add)
{
	finishTransformPanelEdit();
	if(!add)
		ClearSelection();
	std::unordered_set<ObjectInst*> live = uiLiveInstances();
	int n = 0;
	for(ObjectInst *inst : set.objects)
		if(live.count(inst) && !inst->m_isDeleted){
			inst->Select();
			n++;
		}
	Toast(TOAST_SELECTION, _("Selected %d object(s) from \"%s\""), n, set.name.c_str());
}

// Saved selections for Namaka: the same sets the panel shows, saved the same way.
std::vector<SavedSelectionInfo>
GetSavedSelections(void)
{
	std::unordered_set<ObjectInst*> live = uiLiveInstances();
	std::vector<SavedSelectionInfo> out;
	for(const SavedSelection &set : gSavedSelections){
		SavedSelectionInfo info;
		info.name = set.name;
		for(ObjectInst *inst : set.objects)
			if(live.count(inst) && !inst->m_isDeleted)
				info.ids.push_back(inst->m_id);
		out.push_back(info);
	}
	return out;
}

// Saves (or saves over) a set by name.
void
SaveSelectionSet(const char *name, const std::vector<ObjectInst*> &objects)
{
	for(SavedSelection &set : gSavedSelections)
		if(set.name == name){
			set.objects = objects;
			uiWriteSavedSelections(gPawnSavePath);
			return;
		}
	gSavedSelections.push_back({ name, objects });
	uiWriteSavedSelections(gPawnSavePath);
}

bool
SelectSavedSelection(const char *name, bool add)
{
	for(const SavedSelection &set : gSavedSelections)
		if(set.name == name){
			uiSelectSavedSelection(set, add);
			return true;
		}
	return false;
}

bool
DeleteSavedSelection(const char *name)
{
	for(size_t i = 0; i < gSavedSelections.size(); i++)
		if(gSavedSelections[i].name == name){
			gSavedSelections.erase(gSavedSelections.begin() + i);
			uiWriteSavedSelections(gPawnSavePath);
			return true;
		}
	return false;
}

static void
uiSaveSelectionPopup(void)
{
	static char name[96];
	if(gOpenSaveSelection){
		gOpenSaveSelection = false;
		snprintf(name, sizeof(name), _("Selection %d"), (int)gSavedSelections.size() + 1);
		ImGui::OpenPopup(L("Save selection"));
	}
	if(!ImGui::BeginPopupModal(L("Save selection"), nil, ImGuiWindowFlags_AlwaysAutoResize))
		return;
	std::vector<ObjectInst*> objects = uiCurrentSelectionObjects();
	ImGui::Text(_("%d object(s) selected."), (int)objects.size());
	ImGui::TextDisabled(_("Pick them all again later from Map Objects or Edit > Saved Selections."));
	if(ImGui::IsWindowAppearing())
		ImGui::SetKeyboardFocusHere();
	ImGui::SetNextItemWidth(ImGui::GetFontSize() * 18.0f);
	bool enter = UiInputText(_("Name"), name, sizeof(name), ImGuiInputTextFlags_EnterReturnsTrue);
	for(const SavedSelection &set : gSavedSelections)
		if(set.name == name){
			ImGui::TextColored(UiSemanticColor(UI_COLOR_WARNING), "%s", _("A saved selection has this name: saving replaces it."));
			break;
		}
	ImGui::BeginDisabled(objects.empty() || name[0] == '\0');
	if(ImGui::Button(TI(ICON_FA_FLOPPY_DISK, "Save"), ImVec2(ImGui::GetFontSize() * 7.0f, 0)) || (enter && !objects.empty() && name[0])){
		SavedSelection *existing = nil;
		for(SavedSelection &set : gSavedSelections)
			if(set.name == name)
				existing = &set;
		if(existing)
			existing->objects = objects;	// the same name replaces it
		else
			gSavedSelections.push_back({ name, objects });
		uiWriteSavedSelections(gPawnSavePath);
		Toast(TOAST_SELECTION, _("Saved the selection \"%s\" (%d object(s))"), name, (int)objects.size());
		ImGui::CloseCurrentPopup();
	}
	ImGui::EndDisabled();
	ImGui::SameLine();
	if(ImGui::Button(_("Cancel")) || ImGui::IsKeyPressed(ImGuiKey_Escape))
		ImGui::CloseCurrentPopup();
	ImGui::EndPopup();
}

// Share with the community: a few words about the prefab, then it goes to
// the reports server for review. No account needed.
static void
uiSharePrefabPopup(void)
{
	static char name[81], place[201], tags[201];
	static char author[41];	// kept for the next share
	std::string message;
	int state = CommunityPrefabSendState(&message);
	if(state == COMMUNITY_DONE)
		ToastFor(TOAST_SAVE, 8.0f, "%s", _("Sent for review. Once it is added, everyone gets it in Community."));
	else if(state == COMMUNITY_FAILED)
		ToastFor(TOAST_SAVE, 8.0f, _("Couldn't send the prefab: %s"), message.c_str());
	if(gOpenSharePrefab){
		gOpenSharePrefab = false;
		snprintf(name, sizeof(name), "%s", gSharePrefabName.c_str());
		snprintf(tags, sizeof(tags), "%s", gSharePrefabTags.c_str());
		place[0] = '\0';
		ImGui::OpenPopup(L("Share with the Community"));
	}
	if(!ImGui::BeginPopupModal(L("Share with the Community"), nil, ImGuiWindowFlags_AlwaysAutoResize))
		return;
	ImGui::TextDisabled("%s", _("It goes to the Haumea team for review; once it is added, everyone gets it in Community."));
	float w = ImGui::GetFontSize() * 20.0f;
	if(ImGui::IsWindowAppearing())
		ImGui::SetKeyboardFocusHere();
	ImGui::SetNextItemWidth(w);
	UiInputText(_("Name"), name, sizeof(name));
	ImGui::SetNextItemWidth(w);
	UiInputTextWithHint(_("Where it fits"), _("a street, a park, an interior..."), place, sizeof(place));
	ImGui::SetNextItemWidth(w);
	UiInputTextWithHint(_("Tags"), _("bench, park, small"), tags, sizeof(tags));
	ImGui::SetNextItemWidth(w);
	UiInputTextWithHint(_("Your name"), _("optional"), author, sizeof(author));
	ImGui::SetItemTooltip("%s", _("Shown with the prefab. Leave it empty to share without a name."));
	ImGui::Spacing();
	bool sending = state == COMMUNITY_RUNNING;
	ImGui::BeginDisabled(name[0] == '\0' || sending);
	if(ImGui::Button(TI(ICON_FA_GLOBE, "Send"), ImVec2(ImGui::GetFontSize() * 7.0f, 0))){
		CommunityPrefabSubmission sub;
		sub.path = gSharePrefabPath;
		sub.name = name;
		sub.place = place;
		sub.tags = tags;
		sub.author = author;
		std::string error;
		if(CommunityPrefabSend(sub, &error))
			Toast(TOAST_SAVE, "%s", _("Sending the prefab..."));
		else
			ToastFor(TOAST_SAVE, 6.0f, _("Can't share it: %s"), error.c_str());
		ImGui::CloseCurrentPopup();
	}
	ImGui::EndDisabled();
	ImGui::SameLine();
	if(ImGui::Button(_("Cancel")) || ImGui::IsKeyPressed(ImGuiKey_Escape))
		ImGui::CloseCurrentPopup();
	ImGui::EndPopup();
}

// The Saved selections panel: keep the current selection under a name, then
// select it again, save the current selection over it, rename or delete it.
static void
uiSavedSelectionsPanel(void)
{
	static int renaming = -1;
	static bool focusRename;
	static char renameBuf[96];
	std::vector<ObjectInst*> current = uiCurrentSelectionObjects();
	bool hasSelection = !current.empty();
	float fs = ImGui::GetFontSize();

	ImGui::TextDisabled(hasSelection ? _("Current selection: %d object(s)") : _("Nothing selected"), (int)current.size());
	ImVec4 fill = UiAccentFill();
	ImGui::BeginDisabled(!hasSelection);
	ImGui::PushStyleColor(ImGuiCol_Button, fill);
	ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(fill.x*1.15f, fill.y*1.15f, fill.z*1.15f, 1.0f));
	ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1, 1, 1, 1));
	if(ImGui::Button(TI(ICON_FA_PLUS, "Save as a new selection..."), ImVec2(-FLT_MIN, fs*2.0f)))
		gOpenSaveSelection = true;
	ImGui::PopStyleColor(3);
	ImGui::EndDisabled();
	ImGui::SetItemTooltip("%s", hasSelection ? _("Keep the selected objects under a name, to select them again later.") :
		_("Select some objects first (Shift+click or drag a box)."));
	ImGui::Spacing();

	if(gSavedSelections.empty()){
		ImGui::TextWrapped("%s", _("No saved selections yet. Select some objects (Shift+click or drag a box) and save them here."));
		return;
	}
	std::unordered_set<ObjectInst*> live = uiLiveInstances();
	int remove = -1;
	for(int i = 0; i < (int)gSavedSelections.size(); i++){
		SavedSelection &set = gSavedSelections[i];
		ImGui::PushID(i);
		// A card per selection: its name and count, then its actions.
		ImGui::PushStyleColor(ImGuiCol_ChildBg, ImGui::GetStyleColorVec4(ImGuiCol_FrameBg));
		ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 6.0f);
		ImGui::BeginChild("##card", ImVec2(0, 0), ImGuiChildFlags_AutoResizeY | ImGuiChildFlags_AlwaysUseWindowPadding);
		if(renaming == i){
			ImGui::SetNextItemWidth(-FLT_MIN);
			if(focusRename){
				ImGui::SetKeyboardFocusHere();
				focusRename = false;
			}
			bool done = ImGui::InputText("##rename", renameBuf, sizeof(renameBuf),
				ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll);
			if(ImGui::IsItemDeactivated() || done){
				if(renameBuf[0]){
					set.name = renameBuf;
					uiWriteSavedSelections(gPawnSavePath);
				}
				renaming = -1;
			}
		}else{
			ImGui::TextUnformatted(set.name.c_str());
			ImGui::SameLine();
			ImGui::TextDisabled(_("%d object(s)"), uiSavedSelectionCount(set, live));
		}
		// Each button goes beside the last one when it fits, else on a new line.
		bool firstButton = true;
		auto place = [&](const char *label){
			if(!firstButton){
				float w = ImGui::CalcTextSize(label, nil, true).x + ImGui::GetStyle().FramePadding.x*2.0f;
				float right = ImGui::GetItemRectMax().x + ImGui::GetStyle().ItemSpacing.x + w;
				if(right <= ImGui::GetWindowPos().x + ImGui::GetWindowContentRegionMax().x)
					ImGui::SameLine();
			}
			firstButton = false;
		};
		const char *selectLabel = TI(ICON_FA_ARROW_POINTER, "Select");
		place(selectLabel);
		if(ImGui::SmallButton(selectLabel))
			uiSelectSavedSelection(set, ImGui::GetIO().KeyCtrl);
		ImGui::SetItemTooltip("%s", _("Click to select these objects; Ctrl+click adds them to the selection."));
		const char *overLabel = TI(ICON_FA_FLOPPY_DISK, "Save over");
		place(overLabel);
		ImGui::BeginDisabled(!hasSelection);
		if(ImGui::SmallButton(overLabel)){
			set.objects = current;
			uiWriteSavedSelections(gPawnSavePath);
			Toast(TOAST_SELECTION, _("Saved the selection \"%s\" (%d object(s))"), set.name.c_str(), (int)current.size());
		}
		ImGui::EndDisabled();
		ImGui::SetItemTooltip("%s", _("Replace with the current selection"));
		const char *renameLabel = TI(ICON_FA_PEN, "Rename");
		place(renameLabel);
		if(ImGui::SmallButton(renameLabel)){
			renaming = i;
			snprintf(renameBuf, sizeof(renameBuf), "%s", set.name.c_str());
			focusRename = true;
		}
		const char *deleteLabel = TI(ICON_FA_TRASH, "Delete");
		place(deleteLabel);
		ImGui::PushStyleColor(ImGuiCol_Text, UiSemanticColor(UI_COLOR_ERROR));
		if(ImGui::SmallButton(deleteLabel))
			remove = i;
		ImGui::PopStyleColor();
		ImGui::SetItemTooltip("%s", _("Forget this saved selection (the objects stay)"));
		ImGui::EndChild();
		ImGui::PopStyleVar();
		ImGui::PopStyleColor();
		ImGui::PopID();
	}
	if(remove >= 0){
		Toast(TOAST_SELECTION, _("Deleted the saved selection \"%s\""), gSavedSelections[remove].name.c_str());
		gSavedSelections.erase(gSavedSelections.begin() + remove);
		if(renaming == remove)
			renaming = -1;
		else if(renaming > remove)
			renaming--;	// the sets below moved up one
		uiWriteSavedSelections(gPawnSavePath);
	}
}

static void
uiSavedSelectionsWindow(void)
{
	uiNextPanelSizeConstraints();
	if(ImGui::Begin(LI(ICON_FA_STAR, "Saved selections"), &showSavedSelectionsWindow)){
		uiFitItemsToPanel();
		uiSavedSelectionsPanel();
	}
	ImGui::End();
}

static bool
openPawnMap(const char *path)
{
	if(IsAutosaveChanges(path)){
		// Put together as the whole map it stands for, next to it.
		std::string whole = std::string(path, strrchr(path, '.') - path) + ".pwn", error;
		if(!AutosaveRebuild(path, whole, &error)){
			log("Autosave: %s\n", error.c_str());
			ToastFor(TOAST_SAVE, 5.0f, _("Could not read %s"), pathFilename(path));
			return false;
		}
		if(!openPawnMap(whole.c_str()))
			return false;
		remove(path);
		return true;
	}
	FILE *probe = fopen(path, "rb");
	if(probe == nil){
		ToastFor(TOAST_SAVE, 5.0f, _("Could not open %s"), path);
		removeRecentMap(path);
		saveSaveSettings();
		return false;
	}
	// A streamer map keeps saving as streamer code.
	std::string head;
	char buffer[4096];
	size_t n;
	while((n = fread(buffer, 1, sizeof(buffer), probe)) > 0)
		head.append(buffer, n);
	fclose(probe);
	// Other tools' maps are never written to; Save writes a .pwn next to them.
	bool foreignMap = IsForeignMapFile(path);
	bool textureStudio = isTextureStudioMap(path) || foreignMap;
	// Texture Studio maps use the streamer, as does any CreateDynamic* call
	// (objects, actors, pickups, labels, map icons).
	bool streamer = isTextureStudioMap(path) ||
		(!foreignMap && head.find("CreateDynamic") != std::string::npos);

	finishTransformPanelEdit();
	ResetPawnMap();
	AgentBridgeDocumentReplaced();
	// Their objects are gone: no set may keep pointing at them, even if the
	// new map fails to load.
	gSavedSelections.clear();
	// The server's 0.3.DL / open.mp custom models, before their IDs are read.
	LoadCustomModelsForMap(path, head);
	int skipped = 0;
	int imported = importMapFile(path, &skipped);
	if(foreignMap)
		streamer = LastForeignMapUsesStreamer();
	ClearSelection();
	ResetUndoHistory();
	if(imported < 0){
		// The scene is empty now: it is a new map, never the last one's file,
		// or Save would empty that.
		gPawnSavePath[0] = '\0';
		gPawnLastSavedChangeSeq = GetLatestChangeSeq();
		AutosaveClearBase();
		noteMapOnDisk(gPawnSavePath);
		ToastFor(TOAST_SAVE, 5.0f, _("Could not read %s"), path);
		return false;
	}
	gPawnSaveFormat = streamer ? PAWN_CODE_STREAMER : PAWN_CODE_NATIVE;
	if(!foreignMap){
		int xmlFormat = RestoreMapXMLWorkspace(path);
		if(xmlFormat == PAWN_CODE_NATIVE || xmlFormat == PAWN_CODE_STREAMER)
			gPawnSaveFormat = xmlFormat;
	}
	// Its text keeps the encoding it came in; other tools' maps get the
	// client's Windows-1252.
	if(!foreignMap)
		SetPawnTextEncoding(GetLastImportTextEncoding());
	char autosaveDir[1024];
	bool fromAutosave = getAutosaveDirectory(autosaveDir, sizeof(autosaveDir)) &&
		strncmp(path, autosaveDir, strlen(autosaveDir)) == 0;
	if(fromAutosave){
		// A recovered copy is unsaved work; Save asks where to keep it.
		gPawnSavePath[0] = '\0';
		gPawnLastSavedChangeSeq = GetLatestChangeSeq() - 1;
	}else if(textureStudio){
		// Never write into the .db: Save writes a .pwn next to it, or asks
		// where when one already exists there.
		std::string pwn = std::string(path, strrchr(path, '.') - path) + ".pwn";
		FILE *existing = fopen(pwn.c_str(), "rb");
		if(existing)
			fclose(existing);
		strncpy(gPawnSavePath, existing ? "" : pwn.c_str(), sizeof(gPawnSavePath)-1);
		gPawnSavePath[sizeof(gPawnSavePath)-1] = '\0';
		gPawnLastSavedChangeSeq = GetLatestChangeSeq() - 1;
		addRecentMap(path);
	}else{
		strncpy(gPawnSavePath, path, sizeof(gPawnSavePath)-1);
		gPawnSavePath[sizeof(gPawnSavePath)-1] = '\0';
		gPawnLastSavedChangeSeq = GetLatestChangeSeq();
		addRecentMap(gPawnSavePath);
	}
	saveSaveSettings();
	// Recordings are looked for in this server's npcmodes/recordings.
	RecSetServerHint(path);
	uiLoadSavedSelections(gPawnSavePath[0] ? gPawnSavePath : path);
	noteMapOnDisk(gPawnSavePath);
	if(foreignMap)
		AutosaveClearBase();
	else
		AutosaveSetBase(path);
	ToastFor(TOAST_SAVE, 4.0f, _("Opened %s"), pathFilename(path));
	if(skipped > 0 || !GetLastPawnImportReport().notes.empty()){
		// Say what was left out instead of failing silently.
		strncpy(gOpenReportName, pathFilename(path), sizeof(gOpenReportName)-1);
		gOpenReportName[sizeof(gOpenReportName)-1] = '\0';
		gShowOpenReport = true;
	}
	return true;
}

static void
newPawnMap(void)
{
	finishTransformPanelEdit();
	ResetPawnMap();
	AutosaveClearBase();
	AgentBridgeDocumentReplaced();
	gSavedSelections.clear();
	gPawnSavePath[0] = '\0';
	gPawnLastSavedChangeSeq = GetLatestChangeSeq();
	saveSaveSettings();
	Toast(TOAST_SAVE, _("New map"));
}

// Someone else's multiplayer session: opening or starting a map leaves it,
// rather than replacing everyone's map with this one. Joining starts a new
// map itself while connecting.
static void
leaveJoinedSession(bool connecting)
{
	int session = GetMultiplayerState();
	if(MultiplayerReplacingMap())
		return;	// this map becomes the session's
	if(session == MP_JOINED || (connecting && session == MP_CONNECTING)){
		MultiplayerLeave();
		Toast(TOAST_SAVE, _("Left the multiplayer session"));
	}
}

static void
performMapAction(int action, const char *path)
{
	switch(action){
	case MAP_ACTION_NEW:
		leaveJoinedSession(true);
		newPawnMap();
		break;
	case MAP_ACTION_OPEN: {
		char picked[1024];
		if(path == nil || path[0] == '\0'){
			if(!pickPawnFileDialog(picked, sizeof(picked), false, gPawnSavePath))
				return;
			path = picked;
		}
		// A textdraw file goes to the TextDraw editor, never into the map.
		if(IsTextDrawFile(path)){
			std::string file = path;	// path may be a recent-list entry
			removeRecentMap(file.c_str());
			saveSaveSettings();
			OpenTextDrawFileInEditor(file.c_str());
			return;
		}
		leaveJoinedSession(true);
		if(openPawnMap(path))
			OfferMoveMapTextDraws(path);
		break;
	}
	case MAP_ACTION_QUIT:
		saveSaveSettings();	// remembers the window's place and size
		sk::globals.quit = 1;
		break;
	}
}

// Runs the action now, or after asking about unsaved changes.
static void
quitAfterTextDraws(void)
{
	gTextDrawsAskedBeforeQuit = true;
	requestMapAction(MAP_ACTION_QUIT);
}

static void
requestMapAction(int action, const char *path)
{
 ClientScreensFlush();
 if(action != MAP_ACTION_QUIT) gClientScreensMode = false;	// a new or opened map is there to be seen
 if(action == MAP_ACTION_QUIT) PawnEditorFlushDraft();
 else if(InPawnIdeMode() && !path){
  PawnEditorRequest(action == MAP_ACTION_NEW ? PAWN_EDITOR_NEW : PAWN_EDITOR_OPEN);
  return;
 }
	// The textdraw file is asked about first, then the map.
	if(action == MAP_ACTION_QUIT && !gTextDrawsAskedBeforeQuit && TextDrawFileHasUnsavedChanges()){
		RequestTextDrawFileClose(quitAfterTextDraws);
		return;
	}
	// Then the path nodes, which are files of their own.
	if(action == MAP_ACTION_QUIT && !gNodesAskedBeforeQuit && SAPaths::HasDirtyAreas()){
		gOpenUnsavedNodesPrompt = true;
		return;
	}
	gTextDrawsAskedBeforeQuit = gNodesAskedBeforeQuit = false;
	// The file is picked before the map is asked about: a textdraw file
	// leaves the map as it is.
	char picked[1024];
	if(action == MAP_ACTION_OPEN && (path == nil || path[0] == '\0') && mapHasUnsavedChanges()){
		if(!pickPawnFileDialog(picked, sizeof(picked), false, gPawnSavePath))
			return;
		path = picked;
	}
	// Opening a textdraw file leaves the map as it is: nothing to ask about it.
	if(action == MAP_ACTION_OPEN && path && path[0] && IsTextDrawFile(path)){
		performMapAction(action, path);
		return;
	}
	if(!mapHasUnsavedChanges()){
		performMapAction(action, path);
		return;
	}
	gPendingMapAction = action;
	strncpy(gPendingMapPath, path ? path : "", sizeof(gPendingMapPath)-1);
	gPendingMapPath[sizeof(gPendingMapPath)-1] = '\0';
	gOpenUnsavedMapPrompt = true;
}

void
HandleMapFileDrop(const char *path)
{
	if(path && path[0] && isSA())
		requestMapAction(MAP_ACTION_OPEN, path);
}

static void
continuePendingMapAction(void)
{
	int action = gPendingMapAction;
	gPendingMapAction = MAP_ACTION_NONE;
	gContinueMapActionAfterSave = false;
	char path[1024];
	strncpy(path, gPendingMapPath, sizeof(path));
	performMapAction(action, path);
}

// The point in pasted text: "x, y, z", "x y z", with an angle after it, or a
// Pawn call such as SetPlayerPos(playerid, x, y, z). In a call, a leading
// whole number (a model or skin id) is skipped when more numbers follow, as in
// CreateObject(1634, x, y, z, ...). False without three numbers.
static bool
ParseCoordinates(const char *text, rw::V3d *out)
{
	bool call = false;
	if(const char *open = strchr(text, '(')){
		const char *p = text;
		while(*p == ' ' || *p == '\t') p++;
		call = p < open && (isalpha((unsigned char)*p) || *p == '_');
		if(call)
			text = open + 1;
	}
	float values[16];
	bool whole[16];
	int n = 0;
	for(const char *p = text; *p && n < 16; ){
		if(call && *p == ')')
			break;
		// Skip names, digits and all, such as playerid2.
		if(isalpha((unsigned char)*p) || *p == '_'){
			while(isalnum((unsigned char)*p) || *p == '_') p++;
			continue;
		}
		char *end;
		float v = strtof(p, &end);
		if(end == p || !(isdigit((unsigned char)*p) || *p == '-' || *p == '+' || *p == '.')){
			p++;
			continue;
		}
		whole[n] = strcspn(p, ".eE") >= (size_t)(end - p);
		values[n++] = v;
		p = end;
		if(*p == 'f' || *p == 'F') p++;
	}
	int first = call && n >= 4 && whole[0] ? 1 : 0;
	if(n - first < 3)
		return false;
	*out = { values[first], values[first + 1], values[first + 2] };
	return true;
}

static bool gOpenGoToCoordinates;

static void
uiCopyCameraPosition(void)
{
	char text[96];
	snprintf(text, sizeof(text), "%.4f, %.4f, %.4f",
		TheCamera.m_position.x, TheCamera.m_position.y, TheCamera.m_position.z);
	SetEditorClipboardText(text);
	Toast(TOAST_COPY_PASTE, _("Copied the camera position: %s"), text);
}

// The map's named areas (info.zon), each once: the biggest box that has the
// name, and its middle.
struct UiPlace { std::string name; rw::V3d middle; float area; };

static std::vector<UiPlace>&
uiPlaces(void)
{
	static std::vector<UiPlace> places;
	static int builtFrom = -1;
	int count = Zones::GetNumNavigZones();
	if(builtFrom == count)
		return places;
	builtFrom = count;
	places.clear();
	std::unordered_map<std::string, size_t> byName;
	for(int i = 0; i < count; i++){
		const char *key = Zones::GetNavigZoneText(i);
		const char *text = GxtLookup(key);
		std::string name = text && text[0] ? text : key;
		if(name.empty())
			continue;
		rw::V3d min, max;
		Zones::GetNavigZoneBox(i, &min, &max);
		float area = (max.x - min.x) * (max.y - min.y);
		rw::V3d middle = { (min.x + max.x) * 0.5f, (min.y + max.y) * 0.5f, 0.0f };
		auto it = byName.find(name);
		if(it == byName.end()){
			byName[name] = places.size();
			places.push_back({ name, middle, area });
		}else if(area > places[it->second].area)
			places[it->second] = { name, middle, area };
	}
	std::sort(places.begin(), places.end(), [](const UiPlace &a, const UiPlace &b){
		return rw::strcmp_ci(a.name.c_str(), b.name.c_str()) < 0;
	});
	return places;
}

static void
uiGoToPoint(rw::V3d point, float distance)
{
	TheCamera.setTarget(point);
	TheCamera.setDistanceFromTarget(distance);
	Toast(TOAST_SELECTION, _("Camera at %.2f, %.2f, %.2f"), point.x, point.y, point.z);
}

// A workspace's open.mp server download (the start screen's Create
// workspace) has finished: say so, whatever is on screen by then.
static void
uiServerDownloadToast(void)
{
	// Test in game reports its own.
	if(ServerDownloadOwner() != SERVER_DOWNLOAD_FOR_WORKSPACE)
		return;
	std::string dir, message;
	int state = ServerDownloadStatus(&dir, &message, nil);
	if(state == SERVER_DOWNLOAD_DONE)
		Toast(TOAST_SAVE, _("The open.mp server (%s) is in %s."), message.c_str(), dir.c_str());
	else if(state == SERVER_DOWNLOAD_FAILED)
		Toast(TOAST_SAVE, _("Could not download the open.mp server: %s"), message.c_str());
	else
		return;
	ServerDownloadAcknowledge();
}

// A view change only: nothing goes on the undo stack.
static void
uiGoToCoordinatesPopup(void)
{
	static char text[512];
	static bool bad;
	if(gOpenGoToCoordinates){
		ImGui::OpenPopup(L("Go to Coordinates"));
		gOpenGoToCoordinates = false;
		bad = false;
	}
	if(!ImGui::BeginPopupModal(L("Go to Coordinates"), nil, ImGuiWindowFlags_AlwaysAutoResize))
		return;
	ImGui::TextDisabled("%s", _("Paste a position: x, y, z (an angle after it is fine) or a SetPlayerPos line."));
	if(ImGui::IsWindowAppearing())
		ImGui::SetKeyboardFocusHere();
	ImGui::SetNextItemWidth(-FLT_MIN);
	bool go = ImGui::InputText("##coordinates", text, sizeof(text), ImGuiInputTextFlags_EnterReturnsTrue);
	if(bad)
		ImGui::TextColored(UiSemanticColor(UI_COLOR_ERROR), _("That has no x, y and z in it."));

	// Or a place by name.
	std::vector<UiPlace> &places = uiPlaces();
	static char placeFilter[64];
	if(!places.empty()){
		ImGui::Spacing();
		ImGui::TextDisabled("%s", _("Places"));
		ImGui::SetNextItemWidth(-FLT_MIN);
		ImGui::InputTextWithHint("##place_filter", _("search"), placeFilter, sizeof(placeFilter));
		if(ImGui::BeginListBox("##places", ImVec2(ImGui::GetFontSize() * 24.0f, ImGui::GetTextLineHeightWithSpacing() * 8.0f))){
			for(const UiPlace &place : places){
				if(placeFilter[0] && !ImStristr(place.name.c_str(), nil, placeFilter, nil))
					continue;
				if(ImGui::Selectable(place.name.c_str())){
					rw::V3d point = place.middle, ground;
					point.z = GetGroundPlacementSurface(point, &ground) ? ground.z : 20.0f;
					uiGoToPoint(point, 150.0f);
					ImGui::CloseCurrentPopup();
				}
			}
			ImGui::EndListBox();
		}
	}
	uiDialogButtonsStart(2);
	if(uiDialogSecondary(_("Cancel")) || ImGui::IsKeyPressed(ImGuiKey_Escape))
		ImGui::CloseCurrentPopup();
	ImGui::SameLine();
	go |= uiDialogPrimary(_("Go"));
	if(go){
		rw::V3d point;
		if(ParseCoordinates(text, &point)){
			uiGoToPoint(point, 25.0f);
			ImGui::CloseCurrentPopup();
		}else
			bad = true;
	}
	ImGui::EndPopup();
}

static void
uiUnsavedNodesPopup(void)
{
	char title[128];
	snprintf(title, sizeof(title), "%s###quit_nodes", _("Discard node changes?"));
	if(gOpenUnsavedNodesPrompt){
		ImGui::OpenPopup(title);
		gOpenUnsavedNodesPrompt = false;
	}
	if(!ImGui::BeginPopupModal(title, nil, ImGuiWindowFlags_AlwaysAutoResize))
		return;
	ImGui::Text(_("Changed files not saved: %d"), SAPaths::GetDirtyAreaCount());
	uiDialogButtonsStart(2);
	if(uiDialogSecondary(_("Cancel")) || ImGui::IsKeyPressed(ImGuiKey_Escape)){
		gTextDrawsAskedBeforeQuit = false;
		ImGui::CloseCurrentPopup();
	}
	ImGui::SameLine();
	if(uiDialogSecondary(_("Don't Save"))){
		ImGui::CloseCurrentPopup();
		gTextDrawsAskedBeforeQuit = gNodesAskedBeforeQuit = true;
		requestMapAction(MAP_ACTION_QUIT);
	}
	ImGui::EndPopup();
}

static void
uiUnsavedMapPopup(void)
{
	if(gOpenUnsavedMapPrompt){
		ImGui::OpenPopup(L("Unsaved changes"));
		gOpenUnsavedMapPrompt = false;
	}
	if(!ImGui::BeginPopupModal(L("Unsaved changes"), nil, ImGuiWindowFlags_AlwaysAutoResize))
		return;
	ImGui::Text(_("Save changes to %s?"), currentMapName());
	ImGui::TextDisabled(_("Your changes are lost if you don't save them."));
	uiDialogButtonsStart(3);
	if(uiDialogSecondary(_("Cancel")) || ImGui::IsKeyPressed(ImGuiKey_Escape)){
		gPendingMapAction = MAP_ACTION_NONE;
		ImGui::CloseCurrentPopup();
	}
	ImGui::SameLine();
	if(uiDialogSecondary(_("Don't Save"))){
		ImGui::CloseCurrentPopup();
		continuePendingMapAction();
	}
	ImGui::SameLine();
	if(uiDialogPrimary(_("Save"))){
		ImGui::CloseCurrentPopup();
		gContinueMapActionAfterSave = true;
		if(gPawnSavePath[0] == '\0')
			gOpenSavePawnAs = true;	// continues once the file is written
		else if(savePawnMap())
			;	// savePawnMap continues the pending action
		else
			gContinueMapActionAfterSave = false;
	}
	ImGui::EndPopup();
}

static void
uiMapChangedOnDiskPopup(void)
{
	if(gOpenMapChangedOnDiskPrompt){
		ImGui::OpenPopup(L("Map changed on disk"));
		gOpenMapChangedOnDiskPrompt = false;
	}
	if(!ImGui::BeginPopupModal(L("Map changed on disk"), nil, ImGuiWindowFlags_AlwaysAutoResize))
		return;
	ImGui::Text(_("%s was changed outside Haumea since it was opened."), currentMapName());
	ImGui::TextDisabled(_("Saving now replaces those changes with the map as it is here."));
	uiDialogButtonsStart(3);
	if(uiDialogSecondary(_("Cancel")) || ImGui::IsKeyPressed(ImGuiKey_Escape)){
		gContinueMapActionAfterSave = false;
		ImGui::CloseCurrentPopup();
	}
	ImGui::SameLine();
	if(uiDialogSecondary(_("Reload from disk"))){
		ImGui::CloseCurrentPopup();
		gContinueMapActionAfterSave = false;
		char path[sizeof(gPawnSavePath)];
		snprintf(path, sizeof(path), "%s", gPawnSavePath);
		// What is here goes to an autosave first: File > Recover Autosave.
		AutosaveBeforeDiscard();
		openPawnMap(path);
	}
	ImGui::SameLine();
	if(uiDialogPrimary(_("Overwrite"))){
		ImGui::CloseCurrentPopup();
		gOverwriteChangedMap = true;
		savePawnMap();
	}
	ImGui::EndPopup();
}

// Every few seconds: a map rewritten on disk by something else is opened
// again when nothing here is unsaved (so a later save can't bring old
// content back); otherwise the user is told once, and Save asks.
static void
mapDiskWatchTick(void)
{
	static time_t last;
	time_t now = time(nil);
	if(now - last < 2)
		return;
	last = now;
	if(!mapChangedOnDisk())
		return;
	// In a session the map is everyone's: only say so.
	bool shared = GetMultiplayerState() != MP_OFF;
	if(!mapHasUnsavedChanges() && !shared && !AgentBridgeSessionActive()){
		char path[sizeof(gPawnSavePath)];
		snprintf(path, sizeof(path), "%s", gPawnSavePath);
		if(openPawnMap(path))
			ToastFor(TOAST_SAVE, 6.0f, _("%s changed on disk and was opened again"), pathFilename(path));
		return;
	}
	if(!gMapChangedOnDiskWarned){
		gMapChangedOnDiskWarned = true;
		ToastFor(TOAST_SAVE, 10.0f, _("%s changed on disk outside Haumea: saving will ask before replacing it"),
			currentMapName());
	}
}

#ifdef LIBRW_GLFW
static void
onWindowCloseRequested(GLFWwindow *window)
{
 PawnEditorFlushDraft();
	if(!mapHasUnsavedChanges() && !TextDrawFileHasUnsavedChanges() && !SAPaths::HasDirtyAreas())
		return;
	glfwSetWindowShouldClose(window, GLFW_FALSE);
	gWindowCloseRequested = true;
}
#endif

static void
updateMapWindowTitle(void)
{
	char title[1200];
	const char *workspace = GetWorkspaceDir();
	if(workspace[0])
		snprintf(title, sizeof(title), "%s%s - %s - Haumea Studio", mapHasUnsavedChanges() ? "* " : "",
			currentMapName(), pathFilename(workspace));
	else
		snprintf(title, sizeof(title), "%s%s - Haumea Studio", mapHasUnsavedChanges() ? "* " : "",
			currentMapName());
	if(gWindowTitle == title)
		return;
	gWindowTitle = title;
#ifdef LIBRW_GLFW
	if(GLFWwindow *window = glfwGetCurrentContext()){
		static bool closeHookInstalled;
		if(!closeHookInstalled){
			glfwSetWindowCloseCallback(window, onWindowCloseRequested);
			closeHookInstalled = true;
		}
		glfwSetWindowTitle(window, title);
	}
#endif
}

static bool
savePawnMap(void)
{
	if(!isSA()){
		Toast(TOAST_SAVE, _("Pawn map saving is only supported for GTA San Andreas"));
		return false;
	}
	if(gPawnSavePath[0] == '\0'){
		// Untitled: ask where to save it first.
		gOpenSavePawnAs = true;
		return false;
	}
	char outputPath[1024];
	if(!pawnPathWithExtension(gPawnSavePath, outputPath, sizeof(outputPath))){
		Toast(TOAST_SAVE, _("Invalid or too long Pawn map path"));
		return false;
	}
	// Something else rewrote the file since it was opened: saving would
	// put back what that took out (and drop what it added). Ask first.
	if(strcmp(outputPath, gPawnSavePath) == 0 && mapChangedOnDisk() && !gOverwriteChangedMap){
		gOpenMapChangedOnDiskPrompt = true;
		return false;
	}
	gOverwriteChangedMap = false;
	int skipped = 0;
	int saved = ExportPawnCode(outputPath, (PawnCodeFormat)gPawnSaveFormat, false, &skipped);
	if(saved < 0){
		Toast(TOAST_SAVE, _("Failed to save Pawn map"));
		return false;
	}
	noteMapOnDisk(outputPath);
	AutosaveSetBase(outputPath);
	strncpy(gPawnSavePath, outputPath, sizeof(gPawnSavePath)-1);
	gPawnSavePath[sizeof(gPawnSavePath)-1] = '\0';
	gPawnLastSavedChangeSeq = GetLatestChangeSeq();
	gGettingStarted |= GS_SAVE;
	addRecentMap(gPawnSavePath);
	saveSaveSettings();
	uiWriteSavedSelections(gPawnSavePath);	// the save gave new objects their document ids
	MultiplayerMapSaved(gPawnSavePath);	// a session's server that keeps maps gets it too
	Toast(TOAST_SAVE, skipped > 0 ? _("Saved %s: %d object operation(s) (some unsupported objects skipped)") :
	      _("Saved %s: %d object operation(s)"), pathFilename(gPawnSavePath), saved);
	uiMapCheckBefore("saving");
	if(gContinueMapActionAfterSave)
		continuePendingMapAction();
	return true;
}

// Whether saving to path replaces a file other than the open one.
bool
SaveReplacesOtherFile(const char *path, const char *open)
{
	struct stat st, now;
	if(path[0] == '\0' || strcmp(path, open) == 0 || stat(path, &st) != 0)
		return false;
#ifndef _WIN32
	if(open[0] && stat(open, &now) == 0 && st.st_dev == now.st_dev && st.st_ino == now.st_ino)
		return false;
#else
	(void)now;
#endif
	return true;
}

static void
uiSavePawnAsPopup(void)
{
	static std::string replaceAgreed;	// the path the system's own dialog asked about
	static char path[1024];
	static int format = PAWN_CODE_NATIVE;
	static int encoding = PAWN_TEXT_CP1252;

	if(gOpenSavePawnAs){
		std::string maps = workspaceMapsDir();
		if(gPawnSavePath[0] != '\0')
			strncpy(path, gPawnSavePath, sizeof(path)-1);
		else if(!maps.empty())
			snprintf(path, sizeof(path), "%s/map.pwn", maps.c_str());
		else if(!GetUserDocumentsPath(path, sizeof(path), "map.pwn"))	// Documents/Haumea Studio
			path[0] = '\0';
		path[sizeof(path)-1] = '\0';
		format = gPawnSaveFormat;
		encoding = GetPawnTextEncoding();
		gShowSavePawnAs = true;
		gOpenSavePawnAs = false;
		replaceAgreed.clear();
		ImGui::SetNextWindowFocus();
	}

	if(BeginEditorDialog(L("Save Pawn Map As"), &gShowSavePawnAs)){
		// The path with a browse button at its end; what is saved in its tooltip.
		ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - std::min(ImGui::GetFontSize() * 9.4f,
			ImGui::GetContentRegionAvail().x * 0.42f) - ImGui::GetFrameHeight() - ImGui::GetStyle().ItemSpacing.x);
		UiInputText(_("Path"), path, sizeof(path));
		ImGui::SetItemTooltip("%s\n%s", _("Save the map as Pawn source. It holds every placed object and only the changed or removed GTA world objects, and Haumea opens it again as the map."),
			_("Use an absolute path, or a path relative to the editor's working directory."));
		ImGui::SameLine();
		bool browse = ImGui::Button(ICON_FA_FOLDER_OPEN "##browse", ImVec2(ImGui::GetFrameHeight(), 0));
		ImGui::SetItemTooltip("%s", _("Browse..."));
		if(browse){
			char picked[1024];
			if(pickPawnFileDialog(picked, sizeof(picked), true, path)){
				strncpy(path, picked, sizeof(path)-1);
				path[sizeof(path)-1] = '\0';
				replaceAgreed = path;
			}
		}
		char formatId[64];
		UiFieldLabel(_("Code"), formatId, sizeof(formatId));
		ImGui::RadioButton(_("Native CreateObject"), &format, PAWN_CODE_NATIVE);
		ImGui::SameLine();
		ImGui::RadioButton(_("Streamer CreateDynamicObject"), &format, PAWN_CODE_STREAMER);
		char encodingId[64];
		UiFieldLabel(_("Text"), encodingId, sizeof(encodingId));
		ImGui::RadioButton("Windows-1252##textenc", &encoding, PAWN_TEXT_CP1252);
		ImGui::SetItemTooltip(_("Text encoding of labels, material text, textdraws and notes.\n"
			"SA-MP and open.mp clients draw text as Windows-1252, as pawno writes it."));
		ImGui::SameLine();
		ImGui::RadioButton("UTF-8##textenc", &encoding, PAWN_TEXT_UTF8);
		ImGui::SetItemTooltip(_("Only for a server whose players' clients draw UTF-8 text:\n"
			"the standard SA-MP and open.mp clients show accents garbled."));
		char target[1024];
		bool replaces = replaceAgreed != path && pawnPathWithExtension(path, target, sizeof(target)) &&
			SaveReplacesOtherFile(target, gPawnSavePath) && !IsTextDrawFile(target);	// that one is refused
		if(replaces)
			uiStatusLine(false, _("This file already exists. Saving replaces it."));
		uiDialogButtonsStart(2);
		if(uiDialogSecondary(_("Cancel")))
			gShowSavePawnAs = false;
		ImGui::SameLine();
		if(uiDialogPrimary(replaces ? _("Overwrite") : _("Save")) && path[0] != '\0'){
			char oldPath[sizeof(gPawnSavePath)];
			strncpy(oldPath, gPawnSavePath, sizeof(oldPath)-1);
			oldPath[sizeof(oldPath)-1] = '\0';
			int oldFormat = gPawnSaveFormat;
			PawnTextEncoding oldEncoding = GetPawnTextEncoding();
			strncpy(gPawnSavePath, path, sizeof(gPawnSavePath)-1);
			gPawnSavePath[sizeof(gPawnSavePath)-1] = '\0';
			gPawnSaveFormat = format;
			SetPawnTextEncoding((PawnTextEncoding)encoding);
			if(savePawnMap())
				gShowSavePawnAs = false;
			else{
				strncpy(gPawnSavePath, oldPath, sizeof(gPawnSavePath)-1);
				gPawnSavePath[sizeof(gPawnSavePath)-1] = '\0';
				gPawnSaveFormat = oldFormat;
				SetPawnTextEncoding(oldEncoding);
			}
		}
		EndEditorDialog();
	}
	// Closing the dialog without saving also cancels a pending New/Open/Quit.
	if(!gShowSavePawnAs && gContinueMapActionAfterSave && mapHasUnsavedChanges()){
		gContinueMapActionAfterSave = false;
		gPendingMapAction = MAP_ACTION_NONE;
	}
}

// File > Export as Pawn's write: centred moves what is exported around the
// origin for the write (the middle, at the lowest point) and straight back,
// with nothing marked changed. *centre says where that was.
int
ExportPawnCodeCentred(const char *path, int format, bool selectedOnly, bool centred, int *numSkipped,
	rw::V3d *centre, bool *wasCentred)
{
	struct Moved { ObjectInst *inst; rw::V3d pos; bool dirty; };
	std::vector<Moved> moved;
	rw::V3d middle = { 0.0f, 0.0f, 0.0f };
	if(centred){
		rw::V3d lo = { 1e30f, 1e30f, 1e30f }, hi = { -1e30f, -1e30f, -1e30f };
		for(CPtrNode *p = instances.first; p; p = p->next){
			ObjectInst *inst = (ObjectInst*)p->item;
			if(inst == nil || inst->m_isDeleted || IsPawnWorldObject(inst) || !PawnObjectNeedsExport(inst) ||
			   (selectedOnly && !inst->m_selected))
				continue;
			moved.push_back({ inst, inst->m_translation, inst->m_isDirty });
			lo.x = min(lo.x, inst->m_translation.x); hi.x = max(hi.x, inst->m_translation.x);
			lo.y = min(lo.y, inst->m_translation.y); hi.y = max(hi.y, inst->m_translation.y);
			lo.z = min(lo.z, inst->m_translation.z);
		}
		if(!moved.empty())
			middle = rw::makeV3d((lo.x + hi.x)*0.5f, (lo.y + hi.y)*0.5f, lo.z);
		for(Moved &m : moved){
			m.inst->m_translation = sub(m.pos, middle);
			m.inst->UpdateMatrix();
		}
	}
	int exported = ExportPawnCode(path, (PawnCodeFormat)format, selectedOnly, numSkipped);
	for(Moved &m : moved){
		m.inst->m_translation = m.pos;
		m.inst->UpdateMatrix();
		m.inst->m_isDirty = m.dirty;
	}
	if(centre) *centre = middle;
	if(wasCentred) *wasCentred = !moved.empty();
	return exported;
}

// ---- For Namaka (agentbridge.cpp) ----
static bool uiIsDirectory(const std::string &path);
static bool finalizeCustomImport(void);

// File > Import custom model without the dialog: dff and txd (a col is
// optional; without one it is made from the model) under objectId (-1: the
// suggested free id), with the IDE's draw distance and flags. Spawns one at the
// placement point like the dialog. Returns the id, or -1 with *error.
int
CustomImportModel(const char *dff, const char *txd, const char *col, int objectId, const char *modelName,
	const char *txdName, float drawDist, int ideFlags, std::string *error)
{
	resetCustomImportState();
	setCustomImportDffPath(dff);
	if(txd && txd[0])
		setCustomImportTxdPath(txd);
	if(col && col[0])
		setCustomImportColPath(col);
	if(objectId >= 0)
		gCustomImport.objectId = objectId;
	if(modelName && modelName[0])
		snprintf(gCustomImport.modelName, sizeof(gCustomImport.modelName), "%s", modelName);
	if(txdName && txdName[0])
		snprintf(gCustomImport.txdName, sizeof(gCustomImport.txdName), "%s", txdName);
	if(drawDist > 0.0f)
		gCustomImport.drawDist = drawDist;
	gCustomImport.previewObj.m_drawDist[0] = gCustomImport.drawDist;
	if(ideFlags > 0)
		gCustomImport.previewObj.SetFlags(ideFlags);
	int id = gCustomImport.objectId;
	bool ok = gCustomImport.dffSource[0] && gCustomImport.txdSource[0];
	if(!ok)
		*error = "a .dff and a .txd are needed";
	else if(!(ok = finalizeCustomImport()))
		*error = gCustomImport.error;
	else if(gCustomImport.warning[0])
		*error = gCustomImport.warning;	// imported: only a warning
	gCustomImport.active = false;
	return ok ? id : -1;
}

int
SuggestCustomImportId(void)
{
	return findSuggestedCustomImportId();
}

std::vector<std::string>
GetRecentMapList(void)
{
	std::vector<std::string> maps;
	for(int i = 0; i < gNumRecentMaps; i++)
		maps.push_back(gRecentMaps[i]);
	return maps;
}

std::vector<std::string>
GetAutosaveList(void)
{
	std::vector<std::string> files;
	listAutosaves(files);
	return files;
}

// Where Object Info's "Save haumea_races.inc to the workspace" writes: the
// workspace's qawno/include, or pawno/include; "" without either.
std::string
WorkspaceRacesIncludePath(void)
{
	std::string include = WorkspacePath("qawno/include");
	if(include.empty() || !uiIsDirectory(include))
		include = WorkspacePath("pawno/include");
	if(include.empty() || !uiIsDirectory(include))
		return "";
	return include + "/haumea_races.inc";
}

// Help > Reload Game Files: Haumea starts again and reads the game from disk.
bool
ReloadGameFiles(void)
{
	finishTransformPanelEdit();
	return RestartHaumea();
}

bool
EditorHasUnsavedChanges(void)
{
	return mapHasUnsavedChanges();
}

static void
uiExportPawnPopup(void)
{
	static char pawnName[128] = "map_objects";

	if(gOpenExportPawn){
		gShowExportPawn = true;
		gOpenExportPawn = false;
		pawnName[0] = '\0';
		gPawnExportFormat = PAWN_CODE_NATIVE;
		gPawnExportSelectionOnly = true;
		ImGui::SetNextWindowFocus();
	}

	if(BeginEditorDialog(L("Export Pawn Code"), &gShowExportPawn)){
		ImGui::TextDisabled("%s", _("Export open.mp Pawn object code"));
		UiInputText(_("Name"), pawnName, sizeof(pawnName));
		char formatId[64];
		UiFieldLabel(_("Code"), formatId, sizeof(formatId));
		ImGui::RadioButton(_("Native CreateObject"), &gPawnExportFormat, PAWN_CODE_NATIVE);
		ImGui::SetItemTooltip("%s", _("Native CreateObject is global and has no interior parameter."));
		ImGui::SameLine();
		ImGui::RadioButton(_("Streamer CreateDynamicObject"), &gPawnExportFormat, PAWN_CODE_STREAMER);
		ImGui::SetItemTooltip("%s", _("Streamer objects use world -1 and preserve positive editor interiors."));
		UiCheckbox(_("Selection only"), &gPawnExportSelectionOnly);
		UiCheckbox(_("Centered"), &gPawnExportCentered);
		ImGui::SetItemTooltip("%s", _("Write coordinates relative to the export's centre (its lowest point for height),\n"
			"so the code can be placed anywhere by adding a position. Removed GTA buildings keep their real coordinates."));

		int worldObjects = 0;
		int selectedObjects = 0;
		int unchangedWorldObjects = 0;
		for(CPtrNode *p = selection.first; p; p = p->next){
			ObjectInst *inst = (ObjectInst*)p->item;
			if(inst && !inst->m_isDeleted && PawnObjectNeedsExport(inst)){
				selectedObjects++;
				if(IsPawnWorldObject(inst)) worldObjects++;
			}else if(inst && !inst->m_isDeleted && IsPawnWorldObject(inst)){
				unchangedWorldObjects++;
			}
		}
		int totalObjects = 0;
		int totalWorldObjects = 0;
		int totalUnchangedWorldObjects = 0;
		for(CPtrNode *p = instances.first; p; p = p->next){
			ObjectInst *inst = (ObjectInst*)p->item;
			if(inst == nil)
				continue;
			if(PawnObjectNeedsExport(inst)){
				totalObjects++;
				if(IsPawnWorldObject(inst))
					totalWorldObjects++;
			}else if(!inst->m_isDeleted && IsPawnWorldObject(inst)){
				totalUnchangedWorldObjects++;
			}
		}
		int deletedWorldObjects = 0;
		for(CPtrNode *p = instances.first; p; p = p->next){
			ObjectInst *inst = (ObjectInst*)p->item;
			if(inst && inst->m_isDeleted && IsPawnWorldObject(inst) && PawnObjectNeedsExport(inst))
				deletedWorldObjects++;
		}
		int exportableSelection = selectedObjects + deletedWorldObjects;
		int exportCount = gPawnExportSelectionOnly ? exportableSelection : totalObjects;
		char exportSet[160];
		snprintf(exportSet, sizeof(exportSet), gPawnExportSelectionOnly ? _("Export set: %d object(s) (selection + deleted world objects)") :
			_("Export set: %d object(s) (whole scene)"), exportCount);
		ImGui::Spacing();
		ImGui::TextUnformatted(exportSet);
		int exportWorldObjects = gPawnExportSelectionOnly ?
			worldObjects + deletedWorldObjects : totalWorldObjects;
		int omittedWorldObjects = gPawnExportSelectionOnly ?
			unchangedWorldObjects : totalUnchangedWorldObjects;
		ImGui::PushStyleColor(ImGuiCol_Text, UiSemanticColor(UI_COLOR_WARNING));
		if(exportWorldObjects > 0)
			ImGui::TextWrapped(_("%d changed world object(s) will be removed per player with RemoveBuildingForPlayer and recreated by the exported Pawn code when they are not deleted."), exportWorldObjects);
		else if(omittedWorldObjects > 0)
			ImGui::TextWrapped(_("%d world object(s) in this export scope are unchanged and will be omitted. Move, rotate, edit, or delete one if it should become a Pawn change."), omittedWorldObjects);
		else
			ImGui::TextWrapped(_("Unchanged world objects are omitted. Changed or deleted world objects are exported as RemoveBuildingForPlayer plus scripted object calls."));
		ImGui::PopStyleColor();

		char exportDir[1024];
		char exportPath[1024];
		char filename[256];
		bool validName = pawnExportNameValid(pawnName);
		bool havePath = validName && GetHaumeaDataPath(exportDir, sizeof(exportDir), "pawn-exports");
		if(validName && havePath){
			const char *suffix = pathHasExtensionCi(pawnName, ".pwn") ? "" : ".pwn";
			if(snprintf(filename, sizeof(filename), "%s%s", pawnName, suffix) >= (int)sizeof(filename) ||
			   !BuildPath(exportPath, sizeof(exportPath), exportDir, filename))
				havePath = false;
		}
		if(havePath)
			UiInfoRow(_("Output"), exportPath);

		bool canExport = validName && havePath && (!gPawnExportSelectionOnly || exportableSelection > 0);
		uiDialogButtonsStart(2);
		if(uiDialogSecondary(_("Cancel")))
			gShowExportPawn = false;
		ImGui::SameLine();
		ImGui::BeginDisabled(!canExport);
		bool doExport = uiDialogPrimary(_("Export"));
		ImGui::EndDisabled();
		if(doExport && canExport){
			int skipped = 0;
			rw::V3d centre = { 0.0f, 0.0f, 0.0f };
			bool centred = false;
			int exported = ExportPawnCodeCentred(exportPath, gPawnExportFormat, gPawnExportSelectionOnly,
				gPawnExportCentered, &skipped, &centre, &centred);
			if(exported > 0 && centred)
				Toast(TOAST_SAVE, _("Coordinates are relative to %.2f, %.2f, %.2f"), centre.x, centre.y, centre.z);
			if(exported > 0){
				Toast(TOAST_SAVE, skipped > 0 ? _("Exported %d Pawn object(s) (some skipped) to %s") :
				      _("Exported %d Pawn object(s) to %s"), exported, exportPath);
				gShowExportPawn = false;
			}else if(exported == 0){
				Toast(TOAST_SAVE, _("No exportable objects found"));
			}else
				Toast(TOAST_SAVE, _("Failed to export Pawn code"));
		}

		EndEditorDialog();
	}
}

// Explains an import result in plain words, including why anything was left out.
static void
uiPawnImportReport(const PawnImportReport &report)
{
	if(report.placed > 0 || report.removed > 0)
		ImGui::TextColored(UiSemanticColor(UI_COLOR_SUCCESS), _("Added %d object(s) and %d removed building(s)."),
			report.placed, report.removed);
	else
		ImGui::TextColored(UiSemanticColor(UI_COLOR_ERROR), _("Nothing was imported."));
	if(report.unknownModelObjects > 0){
		std::string ids;
		for(size_t i = 0; i < report.unknownModels.size() && i < 12; i++){
			if(i) ids += ", ";
			ids += std::to_string(report.unknownModels[i]);
		}
		if(report.unknownModels.size() > 12)
			ids += ", ...";
		ImGui::TextWrapped(_("%d object(s) use models the editor does not have (%s). Models "
			"from other mods are not available."), report.unknownModelObjects, ids.c_str());
	}
	if(report.unreadableCalls > 0)
		ImGui::TextWrapped(_("%d call(s) were skipped because their position, model or handle is not a "
			"plain value (for example a formula or a variable that holds coordinates)."), report.unreadableCalls);
	if(report.unmatchedRemovals > 0)
		ImGui::TextWrapped(_("%d RemoveBuildingForPlayer line(s) did not match a GTA building at that spot."),
			report.unmatchedRemovals);
	if(report.unresolvedLinks > 0)
		ImGui::TextWrapped(_("%d material, attachment or interior line(s) referred to objects that were "
			"skipped."), report.unresolvedLinks);
	if(!report.notes.empty()){
		ImGui::TextWrapped(_("Left out because SA-MP has no equivalent:"));
		for(size_t i = 0; i < report.notes.size(); i++)
			ImGui::BulletText("%s", report.notes[i].c_str());
	}
}

static void
uiOpenReportWindow(void)
{
	if(!gShowOpenReport)
		return;
	ImGuiIO &io = ImGui::GetIO();
	// A note in the lower corner of the 3D view, not a box in the middle of it:
	// the map is open and usable, this only says what was left out.
	ImGuiViewport *vp = ImGui::GetMainViewport();
	ImGui::SetNextWindowPos(ImVec2(vp->WorkPos.x + vp->WorkSize.x * 0.5f, vp->WorkPos.y + vp->WorkSize.y - ImGui::GetFontSize()),
		ImGuiCond_Appearing, ImVec2(0.5f, 1.0f));
	ImGui::SetNextWindowSize(ImVec2(ImGui::GetFontSize() * 28.0f, 0.0f), ImGuiCond_Appearing);
	(void)io;
	char title[320];
	snprintf(title, sizeof(title), _("Opened %s"), gOpenReportName);
	strncat(title, "###open_report", sizeof(title) - strlen(title) - 1);
	if(ImGui::Begin(title, &gShowOpenReport, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoDocking |
		ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing)){
		uiPawnImportReport(GetLastPawnImportReport());
		// Models from the old modloader/Haumea import can become custom models.
		std::vector<int> legacy;
		if(FindLegacyImports(GetLastPawnImportReport().unknownModels, legacy) > 0){
			ImGui::Spacing();
			ImGui::TextWrapped(_("%d of those models were imported into the game's modloader/Haumea folder, "
				"which SA-MP players don't have. They can become custom models in the server's "
				"models folder."), (int)legacy.size());
			if(ImGui::Button(_("Move them to the server's models folder"))){
				std::string err;
				const char *map = GetCustomModelsMapPath();
				std::string mapPath = map ? map : "";
				if(!MigrateLegacyImports(legacy, err))
					ToastFor(TOAST_SAVE, 6.0f, _("Couldn't move the models: %s"), err.c_str());
				else if(!mapPath.empty()){
					gShowOpenReport = false;
					openPawnMap(mapPath.c_str());	// read again with the new IDs
				}
			}
		}
		ImGui::Spacing();
		if(ImGui::Button(_("OK"), ImVec2(ImGui::GetFontSize() * 6.0f, 0)))
			gShowOpenReport = false;
	}
	ImGui::End();
}

static void
uiImportPawnPopup(void)
{
	static char pawnPath[1024] = "";
	static bool haveReport;

	if(gOpenImportPawn){
		gShowImportPawn = true;
		gOpenImportPawn = false;
		pawnPath[0] = '\0';
		haveReport = false;
		ImGui::SetNextWindowFocus();
	}

	if(BeginEditorDialog(L("Merge Pawn File"), &gShowImportPawn)){
		ImGui::TextWrapped(_("Adds the objects, textures and removed buildings from another .pwn or .inc "
			"file, a Texture Studio map (.db), an MTA:SA map (.map) or an IPL file to this map. Works with Haumea and Texture Studio "
			"exports and most hand-written maps."));
		ImGui::TextDisabled(_("To edit that file itself instead, use File > Open Map."));
		ImGui::Spacing();
		ImGui::SetNextItemWidth(ImGui::GetFontSize() * 24.0f);
		ImGui::InputTextWithHint("##merge_path", _("Pick a .pwn, .db, .map or .ipl file"), pawnPath, sizeof(pawnPath));
		ImGui::SameLine();
		if(ImGui::Button(_("Browse..."))){
			char picked[1024];
			if(pickPawnFileDialog(picked, sizeof(picked), false, pawnPath)){
				strncpy(pawnPath, picked, sizeof(pawnPath)-1);
				pawnPath[sizeof(pawnPath)-1] = '\0';
				haveReport = false;
			}
		}
		bool canImport = pawnPath[0] != '\0';
		ImGui::BeginDisabled(!canImport);
		bool mergeClicked = ImGui::Button(_("Merge into map"), ImVec2(ImGui::GetFontSize() * 9.0f, 0));
		if(mergeClicked && IsTextDrawFile(pawnPath)){
			ToastFor(TOAST_SPAWN, 5.0f, _("%s is a textdraw file: open it in TextDraw mode instead."), pathFilename(pawnPath));
		}else if(mergeClicked){
			int skipped = 0;
			int imported = importMapFile(pawnPath, &skipped);
			haveReport = true;
			if(imported < 0)
				Toast(TOAST_SPAWN, _("Could not read %s"), pathFilename(pawnPath));
			else if(imported > 0)
				Toast(TOAST_SPAWN, _("Merged %s"), pathFilename(pawnPath));
			if(imported >= 0)
				OfferMoveMapTextDraws(gPawnSavePath[0] ? gPawnSavePath : pawnPath);
		}
		ImGui::EndDisabled();
		ImGui::SameLine();
		if(ImGui::Button(_("Close"), ImVec2(ImGui::GetFontSize() * 6.0f, 0)))
			gShowImportPawn = false;
		if(haveReport){
			ImGui::Separator();
			uiPawnImportReport(GetLastPawnImportReport());
		}

		EndEditorDialog();
	}
}

// Where a Texture Studio map goes by default: Texture Studio's SavedMaps when
// the server has it, else next to the map, named after it.
static std::string
defaultTStudioExportPath(void)
{
	std::string name = "map";
	if(gPawnSavePath[0]){
		name = pathFilename(gPawnSavePath);
		size_t dot = name.find_last_of('.');
		if(dot != std::string::npos && dot > 0)
			name.resize(dot);
	}
	name += ".db";
	const char *savedMaps = "scriptfiles/tstudio/SavedMaps";
	std::string dir = WorkspaceDefaultDir(savedMaps);
	if(dir.empty() || dir != WorkspacePath(savedMaps))
		dir = mapDialogStartDir(gPawnSavePath);
	return dir.empty() ? name : dir + "/" + name;
}

static void
uiExportTStudioPopup(void)
{
	static char dbPath[1024] = "";
	static bool haveReport;
	static TStudioExportReport report;

	if(gOpenExportTStudio){
		gShowExportTStudio = true;
		gOpenExportTStudio = false;
		std::string suggested = defaultTStudioExportPath();
		strncpy(dbPath, suggested.c_str(), sizeof(dbPath)-1);
		dbPath[sizeof(dbPath)-1] = '\0';
		haveReport = false;
		ImGui::SetNextWindowFocus();
	}

	if(BeginEditorDialog(L("Export Texture Studio Map"), &gShowExportTStudio)){
		ImGui::TextWrapped(_("Writes the whole map as a Texture Studio map (.db): its objects, textures, "
			"material text, groups, notes, vehicles and removed buildings. Put it in Texture Studio's "
			"scriptfiles/tstudio/SavedMaps and open it there with /loadmap."));
		ImGui::TextDisabled(_("Other elements (pickups, labels, actors, ...) aren't part of a Texture Studio map."));
		ImGui::Spacing();
		ImGui::SetNextItemWidth(ImGui::GetFontSize() * 24.0f);
		ImGui::InputTextWithHint("##tstudio_path", _("Where to save the .db file"), dbPath, sizeof(dbPath));
		ImGui::SameLine();
		if(ImGui::Button(_("Browse..."))){
			char picked[1024];
			if(pickMapFileDialog(picked, sizeof(picked), true, dbPath, true)){
				strncpy(dbPath, picked, sizeof(dbPath)-1);
				dbPath[sizeof(dbPath)-1] = '\0';
				haveReport = false;
			}
		}
		ImGui::BeginDisabled(dbPath[0] == '\0');
		if(ImGui::Button(_("Export"), ImVec2(ImGui::GetFontSize() * 6.0f, 0))){
			std::string error;
			int written = ExportTextureStudioMap(dbPath, error, &report);
			haveReport = written >= 0;
			if(written < 0)
				ToastFor(TOAST_SAVE, 5.0f, _("Could not export %s: %s"), pathFilename(dbPath), error.c_str());
			else
				Toast(TOAST_SAVE, _("Exported %d object(s) to %s"), written, pathFilename(dbPath));
		}
		ImGui::EndDisabled();
		ImGui::SameLine();
		if(ImGui::Button(_("Close"), ImVec2(ImGui::GetFontSize() * 6.0f, 0)))
			gShowExportTStudio = false;
		if(haveReport){
			ImGui::Separator();
			ImGui::Text(_("%d object(s), %d vehicle(s), %d removed building(s)."),
				report.objects, report.vehicles, report.removals);
			ImGui::TextDisabled(_("Texture numbers from Texture Studio's list: %s"), report.textureList.c_str());
			if(report.unknownTextures)
				ImGui::BulletText(_("%d texture(s) left out: not in Texture Studio's texture list."), report.unknownTextures);
			if(report.otherTextSlots)
				ImGui::BulletText(_("%d material text(s) left out: Texture Studio has text only on material 0."), report.otherTextSlots);
			if(report.unknownFonts)
				ImGui::BulletText(_("%d text(s) use a font Texture Studio doesn't have; written as Arial."), report.unknownFonts);
			if(report.cutTexts)
				ImGui::BulletText(_("%d text(s) or note(s) cut to Texture Studio's length."), report.cutTexts);
			if(report.otherElements)
				ImGui::BulletText(_("%d other element(s) left out (pickups, labels, actors, ...)."), report.otherElements);
			if(report.attachments)
				ImGui::BulletText(_("%d attached object(s) written where they stand, not attached."), report.attachments);
			if(report.movingObjects)
				ImGui::BulletText(_("%d moving object(s) or gate(s) written where they start."), report.movingObjects);
			if(report.mixedWorlds)
				ImGui::BulletText(_("Objects are in different worlds or interiors; the map is written for all of them (-1)."));
			if(report.overLimit)
				ImGui::BulletText(_("%d item(s) left out past Texture Studio's limits (10000 objects, 1000 vehicles,\n"
					"1000 removed buildings, 200 groups)."), report.overLimit);
		}

		EndEditorDialog();
	}
}

static bool
finalizeCustomImport(void)
{
	gCustomImport.error[0] = '\0';
	gCustomImport.warning[0] = '\0';

	if(!isSA()){
		snprintf(gCustomImport.error, sizeof(gCustomImport.error),
		         _("Custom import is wired for GTA San Andreas only in this v1."));
		return false;
	}
	if(gCustomImport.objectId < 0){
		snprintf(gCustomImport.error, sizeof(gCustomImport.error), _("No free stock-range ID was found."));
		return false;
	}
	if(GetObjectDef(gCustomImport.objectId)){
		snprintf(gCustomImport.error, sizeof(gCustomImport.error), _("ID %d is already in use."), gCustomImport.objectId);
		return false;
	}
	if(hasInvalidModelTokenChars(gCustomImport.modelName) || hasInvalidModelTokenChars(gCustomImport.txdName)){
		snprintf(gCustomImport.error, sizeof(gCustomImport.error),
		         _("Model/TXD names must use only letters, digits, and underscores."));
		return false;
	}
	if(GetObjectDef(gCustomImport.modelName, nil)){
		snprintf(gCustomImport.error, sizeof(gCustomImport.error),
		         _("Model name %s already exists. Change the model name first."), gCustomImport.modelName);
		return false;
	}
	if(strlen(gCustomImport.modelName) >= 24){
		snprintf(gCustomImport.error, sizeof(gCustomImport.error),
		         _("Model name %s is too long for COL internal name/export (max 23 chars)."), gCustomImport.modelName);
		return false;
	}

	char dffLogical[256], txdLogical[256], colLogical[256];
	char dffTarget[1024], txdTarget[1024], colTarget[1024];
	char manifestPath[1024], iplPath[1024];
	if(!buildCustomImportModelLogicalPath(dffLogical, sizeof(dffLogical), gCustomImport.modelName, "dff") ||
	   !buildCustomImportModelLogicalPath(txdLogical, sizeof(txdLogical), gCustomImport.txdName, "txd") ||
	   !buildCustomImportColLogicalPath(colLogical, sizeof(colLogical), gCustomImport.modelName) ||
	   !BuildModloaderLogicalExportPath(CUSTOM_IMPORT_MANIFEST_LOGICAL_PATH, manifestPath, sizeof(manifestPath)) ||
	   !BuildModloaderLogicalExportPath(CUSTOM_IMPORT_IPL_LOGICAL_PATH, iplPath, sizeof(iplPath)) ||
	   !BuildModloaderLogicalExportPath(dffLogical, dffTarget, sizeof(dffTarget)) ||
	   !BuildModloaderLogicalExportPath(txdLogical, txdTarget, sizeof(txdTarget)) ||
	   !BuildModloaderLogicalExportPath(colLogical, colTarget, sizeof(colTarget))){
		snprintf(gCustomImport.error, sizeof(gCustomImport.error), _("Couldn't build export paths."));
		return false;
	}

	int existingTxdSlot = FindTxdSlot(gCustomImport.txdName);
	bool reuseTxd = existingTxdSlot >= 0;
	if(reuseTxd){
		// Sharing is safe only when the selected TXD is the one currently
		// winning modloader resolution. Never replace an existing dictionary
		// just because another import uses the same basename.
		const char *activeTxd = ModloaderFindOverride(gCustomImport.txdName, "txd");
		if(activeTxd == nil || !filesHaveSameContents(gCustomImport.txdSource, activeTxd)){
			snprintf(gCustomImport.error, sizeof(gCustomImport.error),
			         _("TXD name %s already exists, but the selected file differs from the active TXD (%s). "
			         "Select the same TXD file or use a different TXD name."),
			         gCustomImport.txdName, activeTxd ? activeTxd : _("not a loose modloader file"));
			return false;
		}
	}

	bool importCol = gCustomImport.hasCol;
	std::vector<FileRollbackEntry> rollbackEntries;
	if(importCol){
		int colEntryCount = 0;
		bool colAllMatch = false;
		bool colNeedsRename = false;
		if(!inspectColFileForImport(gCustomImport.colSource, &colEntryCount, &colAllMatch,
		                            &colNeedsRename, gCustomImport.modelName)){
			snprintf(gCustomImport.error, sizeof(gCustomImport.error), _("Couldn't parse COL file %s."), gCustomImport.colSource);
			return false;
		}
		if(colEntryCount != 1 && !colAllMatch){
			snprintf(gCustomImport.error, sizeof(gCustomImport.error),
			         _("COL import only supports automatic renaming for single-entry COL files."));
			return false;
		}
	}

	if(!captureRollbackEntry(rollbackEntries, dffTarget) ||
	   (!reuseTxd && !captureRollbackEntry(rollbackEntries, txdTarget)) ||
	   !captureRollbackEntry(rollbackEntries, manifestPath) ||
	   !captureRollbackEntry(rollbackEntries, iplPath) ||
	   !captureRollbackEntry(rollbackEntries, colTarget)){
		snprintf(gCustomImport.error, sizeof(gCustomImport.error), _("Couldn't snapshot files for rollback."));
		return false;
	}

	char idePath[1024];
	if(!BuildModloaderLogicalExportPath(CUSTOM_IMPORT_IDE_LOGICAL_PATH, idePath, sizeof(idePath))){
		snprintf(gCustomImport.error, sizeof(gCustomImport.error), _("Failed to resolve custom IDE path."));
		return false;
	}
	if(!captureRollbackEntry(rollbackEntries, idePath)){
		snprintf(gCustomImport.error, sizeof(gCustomImport.error), _("Couldn't snapshot files for rollback."));
		return false;
	}

	if(!copyFileExact(gCustomImport.dffSource, dffTarget) ||
	   (!reuseTxd && !copyFileExact(gCustomImport.txdSource, txdTarget))){
		snprintf(gCustomImport.error, sizeof(gCustomImport.error), _("Failed to copy one or more source files."));
		rollbackTouchedFiles(rollbackEntries);
		ModloaderInit();
		return false;
	}

	ModloaderInit();
	const char *winningDff = ModloaderFindOverride(gCustomImport.modelName, "dff");
	const char *winningTxd = ModloaderFindOverride(gCustomImport.txdName, "txd");
	bool winningTxdMatches = winningTxd &&
		(reuseTxd ? filesHaveSameContents(gCustomImport.txdSource, winningTxd) :
		            pathsEqualCiNormalized(winningTxd, txdTarget));
	if(winningDff == nil || !pathsEqualCiNormalized(winningDff, dffTarget) ||
	   !winningTxdMatches){
		// ModloaderInit invalidates the returned pointers, so retain the paths
		// before restoring files and rebuilding its index.
		char shownDff[512];
		char shownTxd[512];
		snprintf(shownDff, sizeof(shownDff), "%s", winningDff ? winningDff : _("<none>"));
		snprintf(shownTxd, sizeof(shownTxd), "%s", winningTxd ? winningTxd : _("<none>"));
		rollbackTouchedFiles(rollbackEntries);
		ModloaderInit();
		bool sourceInModloader = pathContainsModloaderDir(gCustomImport.dffSource) ||
		                        pathContainsModloaderDir(gCustomImport.txdSource);
		if(sourceInModloader)
			snprintf(gCustomImport.error, sizeof(gCustomImport.error),
					_("Import is shadowed before Haumea wins override resolution. DFF winner: %s | TXD winner: %s. "
			         "Tip: importing files from another modloader folder can cause this."),
			         shownDff, shownTxd);
		else
			snprintf(gCustomImport.error, sizeof(gCustomImport.error),
				         _("Import is shadowed before Haumea wins override resolution. DFF winner: %s | TXD winner: %s."),
			         shownDff, shownTxd);
		return false;
	}

	if(!ensureTextFileExists(iplPath, "inst\nend\n") ||
	   (importCol && !copyColWithInternalRename(gCustomImport.colSource, colTarget, gCustomImport.modelName))){
		snprintf(gCustomImport.error, sizeof(gCustomImport.error), _("Failed to prepare custom import files."));
		rollbackTouchedFiles(rollbackEntries);
		ModloaderInit();
		return false;
	}

	if(!doesFileExist(idePath)){
		FILE *ide = fopen(idePath, "w");
		if(ide == nil){
			snprintf(gCustomImport.error, sizeof(gCustomImport.error), _("Couldn't create %s"), idePath);
			rollbackTouchedFiles(rollbackEntries);
			ModloaderInit();
			return false;
		}
		fprintf(ide, "objs\nend\n");
		fclose(ide);
	}

	std::vector<std::string> lines;
	FILE *ide = fopen(idePath, "r");
	if(ide){
		char line[512];
		while(fgets(line, sizeof(line), ide)){
			trimLineEnding(line);
			lines.push_back(line);
		}
		fclose(ide);
	}
	bool inserted = false;
	char ideEntry[512];
	gCustomImport.previewObj.m_drawDist[0] = gCustomImport.drawDist;
	int ideFlags = computeFlagsFromObjectDef(&gCustomImport.previewObj);
	snprintf(ideEntry, sizeof(ideEntry), "%d, %s, %s, %.1f, %d",
	         gCustomImport.objectId, gCustomImport.modelName, gCustomImport.txdName,
	         gCustomImport.drawDist, ideFlags);
	for(size_t i = 0; i < lines.size(); i++){
		if(strcmp(lines[i].c_str(), ideEntry) == 0){
			inserted = true;
			break;
		}
		if(strcmp(lines[i].c_str(), "end") == 0){
			lines.insert(lines.begin() + (long)i, ideEntry);
			inserted = true;
			break;
		}
	}
	if(!inserted){
		lines.push_back("objs");
		lines.push_back(ideEntry);
		lines.push_back("end");
	}
	ide = fopen(idePath, "w");
	if(ide == nil){
		snprintf(gCustomImport.error, sizeof(gCustomImport.error), _("Couldn't rewrite %s"), idePath);
		rollbackTouchedFiles(rollbackEntries);
		ModloaderInit();
		return false;
	}
	for(size_t i = 0; i < lines.size(); i++)
		fprintf(ide, "%s\n", lines[i].c_str());
	fclose(ide);

	ObjectDef *obj = AddObjectDef(gCustomImport.objectId);
	if(obj == nil){
		snprintf(gCustomImport.error, sizeof(gCustomImport.error), _("Failed to allocate custom object."));
		rollbackTouchedFiles(rollbackEntries);
		ModloaderInit();
		return false;
	}
	int createdTxdSlot = -1;
	auto rollbackRegisteredState = [&](){
		RemoveObjectDef(gCustomImport.objectId);
		if(createdTxdSlot >= 0)
			RemoveTxdSlot(createdTxdSlot);
	};
	obj->m_type = ObjectDef::ATOMIC;
	strncpy(obj->m_name, gCustomImport.modelName, MODELNAMELEN);
	obj->m_name[MODELNAMELEN-1] = '\0';
	obj->m_txdSlot = AddTxdSlot(gCustomImport.txdName);
	// A failed import may remove only the slot it created. A reused slot can
	// already belong to any number of loaded object definitions.
	if(existingTxdSlot < 0)
		createdTxdSlot = obj->m_txdSlot;
	obj->m_numAtomics = 1;
	obj->m_drawDist[0] = gCustomImport.drawDist;
	obj->SetFlags(ideFlags);
	obj->m_isTimed = false;
	obj->m_file = getOrCreateCustomImportGameFile(&gCustomImportIdeFile, CUSTOM_IMPORT_IDE_LOGICAL_PATH);
	obj->SetupBigBuilding(gCustomImport.objectId, gCustomImport.objectId + 1);

	RequestObject(gCustomImport.objectId);
	LoadAllRequestedObjects();
	if(obj->m_atomics[0] == nil){
		snprintf(gCustomImport.error, sizeof(gCustomImport.error),
		         _("Failed to load imported DFF/TXD for %s."), gCustomImport.modelName);
		rollbackRegisteredState();
		rollbackTouchedFiles(rollbackEntries);
		ModloaderInit();
		return false;
	}

	if(!importCol){
		AutoColStats stats = {};
		std::vector<char> generatedCol;
		char autoColError[256];
		autoColError[0] = '\0';
		if(!GenerateCol3FromAtomic(obj->m_atomics[0], gCustomImport.modelName, generatedCol, &stats,
		                           autoColError, sizeof(autoColError)) ||
		   !writeFileExact(colTarget, generatedCol.data(), generatedCol.size())){
			snprintf(gCustomImport.error, sizeof(gCustomImport.error), "%s",
			         autoColError[0] ? autoColError : _("Failed to auto-generate COL from DFF geometry."));
			rollbackRegisteredState();
			rollbackTouchedFiles(rollbackEntries);
			ModloaderInit();
			return false;
		}
		int removedTriangles = stats.removedDuplicateIndexTriangles +
		                      stats.removedZeroAreaTriangles +
		                      stats.removedCollinearTriangles;
		if(stats.exceededSoftTriangleThreshold || removedTriangles > 0){
			snprintf(gCustomImport.warning, sizeof(gCustomImport.warning),
			         _("Auto-generated COL from DFF geometry (%d -> %d tris, %d -> %d verts)."),
			         stats.originalTriangles, stats.finalTriangles,
			         stats.originalVertices, stats.finalVertices);
		}
	}

	char manifestLine[512];
	snprintf(manifestLine, sizeof(manifestLine), "IDE %s", CUSTOM_IMPORT_IDE_LOGICAL_PATH);
	if(!appendUniqueLine(manifestPath, manifestLine)){
		snprintf(gCustomImport.error, sizeof(gCustomImport.error), _("Failed to update %s"), manifestPath);
		rollbackRegisteredState();
		rollbackTouchedFiles(rollbackEntries);
		ModloaderInit();
		return false;
	}
	snprintf(manifestLine, sizeof(manifestLine), "IPL %s", CUSTOM_IMPORT_IPL_LOGICAL_PATH);
	if(!appendUniqueLine(manifestPath, manifestLine)){
		snprintf(gCustomImport.error, sizeof(gCustomImport.error), _("Failed to update %s"), manifestPath);
		rollbackRegisteredState();
		rollbackTouchedFiles(rollbackEntries);
		ModloaderInit();
		return false;
	}
	snprintf(manifestLine, sizeof(manifestLine), "COLFILE 0 %s", colLogical);
	if(!appendUniqueLine(manifestPath, manifestLine)){
		snprintf(gCustomImport.error, sizeof(gCustomImport.error), _("Failed to register COLFILE addition."));
		rollbackRegisteredState();
		rollbackTouchedFiles(rollbackEntries);
		ModloaderInit();
		return false;
	}

	ModloaderInit();

	{
		char mutableColPath[256];
		strncpy(mutableColPath, colLogical, sizeof(mutableColPath)-1);
		mutableColPath[sizeof(mutableColPath)-1] = '\0';
		GameFile *prevFile = FileLoader::currentFile;
		FileLoader::currentFile = NewGameFile(mutableColPath);
		FileLoader::LoadCollisionFile(colLogical);
		FileLoader::currentFile = prevFile;
		if(obj->m_colModel == nil && !importCol){
			snprintf(gCustomImport.error, sizeof(gCustomImport.error),
			         _("Auto-generated COL did not attach to model name %s."), gCustomImport.modelName);
			rollbackRegisteredState();
			rollbackTouchedFiles(rollbackEntries);
			ModloaderInit();
			return false;
		}
		if(obj->m_colModel == nil && gCustomImport.warning[0] == '\0'){
			snprintf(gCustomImport.warning, sizeof(gCustomImport.warning),
			         importCol ?
			         _("COL imported, but no collision matched model name %s.") :
			         _("COL auto-generated, but no collision matched model name %s."),
			         gCustomImport.modelName);
		}
	}

	SetCustomPlacementIpl(CUSTOM_IMPORT_IPL_LOGICAL_PATH, iplPath, false);
	SetSpawnObjectId(gCustomImport.objectId);
	if(!spawnCustomImportedObject(gCustomImport.objectId)){
		snprintf(gCustomImport.error, sizeof(gCustomImport.error), _("The object was imported but couldn't be spawned."));
		return false;
	}

	gBrowserIdeListDirty = true;
	if(gCustomImport.warning[0])
		Toast(TOAST_SPAWN, _("Imported %s (%d) with warning: %s"),
		      gCustomImport.modelName, gCustomImport.objectId, gCustomImport.warning);
	else
		Toast(TOAST_SPAWN, _("Imported %s (%d)"), gCustomImport.modelName, gCustomImport.objectId);
	gCustomImport.active = false;
	return true;
}

static void
uiCustomImportPopup(void)
{
	if(gOpenCustomImport){
		gOpenCustomImport = false;
		ImGui::SetNextWindowFocus();
	}

	if(!BeginEditorDialog(L("Import Custom Object"), &gCustomImport.active))
		return;

	ImGui::Text(_("Import custom object in front of camera"));
	ImGui::TextDisabled(_("Assets are written to modloader/Haumea; original game files stay untouched."));
	ImGui::Separator();
	ImGui::Text(_("Files"));
	if(ImGui::Button(gCustomImport.dffSource[0] ? pathFilename(gCustomImport.dffSource) : _("Choose DFF..."))){
		char picked[1024];
		if(chooseCustomImportFile(".dff", picked, sizeof(picked)))
			setCustomImportDffPath(picked);
	}
	ImGui::SameLine();
	ImGui::TextDisabled(_("Required"));
	if(gCustomImport.dffSource[0]){
		ImGui::SameLine();
		if(ImGui::SmallButton(_("Clear##CustomImportDff"))){
			gCustomImport.dffSource[0] = '\0';
			gCustomImport.txdSource[0] = '\0';
			gCustomImport.txdName[0] = '\0';
			if(!gCustomImport.preferAutoCol){
				gCustomImport.colSource[0] = '\0';
				gCustomImport.hasCol = false;
			}
			clearCustomImportMessages();
		}
	}

	if(ImGui::Button(gCustomImport.txdSource[0] ? pathFilename(gCustomImport.txdSource) : _("Choose TXD..."))){
		char picked[1024];
		if(chooseCustomImportFile(".txd", picked, sizeof(picked)))
			setCustomImportTxdPath(picked);
	}
	ImGui::SameLine();
	ImGui::TextDisabled(_("Required"));
	if(gCustomImport.txdSource[0]){
		ImGui::SameLine();
		if(ImGui::SmallButton(_("Clear##CustomImportTxd"))){
			gCustomImport.txdSource[0] = '\0';
			gCustomImport.txdName[0] = '\0';
			clearCustomImportMessages();
		}
	}

	if(ImGui::Button(gCustomImport.hasCol && gCustomImport.colSource[0] ? pathFilename(gCustomImport.colSource) : _("Choose COL..."))){
		char picked[1024];
		if(chooseCustomImportFile(".col", picked, sizeof(picked)))
			setCustomImportColPath(picked);
	}
	ImGui::SameLine();
	ImGui::TextDisabled(_("Optional"));
	if(gCustomImport.hasCol && gCustomImport.colSource[0]){
		ImGui::SameLine();
		if(ImGui::SmallButton(_("Clear##CustomImportCol")))
			clearCustomImportColSelection();
	}

	if(!gCustomImport.dffSource[0] || !gCustomImport.txdSource[0]){
		ImGui::TextColored(UiSemanticColor(UI_COLOR_WARNING), _("DFF and TXD are required."));
	}else if(gCustomImport.hasCol && gCustomImport.colSource[0]){
		ImGui::TextDisabled(_("Using provided COL: %s"), pathFilename(gCustomImport.colSource));
	}else{
		ImGui::TextDisabled(_("No COL selected. Collision will be auto-generated."));
	}
		ImGui::TextDisabled(_("An existing TXD is shared when its contents match; name conflicts are rejected."));
		ImGui::TextDisabled(_("Tip: you can also drag & drop .dff/.txd/.col files anywhere in Haumea."));

	ImGui::Separator();
	UiInputInt(_("Object ID"), &gCustomImport.objectId);
	int previousPreferredStartId = gCustomImportPreferredStartId;
	UiInputInt(_("Preferred ID Start"), &gCustomImportPreferredStartId);
	sanitizeCustomImportSettings();
	if(gCustomImportPreferredStartId != previousPreferredStartId)
		saveSaveSettings();
	ImGui::SameLine();
	if(ImGui::Button(_("Suggest Free ID")))
		gCustomImport.objectId = findSuggestedCustomImportId();
	UiInputText(_("Model"), gCustomImport.modelName, sizeof(gCustomImport.modelName));
	ImGui::InputText("TXD", gCustomImport.txdName, sizeof(gCustomImport.txdName));
	UiDragFloat(_("Draw Distance"), &gCustomImport.drawDist, 1.0f, 1.0f, 10000.0f, "%.1f");
	gCustomImport.previewObj.m_drawDist[0] = gCustomImport.drawDist;

	ImGui::Separator();
	ImGui::Text(_("IDE Flags"));
	uiObjectFlagsEditor(&gCustomImport.previewObj);
	ImGui::TextDisabled(_("Raw flags: 0x%X"), computeFlagsFromObjectDef(&gCustomImport.previewObj));

	if(gCustomImport.hasCol){
		ImGui::Separator();
		ImGui::TextDisabled(_("COL will be exported as %s.col and renamed internally if needed"), gCustomImport.modelName);
	}else{
		ImGui::Separator();
		ImGui::TextDisabled(_("COL will be auto-generated from DFF geometry as %s.col"), gCustomImport.modelName);
	}

	if(gCustomImport.error[0]){
		ImGui::Separator();
		ImGui::TextColored(UiSemanticColor(UI_COLOR_ERROR), "%s", gCustomImport.error);
	}
	if(gCustomImport.warning[0]){
		ImGui::Separator();
		ImGui::TextColored(UiSemanticColor(UI_COLOR_WARNING), "%s", gCustomImport.warning);
	}

	ImGui::Separator();
	bool canImport = gCustomImport.dffSource[0] != '\0' && gCustomImport.txdSource[0] != '\0';
	ImGui::BeginDisabled(!canImport);
	if((uiDialogButtonsStart(2), uiDialogPrimary(_("Import")))){
		if(finalizeCustomImport())
			gCustomImport.active = false;
	}
	ImGui::EndDisabled();
	ImGui::SameLine();
	if(uiDialogSecondary(_("Cancel"))){
		gCustomImport.active = false;
		gCustomImport.error[0] = '\0';
		gCustomImport.warning[0] = '\0';
	}

	EndEditorDialog();
}

static void
uiKeyboardShortcutsWindow(void)
{
	struct ShortcutEntry {
		const char *section;
		const char *shortcut;
		const char *action;
		const char *context;
	};

	// Mouse and fixed keys; the rebindable ones come from the shortcut table.
	static const ShortcutEntry fixedShortcuts[] = {
		{ N_("File"), N_("Alt+F4"), N_("Exit Haumea Studio"), N_("Editor") },

		{ N_("Camera"), N_("RMB drag"), N_("Look around (the look button: Preferences > Camera)"), N_("3D view") },
		{ N_("Camera"), N_("Ctrl+Alt+RMB drag"), N_("Dolly camera along view direction"), N_("3D view") },
		{ N_("Camera"), N_("MMB drag"), N_("Pan camera"), N_("3D view") },
		{ N_("Camera"), N_("Alt+MMB click"), N_("Reset FOV"), N_("3D view") },
		{ N_("Camera"), N_("Alt+MMB drag"), N_("Arc rotate around camera target"), N_("3D view") },
		{ N_("Camera"), N_("Ctrl+Alt+MMB drag"), N_("Zoom camera toward target"), N_("3D view") },
		{ N_("Camera"), N_("Mouse wheel"), N_("Adjust FOV zoom"), N_("3D view") },
		{ N_("Camera"), N_("Ctrl+wheel"), N_("Interface size"), N_("Editor") },
		{ N_("Camera"), N_("RMB held + W / S"), N_("Fly forward / backward"), N_("3D view") },
		{ N_("Camera"), N_("RMB held + A / D"), N_("Fly left / right"), N_("3D view") },
		{ N_("Camera"), N_("RMB held + Shift+WASD"), N_("Fly fast"), N_("3D view") },
		{ N_("Camera"), N_("RMB held + Alt+WASD"), N_("Fly slowly"), N_("3D view") },

		{ N_("Selection"), N_("Click object"), N_("Select object"), N_("3D view") },
		{ N_("Selection"), N_("Shift+click object"), N_("Add object to selection"), N_("3D view") },
		{ N_("Selection"), N_("Alt+click object"), N_("Remove object from selection"), N_("3D view") },
		{ N_("Selection"), N_("Ctrl+click object"), N_("Toggle object selection"), N_("3D view") },
		{ N_("Selection"), N_("Shift+LMB drag"), N_("Rectangle select"), N_("3D view") },
		{ N_("Selection"), N_("Ctrl+Shift+LMB drag"), N_("Rectangle add to selection"), N_("3D view") },
		{ N_("Selection"), N_("Alt+Shift+LMB drag"), N_("Rectangle remove from selection"), N_("3D view") },
		{ N_("Selection"), N_("RMB on selection"), N_("Deselect selected object"), N_("Editor list") },
		{ N_("Selection"), N_("RMB on deleted object"), N_("Undelete object"), N_("Editor list") },
		{ N_("Selection"), N_("Shift while dragging"), N_("Use selected snap increment"), N_("Gizmo") },

		{ N_("Asset Browser"), N_("Ctrl+F"), N_("Search"), N_("Asset Browser") },
		{ N_("Asset Browser"), N_("Up / Down"), N_("Move selected object through current filtered list"), N_("Asset Browser list") },
		{ N_("Asset Browser"), N_("Right-click object row"), N_("Add or remove favourite"), N_("Asset Browser list") },
		{ N_("Asset Browser"), N_("Click in 3D view"), N_("Place selected object"), N_("Place mode") },
		{ N_("Asset Browser"), N_("Shift+click in 3D view"), N_("Place object and stay in place mode"), N_("Place mode") },
		{ N_("Asset Browser"), N_("RMB"), N_("Exit place mode"), N_("Place mode") },

		{ N_("Brush"), N_("LMB"), N_("Paint selected object on surface"), N_("Brush mode") },
		{ N_("Brush"), N_("LMB drag"), N_("Paint continuously using spacing/delay settings"), N_("Brush mode") },
		{ N_("Brush"), N_("RMB drag"), N_("Look around while brushing"), N_("Brush mode") },
		{ N_("Brush"), N_("MMB drag"), N_("Pan or orbit camera while brushing"), N_("Brush mode") },
		{ N_("Brush"), N_("MMB click"), N_("Exit brush mode"), N_("Brush mode") },
	};
	static const char *contextNames[] = { N_("Editor"), N_("3D view"), N_("Panel under the mouse") };

	ImGuiWindowFlags windowFlags = UiPlaceToolWindow(LI(ICON_FA_LIST, "Keyboard Shortcuts"), 48.0f, false);
	ImGui::Begin(LI(ICON_FA_LIST, "Keyboard Shortcuts"), &showShortcutsWindow, windowFlags);

	// The search filling the row, Change shortcuts at its end; then every
	// shortcut, under its section's name.
	static ImGuiTextFilter filter;
	float changeW = ImGui::CalcTextSize(TI(ICON_FA_GEAR, "Change shortcuts..."), nil, true).x + ImGui::GetStyle().FramePadding.x*2.0f;
	if(ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_F, ImGuiInputFlags_RouteFromRootWindow))
		ImGui::SetKeyboardFocusHere();
	ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - changeW - ImGui::GetStyle().ItemSpacing.x);
	if(ImGui::InputTextWithHint("##shortcut_filter", TI(ICON_FA_MAGNIFYING_GLASS, "Search"), filter.InputBuf, IM_ARRAYSIZE(filter.InputBuf)))
		filter.Build();
	ImGui::SameLine();
	if(ImGui::Button(TI(ICON_FA_GEAR, "Change shortcuts...")))
		showPreferencesWindow = true;
	ImGui::SetItemTooltip(_("Preferences > Shortcuts"));
	ImGui::Spacing();

	int shown = 0;
	const char *lastSection = nil;
	ImVec2 scrollSize = ImGui::GetContentRegionAvail();
	if(scrollSize.y < 140.0f)
		scrollSize.y = 140.0f;
	ImGui::BeginChild("##ShortcutsScroll", scrollSize, false, ImGuiWindowFlags_HorizontalScrollbar);
	ImGuiTableFlags flags = ImGuiTableFlags_RowBg | ImGuiTableFlags_Resizable | ImGuiTableFlags_PadOuterX;
	if(ImGui::BeginTable("##Shortcuts", 3, flags)){
		float fs = ImGui::GetFontSize();
		ImGui::TableSetupColumn(_("Shortcut"), ImGuiTableColumnFlags_WidthFixed, fs * 11.0f);
		ImGui::TableSetupColumn(_("Action"));
		ImGui::TableSetupColumn(_("Context"), ImGuiTableColumnFlags_WidthFixed, fs * 10.0f);

		int numFixed = (int)(sizeof(fixedShortcuts) / sizeof(fixedShortcuts[0]));
		for(int i = 0; i < SC_NUM_ACTIONS + numFixed; i++){
			ShortcutEntry s;
			if(i < SC_NUM_ACTIONS){
				const ShortcutInfo *info = GetShortcutInfo(i);
				const char *label = ShortcutLabel(i);
				s = { info->section, label[0] ? label : _("(none)"), info->name, contextNames[info->context] };
			}else{
				s = fixedShortcuts[i - SC_NUM_ACTIONS];
				s.shortcut = _(s.shortcut);
			}
			char searchable[512];
			snprintf(searchable, sizeof(searchable), "%s %s %s %s",
				_(s.section), s.shortcut, _(s.action), _(s.context));
			if(filter.IsActive() && !filter.PassFilter(searchable))
				continue;

			if(lastSection == nil || strcmp(lastSection, s.section) != 0){
				ImGui::TableNextRow(ImGuiTableRowFlags_None, ImGui::GetFrameHeight());
				ImGui::TableSetColumnIndex(0);
				ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg0, ImGui::GetColorU32(ImGuiCol_WindowBg));
				UiHeading(_(s.section));
				lastSection = s.section;
			}

			ImGui::TableNextRow();
			ImGui::TableSetColumnIndex(0);
			ImGui::TextColored(UiSemanticColor(UI_COLOR_INFO), "%s", s.shortcut);
			ImGui::TableSetColumnIndex(1);
			ImGui::TextUnformatted(_(s.action));
			ImGui::TableSetColumnIndex(2);
			ImGui::TextDisabled("%s", _(s.context));
			shown++;
		}

		ImGui::EndTable();
	}
	if(shown == 0)
		ImGui::TextDisabled(_("No shortcuts match the current filter."));
	ImGui::EndChild();

	ImGui::End();
}

// "How do I..." answers, for the Help window and the command search. Steps
// may name up to two shortcuts (%s), in the user's own keys.
struct HelpStep { const char *text; int key1, key2; };
struct HelpTopic
{
	const char *title;
	const char *badge, *badgeTip;
	const char *keywords;	// more words the search finds it by
	HelpStep steps[6];
};
static const HelpTopic gHelpTopics[] = {
	{ N_("Move the camera"), nil, nil, "look fly walk navigate view mouse wasd zoom orbit pan", {
		{ N_("Hold the right mouse button and drag to look around."), -1, -1 },
		{ N_("While it's held, W A S D fly and Q/E go down and up (Shift faster, Alt slower)."), -1, -1 },
		{ N_("Middle-drag pans, Alt+middle-drag orbits, the wheel zooms."), -1, -1 },
		{ N_("%s focuses the selection; double-click an object to fly to it."), SC_FOCUS_SELECTION, -1 },
		{ N_("View > Go to Coordinates and View > Camera Settings (%s) for exact places. "
			"Preferences > Camera changes the look button."), SC_WINDOW_CAMERA, -1 } } },
	{ N_("Start a map for my server"), nil, nil, "new server gamemode include pwn workspace folder", {
		{ N_("File > Workspace: pick your SA-MP or open.mp server folder."), -1, -1 },
		{ N_("File > New, place things, then %s saves a .pwn you include in a script."), SC_SAVE_MAP, -1 },
		{ N_("The saved file's first lines say which functions to call."), -1, -1 } } },
	{ N_("Place objects, pickups, actors..."), nil, nil, "add create object vehicle pickup actor label checkpoint spawn browser", {
		{ N_("Asset Browser (%s): pick an object, Place, then click in the world."), SC_WINDOW_BROWSER, -1 },
		{ N_("Choose Characters, Markers, Text & audio or Zones in the browser."), -1, -1 },
		{ N_("Click something to edit it in Object Info (%s). %s stops placing."), SC_WINDOW_OBJECT_INFO, SC_CANCEL } } },
	{ N_("Make an NPC walk a route"), N_("open.mp only"), nil, "npc bot path route walk drive node", {
		{ N_("Choose Paths in the browser, then place the points of a route."), -1, -1 },
		{ N_("Place an NPC, then in Object Info > NPC > Movement pick \"Follow a path\"."), -1, -1 },
		{ N_("Preview movement walks it in the viewport; the map saves NPC_MoveByPath."), -1, -1 },
		{ N_("For the game's roads, pick \"Walk the nodes\" (Game > Nodes, %s)."), SC_WINDOW_NODES, -1 } } },
	{ N_("Save objects as a prefab"), nil, nil, "prefab reuse group export import save selection share community", {
		{ N_("Select the objects (Ctrl+click or drag a box), then File > Export > Selection as Prefab (%s)."), SC_EXPORT_PREFAB, -1 },
		{ N_("Name it, add tags and save it to Mine or to the workspace."), -1, -1 },
		{ N_("Asset Browser > Prefabs lists it: double-click, then click in the world. Q/E turn it."), -1, -1 } } },
	{ N_("Give an object another one's textures"), nil, nil, "texture material copy paste txd retexture colour color same", {
		{ N_("Right-click the textured object > Copy materials (or Object Info > Materials)."), -1, -1 },
		{ N_("Select the others, right-click > Paste materials."), -1, -1 },
		{ N_("In a slot's texture picker, the arrows (or Left/Right) go through the TXDs one by one."), -1, -1 } } },
	{ N_("See another interior or virtual world"), nil, nil, "interior world virtual eye inside house", {
		{ N_("The eye (World) beside Brush in the ribbon sets the interior and virtual world shown."), -1, -1 },
		{ N_("Game > Interiors lists GTA's interiors: click one to go there."), -1, -1 } } },
	{ N_("Animate the camera (cutscene, login screen)"), nil, nil, "camera path cutscene interpolate login intro animation", {
		{ N_("Game > Camera Path. Move the 3D view to the first shot and Add current view."), -1, -1 },
		{ N_("Add the next shots; set each one's time and Glide or Jump cut. Preview plays it."), -1, -1 },
		{ N_("Copy Pawn or Save .pwn, then call Cam_<name>_Play(playerid) in your gamemode."), -1, -1 } } },
	{ N_("Draw gang zones and map icons on the map"), nil, nil, "gangzone gang zone map icon radar territory", {
		{ N_("Game > Full Map. Draw zone: drag a rectangle. Map icon: click where it goes."), -1, -1 },
		{ N_("Pan: click one to select it, drag it to move it, drag a zone's corners to resize it."), -1, -1 } } },
	{ N_("Use custom models"), "0.3.DL", N_("Players on the SA-MP 0.3.DL client download custom models."),
		"custom model dff txd import addsimplemodel artconfig", {
		{ N_("File > Import > Custom Model: pick a DFF and TXD and an ID."), -1, -1 },
		{ N_("It goes into the workspace's models folder; maps that use it register it in their code."), -1, -1 },
		{ N_("Find it in Asset Browser > Custom models and place it like any object."), -1, -1 } } },
	{ N_("Design a textdraw"), nil, nil, "textdraw td hud interface sprite box menu", {
		{ N_("The Map button at the top left switches to TextDraws: a canvas instead of the world."), -1, -1 },
		{ N_("Add a text, box, sprite or model preview and drag it on the screen."), -1, -1 },
		{ N_("Textdraws have their own .pwn file: Save in the TextDraws window or %s."), SC_SAVE_MAP, -1 },
		{ N_("Your gamemode includes it and calls _CreateTextDraws and _ShowTextDraws(playerid)."), -1, -1 },
		{ N_("Exit in the banner or %s goes back to the map."), SC_CANCEL, -1 } } },
	{ N_("Test the map in game"), nil, nil, "test play game server run join check", {
		{ N_("Test in game (%s) runs the map on a private open.mp server."), SC_TEST_IN_GAME, -1 },
		{ N_("Launch game joins it. After changes, Reload map in the Test server window."), -1, -1 },
		{ N_("Preferences > Test server picks the server package and port."), -1, -1 },
		{ N_("Map check (%s) lists what will break in game before you ship it."), SC_WINDOW_MAP_CHECK, -1 } } },
};
static int gHelpOpenTopic = -1;	// the command search opens this one in Help

static void
helpStepText(const HelpStep &step, char *buf, size_t size)
{
	snprintf(buf, size, _(step.text), step.key1 >= 0 ? uiKey(step.key1) : "", step.key2 >= 0 ? uiKey(step.key2) : "");
}

// One "How do I..." answer: a closed section with a few short steps.
static bool
uiHelpTopic(const char *title)
{
	return UiSection(title);
}

// ---- Search commands and help (Ctrl+K) -------------------------------------
// Every command of the shortcut list, the windows without a key, and the
// "How do I..." answers: type what you want to do, Enter runs it.
enum { SEARCH_COMMAND, SEARCH_WINDOW, SEARCH_HELP };
enum { WIN_MAP_SETTINGS, WIN_FULL_MAP, WIN_CAMERA_PATH, WIN_CLIENT_SCREENS, WIN_INTERIORS, WIN_TEXTDRAWS, WIN_TEST_SERVER, WIN_MULTIPLAYER,
	WIN_HISTORY, WIN_NAMAKA, WIN_HELP, WIN_WORKSPACE, WIN_PREFABS,
	// Menu commands with no shortcut of their own
	WIN_SWITCH_WORKSPACE, WIN_MERGE_PAWN, WIN_CUSTOM_MODEL, WIN_EXPORT_PAWN, WIN_EXPORT_TSTUDIO,
	WIN_LAUNCH_GAME, WIN_RELOAD_GAME, WIN_SAVED_SELECTIONS, WIN_ATTACHMENTS, WIN_KEYCAST, WIN_RADAR,
	WIN_BUILD_REPLAY, WIN_RESET_LAYOUT, WIN_PANELS_HOME };
// Its menu, so the search also teaches where each one lives.
struct SearchWindowEntry { int id; const char *name; const char *menu; const char *keywords; };
static const SearchWindowEntry gSearchWindows[] = {
	{ WIN_FULL_MAP, N_("Full Map"), N_("Game"), "radar gang zone gangzone map icon draw" },
	{ WIN_CAMERA_PATH, N_("Camera Path"), N_("Game"), "cutscene interpolate camera login animation" },
	{ WIN_CLIENT_SCREENS, N_("Client Screens"), N_("Map"), "dialog showplayerdialog menu createmenu gametext chat message bubble list tablist" },
	{ WIN_MAP_SETTINGS, N_("Map Settings"), N_("Game"), "gravity name tags nametag player markers stunt bonus interior entrances world bounds server" },
	{ WIN_INTERIORS, N_("Interiors"), N_("Game"), "interior inside house shop go" },
	{ WIN_TEXTDRAWS, N_("TextDraws"), N_("Map"), "textdraw td hud interface sprite" },
	{ WIN_TEST_SERVER, N_("Test Server"), N_("Game"), "test server game play open.mp" },
	{ WIN_MULTIPLAYER, N_("Multiplayer..."), N_("Game"), "together collaborate host join session friends" },
	{ WIN_HISTORY, N_("History"), N_("Edit"), "undo redo history steps" },
	{ WIN_NAMAKA, N_("Namaka (AI Assistant)"), N_("Windows"), "ai assistant claude codex agent" },
	{ WIN_HELP, N_("How Do I..."), N_("Help"), "help guide how documentation" },
	{ WIN_WORKSPACE, N_("Workspace Settings..."), N_("File"), "workspace server folder gamemodes" },
	{ WIN_PREFABS, N_("Prefabs"), N_("Windows"), "prefab community share reuse asset browser" },
	{ WIN_SWITCH_WORKSPACE, N_("Switch Workspace..."), N_("File"), "start screen workspace game folder gta path" },
	{ WIN_MERGE_PAWN, N_("Merge Pawn File..."), N_("File"), "import merge pwn inc texture studio db mta map ipl add" },
	{ WIN_CUSTOM_MODEL, N_("Custom Model..."), N_("File"), "import custom model dff txd addsimplemodel 0.3dl artconfig" },
	{ WIN_EXPORT_PAWN, N_("Selection as Pawn..."), N_("File"), "export selection pawn pwn code copy part" },
	{ WIN_EXPORT_TSTUDIO, N_("Map as Texture Studio .db..."), N_("File"), "export texture studio tstudio db loadmap" },
	{ WIN_LAUNCH_GAME, N_("Launch Game"), N_("Game"), "launch start game play join samp open.mp client" },
	{ WIN_RELOAD_GAME, N_("Reload Game Files..."), N_("File"), "reload restart game files img mod refresh" },
	{ WIN_SAVED_SELECTIONS, N_("Saved Selections"), N_("Edit"), "saved selections sets star remember group" },
	{ WIN_ATTACHMENTS, N_("Attachment Workspace"), N_("Game"), "attach attachment player skin vehicle setplayerattachedobject attachobjecttovehicle" },
	{ WIN_KEYCAST, N_("Show Pressed Keys"), N_("View"), "keys keycast record tutorial video" },
	{ WIN_RADAR, N_("Show Radar"), N_("View"), "radar minimap corner gang zones" },
	{ WIN_BUILD_REPLAY, N_("Build Replay"), N_("View"), "replay timelapse video build order showcase" },
	{ WIN_RESET_LAYOUT, N_("Reset Panel Layout"), N_("Windows"), "reset panels layout windows lost missing default" },
#if defined(_WIN32) && defined(RW_D3D9)
	{ WIN_PANELS_HOME, N_("Bring Panels Back to Main Window"), N_("Windows"), "panels lost missing monitor screen offscreen recover" },
#endif
};

struct SearchEntry
{
	int kind, id;
	std::string label, detail;
	std::string hay;	// lower case: English and translated words
};

// Lower case for the languages the editor has: ASCII, Latin-1, Latin Extended-A,
// Romanian comma letters and Cyrillic. tolower alone leaves "О" and "Ç" as they are.
static std::string
searchLower(const std::string &text)
{
	std::string out;
	const char *p = text.c_str(), *end = p + text.size();
	while(p < end){
		unsigned int c = 0;
		int n = ImTextCharFromUtf8(&c, p, end);
		if(n <= 0)
			break;
		p += n;
		if((c >= 'A' && c <= 'Z') || (c >= 0xC0 && c <= 0xDE && c != 0xD7) || (c >= 0x410 && c <= 0x42F))
			c += 32;
		else if(c >= 0x400 && c <= 0x40F)
			c += 80;
		else if(c == 0x130)
			c = 'i';
		else if(c == 0x178)
			c = 0xFF;
		else if((c >= 0x100 && c <= 0x137) || (c >= 0x14A && c <= 0x177) || (c >= 0x218 && c <= 0x21B))
			c |= 1;
		else if(((c >= 0x139 && c <= 0x148) || (c >= 0x179 && c <= 0x17E)) && (c & 1))
			c++;
		char utf8[5];
		out.append(utf8, ImTextCharToUtf8(utf8, c));
	}
	return out;
}

static void
searchBuild(std::vector<SearchEntry> &entries)
{
	entries.clear();
	for(int a = 0; a < SC_NUM_ACTIONS; a++){
		const ShortcutInfo *info = GetShortcutInfo(a);
		if(info == nil || a == SC_COMMAND_SEARCH || info->repeat)
			continue;	// repeats (nudges, zoom steps) mean nothing from a list
		SearchEntry e;
		e.kind = SEARCH_COMMAND;
		e.id = a;
		e.label = _(info->name);
		e.detail = std::string(_(info->section)) + (ShortcutLabel(a)[0] ? std::string("   ") + ShortcutLabel(a) : "");
		e.hay = searchLower(e.label + " " + info->name + " " + _(info->section) + " " + info->section);
		entries.push_back(e);
	}
	for(const SearchWindowEntry &w : gSearchWindows){
		SearchEntry e;
		e.kind = SEARCH_WINDOW;
		e.id = w.id;
		e.label = _(w.name);
		char menu[96];
		snprintf(menu, sizeof(menu), _("%s menu"), _(w.menu));
		e.detail = menu;
		e.hay = searchLower(e.label + " " + w.name + " " + w.keywords);
		entries.push_back(e);
	}
	for(int i = 0; i < (int)IM_ARRAYSIZE(gHelpTopics); i++){
		const HelpTopic &t = gHelpTopics[i];
		SearchEntry e;
		e.kind = SEARCH_HELP;
		e.id = i;
		e.label = std::string(_("How do I...")) + " " + _(t.title);
		e.detail = _("Help");
		e.hay = searchLower(e.label + " " + t.title + " " + t.keywords);
		for(const HelpStep &step : t.steps){
			if(step.text == nil)
				break;
			char line[512];
			helpStepText(step, line, sizeof(line));
			e.hay += " " + searchLower(line) + " " + searchLower(step.text);
		}
		entries.push_back(e);
	}
}

static void
searchRun(const SearchEntry &e)
{
	if(e.kind == SEARCH_COMMAND){
		uiRunShortcut(e.id);
		return;
	}
	if(e.kind == SEARCH_HELP){
		showHelpWindow = true;
		gHelpOpenTopic = e.id;
		return;
	}
	switch(e.id){
	case WIN_FULL_MAP: if(isSA()) RadarOpenMap(0); break;
	case WIN_CAMERA_PATH: showCameraPathWindow = true; break;
	case WIN_CLIENT_SCREENS: SetEditorWorkspaceMode(3); break;
	case WIN_INTERIORS: showInteriorsWindow = true; break;
	case WIN_MAP_SETTINGS: showMapSettingsWindow = true; break;
	case WIN_TEXTDRAWS: if(!InTextDrawMode()) EnterTextDrawMode(); break;
	case WIN_TEST_SERVER: showTestServerWindow = true; break;
	case WIN_MULTIPLAYER: showMultiplayerWindow = true; break;
	case WIN_HISTORY: showHistoryWindow = true; break;
	case WIN_NAMAKA: showNamakaWindow = true; break;
	case WIN_HELP: showHelpWindow = true; break;
	case WIN_WORKSPACE: gShowWorkspaceWindow = true; break;
	case WIN_SWITCH_WORKSPACE: ShowStartScreen(); break;
	case WIN_MERGE_PAWN: if(isSA()) gOpenImportPawn = true; break;
	case WIN_CUSTOM_MODEL: if(isSA()) OpenAddCustomModelDialog(nil); break;
	case WIN_EXPORT_PAWN:
		if(selection.first == nil) Toast(TOAST_SAVE, _("Selection as Pawn needs a selection."));
		else gOpenExportPawn = true;
		break;
	case WIN_EXPORT_TSTUDIO: if(isSA()) gOpenExportTStudio = true; break;
	case WIN_LAUNCH_GAME: if(isSA()) TestServerLaunchGame(); break;
	case WIN_RELOAD_GAME:
		finishTransformPanelEdit();
		if(!gConfirmReloadGame && !mapHasUnsavedChanges() &&
				   !TextDrawFileHasUnsavedChanges() && !SAPaths::HasDirtyAreas()) restartHaumeaFromUi();
		else gOpenReloadGame = true;
		break;
	case WIN_SAVED_SELECTIONS: showSavedSelectionsWindow = true; break;
	case WIN_KEYCAST: KeycastSetEnabled(!KeycastEnabled()); saveSaveSettings(); break;
	case WIN_RADAR: RadarSetEnabled(!RadarEnabled()); saveSaveSettings(); break;
	case WIN_BUILD_REPLAY: if(BuildReplayActive()) BuildReplayStop(); else BuildReplayStart(); break;
	case WIN_RESET_LAYOUT: uiResetPanelLayout(); break;
#if defined(_WIN32) && defined(RW_D3D9)
	case WIN_PANELS_HOME: BringEditorPanelsHome(); break;
#endif
	case WIN_ATTACHMENTS:
		if(!isSA()) break;
		if(IsAttachmentWorkspaceActive())
			CloseAttachmentWorkspace();
		else{
			ObjectInst *target = selection.first ? (ObjectInst*)selection.first->item : nil;
			if(target && !target->m_isVehicle && !IsPlayerAttachmentTarget(target))
				target = GetAttachParent(target);
			OpenAttachmentWorkspace(target, false);
		}
		break;
	case WIN_PREFABS:
		showBrowserWindow = true;
		gBrowserActiveTab = BROWSER_TAB_PREFABS;
		gBrowserTabRestorePending = true;	// the tab bar selects it
		break;
	}
}

static void
uiCommandSearch(void)
{
	static char query[96];
	static std::vector<SearchEntry> entries;
	static int cursor;
	if(gOpenCommandSearch){
		gOpenCommandSearch = false;
		query[0] = '\0';
		cursor = 0;
		searchBuild(entries);
		ImGui::OpenPopup("##command_search");
		if(!(gGettingStarted & GS_SEARCH)){
			gGettingStarted |= GS_SEARCH;
			saveSaveSettings();
		}
	}
	ImGuiViewport *vp = ImGui::GetMainViewport();
	float width = std::min(vp->Size.x - 40.0f, ImGui::GetFontSize()*36.0f);
	ImGui::SetNextWindowPos(ImVec2(vp->Pos.x + vp->Size.x*0.5f, vp->Pos.y + vp->Size.y*0.12f), ImGuiCond_Always, ImVec2(0.5f, 0.0f));
	ImGui::SetNextWindowSize(ImVec2(width, 0.0f));
	if(!ImGui::BeginPopup("##command_search"))
		return;
	if(ImGui::IsWindowAppearing())
		ImGui::SetKeyboardFocusHere();
	ImGui::SetNextItemWidth(-FLT_MIN);
	if(ImGui::InputTextWithHint("##command_search_query", TI(ICON_FA_MAGNIFYING_GLASS, "What do you want to do? (prefab, texture, camera...)"),
		query, sizeof(query)))
		cursor = 0;
	// Every word typed must be there; the label's own match goes first.
	std::vector<std::string> words;
	{
		std::string q = searchLower(query), word;
		for(size_t i = 0; i <= q.size(); i++){
			if(i == q.size() || q[i] == ' '){
				if(!word.empty()) words.push_back(word);
				word.clear();
			}else
				word += q[i];
		}
	}
	std::vector<int> found;
	if(!words.empty()){
		std::vector<int> second;
		std::string whole = searchLower(query);
		while(!whole.empty() && whole.back() == ' ') whole.pop_back();
		for(int i = 0; i < (int)entries.size(); i++){
			bool all = true;
			for(const std::string &w : words)
				all &= entries[i].hay.find(w) != std::string::npos;
			if(!all)
				continue;
			if(searchLower(entries[i].label).find(whole) != std::string::npos)
				found.push_back(i);
			else
				second.push_back(i);
		}
		found.insert(found.end(), second.begin(), second.end());
	}
	if((int)found.size() > 0){
		if(ImGui::IsKeyPressed(ImGuiKey_DownArrow)) cursor = std::min(cursor + 1, (int)found.size() - 1);
		if(ImGui::IsKeyPressed(ImGuiKey_UpArrow)) cursor = std::max(cursor - 1, 0);
	}
	cursor = std::min(cursor, std::max(0, (int)found.size() - 1));
	int run = -1;
	if(!found.empty() && (ImGui::IsKeyPressed(ImGuiKey_Enter) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter)))
		run = found[cursor];
	if(words.empty())
		ImGui::TextDisabled("%s", _("Type what you want to do: commands, windows and how-to answers come up."));
	else if(found.empty())
		ImGui::TextDisabled("%s", _("Nothing matches. Help > How Do I... and the user guide have more."));
	else{
		float rowH = ImGui::GetTextLineHeightWithSpacing();
		float listH = std::min((float)found.size(), 12.0f) * rowH + ImGui::GetStyle().WindowPadding.y*2.0f;
		if(ImGui::BeginChild("##command_search_results", ImVec2(0.0f, listH), ImGuiChildFlags_Borders)){
			for(int k = 0; k < (int)found.size(); k++){
				const SearchEntry &e = entries[found[k]];
				ImGui::PushID(k);
				const char *icon = e.kind == SEARCH_HELP ? ICON_FA_CIRCLE_QUESTION : e.kind == SEARCH_WINDOW ? ICON_FA_LAYER_GROUP : ICON_FA_BOLT;
				char label[256];
				snprintf(label, sizeof(label), "%s  %s", icon, e.label.c_str());
				if(ImGui::Selectable(label, k == cursor))
					run = found[k];
				if(k == cursor && (ImGui::IsKeyPressed(ImGuiKey_DownArrow) || ImGui::IsKeyPressed(ImGuiKey_UpArrow)))
					ImGui::SetScrollHereY();
				float dw = ImGui::CalcTextSize(e.detail.c_str()).x;
				ImGui::SameLine(ImGui::GetContentRegionMax().x - dw);
				ImGui::TextDisabled("%s", e.detail.c_str());
				ImGui::PopID();
			}
		}
		ImGui::EndChild();
	}
	if(ImGui::IsKeyPressed(ImGuiKey_Escape) || run >= 0)
		ImGui::CloseCurrentPopup();
	ImGui::EndPopup();
	// Out of the popup: what it runs may open popups of its own.
	if(run >= 0)
		searchRun(entries[run]);
}

static void
uiHelpWindow(void)
{
	ImGui::SetNextWindowSize(ImVec2(ImGui::GetFontSize() * 30.0f, 0.0f), ImGuiCond_FirstUseEver);
	if(gHelpOpenTopic >= 0)
		ImGui::SetNextWindowFocus();
	ImGui::Begin(LI(ICON_FA_CIRCLE_QUESTION, "Help"), &showHelpWindow);
	// About.
	// Production says nothing; a beta release names its channel; a CI build
	// that isn't a release says what it is.
	if(strcmp(HAUMEA_CHANNEL, "beta") == 0)
		ImGui::Text(_("Haumea Studio %s, Beta channel"), HaumeaVersionDisplay());
	else if(strcmp(HAUMEA_CHANNEL, "production") == 0)
		ImGui::Text(_("Haumea Studio %s"), HaumeaVersionDisplay());
	else
		ImGui::Text(_("Haumea Studio %s (%s)"), HaumeaVersionDisplay(), HAUMEA_CHANNEL_DISPLAY);
	// A CI artifact (a main push or a pull request), not a release.
	if(strcmp(HAUMEA_CHANNEL, "dev") == 0 || strcmp(HAUMEA_CHANNEL, "pr") == 0)
		ImGui::TextDisabled(_("An unofficial build: it updates to the next official release."));
	ImGui::TextDisabled(_("The all-in-one editor for open.mp and SA-MP, by itsneufox."));
	if(ImGui::SmallButton(_("Licenses...")))
		showLicensesWindow = true;
	ImGui::SetItemTooltip(_("GNU GPL v2 or later, and the licenses of the components it includes."));

	UiHeading(_("How do I..."));
	if(ImGui::Button(TI(ICON_FA_MAGNIFYING_GLASS, "Search commands and help")))
		gOpenCommandSearch = true;
	ImGui::SetItemTooltip(_("Find any command or answer by typing what you want to do (%s)."), uiKey(SC_COMMAND_SEARCH));
	ImGui::SameLine();
	if(ImGui::Button(TI(ICON_FA_LIST_CHECK, "Getting started checklist"))){
		gGettingStarted = 0;
		gGettingStartedRead = true;
		gShowStartGuide = true;
		saveSaveSettings();
	}
	ImGui::SetItemTooltip("%s", _("Shows the first steps again, in the corner of the 3D view."));
	for(int i = 0; i < (int)IM_ARRAYSIZE(gHelpTopics); i++){
		const HelpTopic &t = gHelpTopics[i];
		if(gHelpOpenTopic == i)
			ImGui::SetNextItemOpen(true, ImGuiCond_Always);
		bool open = uiHelpTopic(_(t.title));
		if(gHelpOpenTopic == i){
			ImGui::SetScrollHereY(0.0f);
			gHelpOpenTopic = -1;
		}
		if(!open)
			continue;
		if(t.badge)
			UiBadge(_(t.badge), t.badgeTip ? _(t.badgeTip) : nil);
		for(const HelpStep &step : t.steps){
			if(step.text == nil)
				break;
			char line[512];
			helpStepText(step, line, sizeof(line));
			ImGui::BulletText("%s", line);
		}
	}

	UiHeading(_("More"));
	ImGui::TextLinkOpenURL(_("User guide"), "https://github.com/itsneufox/Haumea-Studio/blob/main/docs/USER_GUIDE.md");
	ImGui::SetItemTooltip(_("Setup, elements, NPCs, textdraws, testing and saving, with screenshots."));
	ImGui::SameLine();
	if(ImGui::Button(TI(ICON_FA_LIST, "Keyboard shortcuts")))
		showShortcutsWindow = true;
	ImGui::SetItemTooltip(_("Every command and its key (%s). Change them in Preferences > Shortcuts."),
		uiKey(SC_WINDOW_SHORTCUTS));
	ImGui::SameLine();
	ImGui::TextLinkOpenURL(_("Editor Discord"), "https://discord.gg/YSxtANrsB4");
	ImGui::SetItemTooltip(_("Help, bug reports and editor updates."));
	ImGui::SameLine();
	ImGui::TextLinkOpenURL(_("open.mp Discord"), "https://discord.gg/samp");
	ImGui::SetItemTooltip(_("Scripting and server help from the open.mp community."));

	ImGui::End();
}

static void
uiWeatherBox(const char *id, int *weather)
{
	int numWeathers = min(params.numWeathers, SAMP_NUM_WEATHERS);
	char preview[100];
	snprintf(preview, sizeof(preview), "%d - %s", *weather, params.weatherInfo[*weather].name);
	if(ImGui::BeginCombo(id, preview)){
		for(int n = 0; n < numWeathers; n++){
			bool is_selected = n == *weather;
			char str[100];
			snprintf(str, sizeof(str), "%d - %s", n, params.weatherInfo[n].name);
			if(ImGui::Selectable(str, is_selected))
				*weather = n;
			if(is_selected)
				ImGui::SetItemDefaultFocus();
		}
		ImGui::EndCombo();
	}
}

static void
advanceHour(int diff)
{
	currentHour += diff;
	if(currentHour >= 24)
		currentHour = 0;
	else if(currentHour < 0)
		currentHour = 23;
}

static void
advanceMinute(int diff)
{
	currentMinute += diff;
	if(currentMinute >= 60){
		currentMinute = 0;
		advanceHour(1);
	}else if(currentMinute < 0){
		currentMinute = 59;
		advanceHour(-1);
	}
}

static void
uiTimeWeather(void)
{
	float rowWidth = ImGui::GetContentRegionAvail().x;
	float spacing = ImGui::GetStyle().ItemSpacing.x;

	// The time of day: drag it across the day, or a preset, then exact.
	UiHeading(_("Time"));
	char clock[16];
	snprintf(clock, sizeof(clock), "%02d:%02d", currentHour, currentMinute);
	int totalMinute = currentHour*60 + currentMinute;
	ImGui::SetNextItemWidth(-FLT_MIN);
	if(ImGui::SliderInt("##TotalMinute", &totalMinute, 0, 24*60-1, clock)){
		currentHour = totalMinute/60;
		currentMinute = totalMinute%60;
	}
	static const struct { const char *name; int hour; } presets[] = {
		{ N_("Dawn"), 6 }, { N_("Noon"), 12 }, { N_("Dusk"), 20 }, { N_("Night"), 0 },
	};
	const char *presetNames[IM_ARRAYSIZE(presets)];
	int preset = -1;
	for(int i = 0; i < IM_ARRAYSIZE(presets); i++){
		presetNames[i] = _(presets[i].name);
		if(currentHour == presets[i].hour && currentMinute == 0)
			preset = i;
	}
	if(UiSegmented("##time_presets", presetNames, IM_ARRAYSIZE(presets), &preset) && preset >= 0){
		currentHour = presets[preset].hour;
		currentMinute = 0;
	}
	// Hour and minute side by side on one row.
	char timeId[32];
	UiFieldLabel(_("Time"), timeId, sizeof(timeId));
	rowWidth = ImGui::GetContentRegionAvail().x;
	ImGui::PushItemWidth(floorf((rowWidth - spacing) * 0.5f));
	ImGui::InputInt("##Hour", &currentHour, 1);
	advanceHour(0);
	ImGui::SetItemTooltip(_("Hour"));
	ImGui::SameLine();
	ImGui::InputInt("##Minute", &currentMinute, 1);
	advanceMinute(0);
	ImGui::SetItemTooltip(_("Minute"));
	ImGui::PopItemWidth();

	UiHeading(_("Weather"));
	char weatherId[32];
	UiFieldLabel(_("Weather"), weatherId, sizeof(weatherId));
	uiWeatherBox("##Weather", &Weather::oldWeather);
	Weather::newWeather = Weather::oldWeather;
	Weather::interpolation = 0.0f;
	extraColours = -1;

	// The same in Pawn, to copy; the editor only previews them.
	UiHeading(_("In game"));
	char code[128];
	snprintf(code, sizeof(code), "SetPlayerTime(playerid, %d, %d); SetPlayerWeather(playerid, %d);",
		currentHour, currentMinute, Weather::oldWeather);
	UiInfoRow("Pawn", code, _("The editor only previews these; they are not saved in the map."));
}

// What the 3D view shows and how it looks. Everything here only changes the
// editor's preview; none of it is saved in the map.
static void
uiView(void)
{
	UiHeading(_("Show"));
	UiCheckbox(_("Map elements"), &gRenderSampElements);
	ImGui::SetItemTooltip(_("3D text labels, gang zones and tags on pickups, actors,\nplayer classes and map icons."));
	UiCheckbox(_("Collisions"), &gRenderCollision);
	ImGui::SetItemTooltip(_("What players and vehicles actually collide with."));
	UiCheckbox(_("Particle effects"), &ParticlePreview::enabled);
	ImGui::SetItemTooltip(_("Animate fire, smoke, water and other particle objects in the viewport."));
	UiCheckbox(_("Focus my map"), &gFocusMyMap);
	ImGui::SetItemTooltip(_("Dims the game's buildings so your map's objects stand out."));
	gStreamDistance = clamp(gStreamDistance, 50.0f, 5000.0f);
	gFrameLimit = gFrameLimit <= 0 ? 0 : clamp(gFrameLimit, 30, 360);

	if(isSA()){
		UiHeading(_("Player view"));
		char playerViewLabel[64];
		snprintf(playerViewLabel, sizeof(playerViewLabel), _("As a player sees it (%s)##player_view"), uiKey(SC_PLAYER_VIEW));
		UiCheckbox(playerViewLabel, &gPlayerView);
		ImGui::SetItemTooltip(_("Previews virtual worlds, interiors, areas and client object limits.\nAll elements keep the stream distance set in Performance. Nothing is saved."));
		ImGui::BeginDisabled(!gPlayerView);
		UiInputInt(_("Virtual world"), &gPlayerViewWorld);
		if(gPlayerViewWorld < 0)
			gPlayerViewWorld = 0;
		ImGui::EndDisabled();
	}

	UiHeading(_("Selection"));
	UiCheckbox(_("Outline selected objects"), &gOutlineSelection);
	ImGui::SetItemTooltip(_("Draws the edges of selected and hovered objects, so invisible ones\n"
		"can be seen. Off leaves only the tint above."));
	char outlineLabel[64];
	snprintf(outlineLabel, sizeof(outlineLabel), _("Outline map objects (%s)##outline_map"), uiKey(SC_OUTLINE_OBJECTS));
	UiCheckbox(outlineLabel, &gOutlineMapObjects);

	// What most maps never need: debug drawing, the game's own display
	// rules, the path nodes (also in Nodes) and the selection tint.
	ImGui::Spacing();
	if(UiSection(L("Advanced"))){
		UiCheckbox(L("Object bounds"), &gRenderBounds);
		ImGui::SetItemTooltip(_("Shows collision bounding boxes without the collision mesh. Collisions takes precedence when both are enabled."));
		UiCheckbox(_("Water"), &gRenderWater);
		if(gameversion == GAME_SA)
			UiCheckbox(_("Animated objects"), &gPlayAnimations);
		UiCheckbox(_("Light coronas"), &gRenderLightEffects);
		ImGui::SetItemTooltip(_("Street lamp and building light coronas, as the client draws them."));
		UiCheckbox(_("Timed objects at any hour"), &gNoTimeCull);
		ImGui::SetItemTooltip(_("Objects the game only shows by day or by night are always drawn."));
		if(params.numAreas)
			UiCheckbox(_("Every interior at once"), &gNoAreaCull);
		ImGui::SetItemTooltip(_("Off draws only the interior set on the menu bar, like the client."));

		if(isSA()){
			UiHeading(_("NPC nodes (NODES*.DAT)"));
			UiCheckbox(_("Vehicle nodes"), &gRenderSaCarPaths);
			UiCheckbox(_("Ped nodes"), &gRenderSaPedPaths);
			ImGui::SetItemTooltip(_("The game's path nodes. open.mp NPCs follow them with NPC_PlayNode."));
			UiCheckbox(_("Node area grid"), &gRenderSaAreaGrid);
			ImGui::SetItemTooltip(_("The 8x8 grid of NODES0-63.DAT areas (750 units each).\nNodes cannot be moved across these boundaries."));
		}

		UiHeading(_("Selection"));
		UiSliderInt(_("Highlight"), &gSelectionHighlightOpacity, 0, 100, "%d%%");
		ImGui::SetItemTooltip(_("Opacity of the tint drawn on selected objects."));
	}
}

enum TransformPanelEditKind
{
	TRANSFORM_PANEL_NONE,
	TRANSFORM_PANEL_POSITION,
	TRANSFORM_PANEL_ROTATION
};

struct TransformPanelState
{
	ObjectInst *leader;
	bool relative;
	bool invalidWarningShown;
	int editKind;
	float position[3];
	float rotation[3];
	float validPosition[3];
	float validRotation[3];
	rw::V3d startLeaderPos;
	rw::Quat startLeaderRot;
	std::vector<UndoTransform> transforms;
};

struct TransformClipboard
{
	bool valid;
	rw::V3d position;
	rw::V3d rotationDegrees;
};

static TransformPanelState gTransformPanel = {};
static TransformClipboard gTransformClipboard = {};
static bool gTransformPanelDrawnThisFrame;

static void
copyTransformValues(float dst[3], const float src[3])
{
	dst[0] = src[0];
	dst[1] = src[1];
	dst[2] = src[2];
}

static bool
finiteTransformValues(const float values[3])
{
	return std::isfinite(values[0]) && std::isfinite(values[1]) && std::isfinite(values[2]);
}

static bool
finiteTransformVector(const rw::V3d &value)
{
	return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z);
}

static bool
finiteTransformRotation(const rw::Quat &value)
{
	return std::isfinite(value.x) && std::isfinite(value.y) &&
	       std::isfinite(value.z) && std::isfinite(value.w);
}

static void
refreshTransformPanel(ObjectInst *inst)
{
	gTransformPanel.leader = inst;
	if(inst == nil)
		return;
	rw::V3d degrees = GetInstanceRotationDegrees(inst);
	if(gTransformPanel.relative){
		gTransformPanel.position[0] = 0.0f;
		gTransformPanel.position[1] = 0.0f;
		gTransformPanel.position[2] = 0.0f;
		gTransformPanel.rotation[0] = 0.0f;
		gTransformPanel.rotation[1] = 0.0f;
		gTransformPanel.rotation[2] = 0.0f;
	}else{
		// Float noise reads as -0.00; show it as 0.
		auto clean = [](float v){ return fabsf(v) < 0.0005f ? 0.0f : v; };
		gTransformPanel.position[0] = inst->m_translation.x;
		gTransformPanel.position[1] = inst->m_translation.y;
		gTransformPanel.position[2] = inst->m_translation.z;
		gTransformPanel.rotation[0] = clean(degrees.x);
		gTransformPanel.rotation[1] = clean(degrees.y);
		gTransformPanel.rotation[2] = clean(degrees.z);
	}
	copyTransformValues(gTransformPanel.validPosition, gTransformPanel.position);
	copyTransformValues(gTransformPanel.validRotation, gTransformPanel.rotation);
}

static void
finishTransformPanelEdit(void)
{
	if(gTransformPanel.editKind == TRANSFORM_PANEL_NONE)
		return;
	CommitObjectTransformTargets(gTransformPanel.transforms);
	gTransformPanel.editKind = TRANSFORM_PANEL_NONE;
	gTransformPanel.invalidWarningShown = false;
	refreshTransformPanel(gTransformPanel.leader);
}

static bool
beginTransformPanelEdit(ObjectInst *inst, int editKind)
{
	if(gTransformPanel.editKind != TRANSFORM_PANEL_NONE)
		finishTransformPanelEdit();
	bool capped = false;
	if(!CaptureObjectTransformTargets(inst, gBatchEditSelection,
	   gTransformPanel.transforms, &capped))
		return false;
	if(capped)
		Toast(TOAST_SELECTION, _("Transform limited to first %d linked object(s)"), MAX_BATCH_OBJECTS);
	gTransformPanel.leader = inst;
	gTransformPanel.editKind = editKind;
	gTransformPanel.invalidWarningShown = false;
	gTransformPanel.startLeaderPos = inst->m_translation;
	gTransformPanel.startLeaderRot = inst->m_rotation;
	return true;
}

static void
rejectInvalidTransformValues(float values[3], const float validValues[3])
{
	copyTransformValues(values, validValues);
	if(!gTransformPanel.invalidWarningShown){
		Toast(TOAST_SELECTION, _("Transform values must be finite numbers"));
		gTransformPanel.invalidWarningShown = true;
	}
}

static bool
uiTransformVectorField(const char *label, float values[3], float speed,
	const char *format, const char *tooltip, const char *copiedName,
	bool *deactivatedAfterEdit, bool *copyClicked)
{
	ImGui::PushID(copiedName);
	bool changed = false;
	*deactivatedAfterEdit = false;
	const char *axes[] = { "X", "Y", "Z" };
	static const ImVec4 dark[3] = { ImVec4(0.90f, 0.33f, 0.29f, 1), ImVec4(0.36f, 0.73f, 0.45f, 1), ImVec4(0.44f, 0.65f, 0.94f, 1) };
	static const ImVec4 light[3] = { ImVec4(0.75f, 0.16f, 0.13f, 1), ImVec4(0.12f, 0.50f, 0.22f, 1), ImVec4(0.10f, 0.38f, 0.80f, 1) };
	float fs = ImGui::GetFontSize(), avail = ImGui::GetContentRegionAvail().x;
	float column = std::min(fs * 9.4f, avail * 0.42f);
	float copyWidth = ImGui::GetFrameHeight(), gap = 4.0f;
	// One row: the name, X Y Z side by side, the copy button. Narrower, the
	// name goes above and X Y Z keep their row; narrower still, a row each.
	bool beside = (avail - column - copyWidth - gap*3.0f) / 3.0f >= fs * 4.2f;
	bool row = beside || (avail - copyWidth - gap*3.0f) / 3.0f >= fs * 3.6f;
	float startX = ImGui::GetCursorPosX();
	ImGui::AlignTextToFramePadding();
	ImGui::TextDisabled("%s", label);
	if(beside){
		ImGui::SameLine();
		ImGui::SetCursorPosX(startX + column);
	}
	float fieldWidth = row ? floorf((avail - (beside ? column : 0.0f) - copyWidth - gap*3.0f) / 3.0f) : -FLT_MIN;
	for(int axis = 0; axis < 3; axis++){
		ImGui::PushID(axis);
		ImVec4 axisColour = UiThemeIsLight() ? light[axis] : dark[axis];
		if(row && axis)
			ImGui::SameLine(0.0f, gap);
		if(!row){
			ImGui::AlignTextToFramePadding();
			ImGui::TextColored(axisColour, "%s", axes[axis]);
			ImGui::SameLine(fs * 2.2f);
		}
		ImGui::SetNextItemWidth(fieldWidth);
		// The axis is the stripe's colour (the gizmo's), and the tooltip's.
		if(ImGui::DragFloat("##value", &values[axis], speed, 0.0f, 0.0f, format)) changed = true;
		{
			// The gizmo's colour as a line along the field's underside, inside it.
			ImVec2 lo = ImGui::GetItemRectMin(), hi = ImGui::GetItemRectMax();
			float inset = ImGui::GetStyle().FrameRounding;
			ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(lo.x + inset, hi.y - 3.0f), ImVec2(hi.x - inset, hi.y - 1.0f),
				ImGui::GetColorU32(axisColour), 1.0f);
		}
		*deactivatedAfterEdit |= ImGui::IsItemDeactivatedAfterEdit();
		ImGui::SetItemTooltip("%s: %s", axes[axis], tooltip);
		ImGui::PopID();
	}
	if(row)
		ImGui::SameLine(0.0f, gap);

	*copyClicked = ImGui::SmallButton(ICON_FA_COPY);
	if(*copyClicked){
		char text[128];
		snprintf(text, sizeof(text), "%.9g %.9g %.9g",
			values[0], values[1], values[2]);
		SetEditorClipboardText(text);
		gCopyableTextCopiedThisFrame = true;
		Toast(TOAST_COPY_PASTE, "%s", strcmp(copiedName, "Rotation") == 0 ? _("Rotation copied") : _("Position copied"));
	}
	ImGui::SetItemTooltip(_("Copy the visible X Y Z values"));
	ImGui::PopID();
	return changed;
}

static void
previewTransformPanelPosition(ObjectInst *inst)
{
	if(gTransformPanel.editKind != TRANSFORM_PANEL_POSITION &&
	   !beginTransformPanelEdit(inst, TRANSFORM_PANEL_POSITION))
		return;
	rw::V3d pos = {
		gTransformPanel.position[0],
		gTransformPanel.position[1],
		gTransformPanel.position[2]
	};
	if(gTransformPanel.relative)
		pos = add(gTransformPanel.startLeaderPos, pos);
	if(!finiteTransformVector(pos)){
		rejectInvalidTransformValues(gTransformPanel.position, gTransformPanel.validPosition);
		return;
	}
	// A GTA building's own coordinate typed as Pawn writes it (six decimals)
	// is its own float, not the nearest one to the text (13.648438 for the
	// IPL's 13.6484375): putting it back is no edit at all.
	if(!gTransformPanel.relative && IsPawnWorldObject(inst))
		for(int i = 0; i < 3; i++){
			float original = (&inst->m_origTranslation.x)[i];
			char typed[48], own[48];
			snprintf(typed, sizeof(typed), "%.6f", (&pos.x)[i]);
			snprintf(own, sizeof(own), "%.6f", original);
			if(strcmp(typed, own) == 0)
				(&pos.x)[i] = original;
		}
	PreviewObjectTransformTargets(inst, gTransformPanel.transforms, pos,
		gTransformPanel.startLeaderRot, UNDO_TRANSFORM_POS);
	copyTransformValues(gTransformPanel.validPosition, gTransformPanel.position);
}

static void
previewTransformPanelRotation(ObjectInst *inst)
{
	if(gTransformPanel.editKind != TRANSFORM_PANEL_ROTATION &&
	   !beginTransformPanelEdit(inst, TRANSFORM_PANEL_ROTATION))
		return;
	rw::V3d degrees = {
		gTransformPanel.rotation[0],
		gTransformPanel.rotation[1],
		gTransformPanel.rotation[2]
	};
	rw::Quat rotation = gTransformPanel.relative ?
		ApplyObjectRotationDelta(gTransformPanel.startLeaderRot, degrees,
			gGizmoSpace == GIZMO_WORLD) :
		MakeObjectRotationDegrees(degrees);
	if(!finiteTransformRotation(rotation)){
		rejectInvalidTransformValues(gTransformPanel.rotation, gTransformPanel.validRotation);
		return;
	}
	PreviewObjectTransformTargets(inst, gTransformPanel.transforms,
		gTransformPanel.startLeaderPos, rotation,
		UNDO_TRANSFORM_ROT);
	copyTransformValues(gTransformPanel.validRotation, gTransformPanel.rotation);
}

static void
applyTransformPanelValues(ObjectInst *inst, const rw::V3d &position,
	const rw::V3d &rotationDegrees, uint8 flags)
{
	finishTransformPanelEdit();
	if(!beginTransformPanelEdit(inst,
		(flags & UNDO_TRANSFORM_ROT) ? TRANSFORM_PANEL_ROTATION : TRANSFORM_PANEL_POSITION))
		return;
	PreviewObjectTransformTargets(inst, gTransformPanel.transforms, position,
		MakeObjectRotationDegrees(rotationDegrees), flags);
	finishTransformPanelEdit();
}

// How much rotation an instance has in SA-MP: objects turn on every axis;
// vehicles, actors, classes and NPCs only face a heading; the other
// elements have no rotation at all.
enum { UI_ROTATION_FULL, UI_ROTATION_HEADING, UI_ROTATION_NONE };

static int
uiRotationMode(const ObjectInst *inst)
{
	if(inst->m_isVehicle)
		return UI_ROTATION_HEADING;
	switch(GetSampElementKind(inst)){
	case SAMP_ELEMENT_OBJECT: return UI_ROTATION_FULL;
	case SAMP_ELEMENT_ACTOR:
	case SAMP_ELEMENT_CLASS:
	case SAMP_ELEMENT_NPC: return UI_ROTATION_HEADING;
	}
	return UI_ROTATION_NONE;
}

static void
uiTransformPanel(ObjectInst *inst)
{
	gTransformPanelDrawnThisFrame = true;
	int rotationMode = uiRotationMode(inst);
	// Delta editing is for object layouts; a heading is typed as it is.
	if(rotationMode != UI_ROTATION_FULL && gTransformPanel.relative){
		finishTransformPanelEdit();
		gTransformPanel.relative = false;
		refreshTransformPanel(inst);
	}
	if(gTransformPanel.leader != inst){
		finishTransformPanelEdit();
		refreshTransformPanel(inst);
	}else if(gTransformPanel.editKind == TRANSFORM_PANEL_NONE)
		refreshTransformPanel(inst);



	bool positionDeactivated = false;
	bool positionCopyClicked = false;
	bool positionChanged = uiTransformVectorField(
		gTransformPanel.relative ? _("Move by") : _("Position"),
		gTransformPanel.position, 0.1f, "%.3f",
		_("Drag to adjust. Double-click to enter an exact value."),
		"Position", &positionDeactivated, &positionCopyClicked);
	if(positionChanged){
		if(!finiteTransformValues(gTransformPanel.position))
			rejectInvalidTransformValues(gTransformPanel.position, gTransformPanel.validPosition);
		else
			previewTransformPanelPosition(inst);
	}
	if(positionDeactivated && gTransformPanel.editKind == TRANSFORM_PANEL_POSITION)
		finishTransformPanelEdit();
	if(positionCopyClicked)
		finishTransformPanelEdit();

	if(rotationMode == UI_ROTATION_HEADING){
		ImGui::TextUnformatted(_("Heading"));
		ImGui::SameLine(ImGui::GetFontSize() * 6.0f);
		ImGui::SetNextItemWidth(ImGui::GetFontSize() * 7.0f);
		if(ImGui::DragFloat("##heading", &gTransformPanel.rotation[2], 0.5f, 0.0f, 0.0f, "%.1f\xC2\xB0")){
			if(!finiteTransformValues(gTransformPanel.rotation))
				rejectInvalidTransformValues(gTransformPanel.rotation, gTransformPanel.validRotation);
			else
				previewTransformPanelRotation(inst);
		}
		ImGui::SetItemTooltip(_("The way it faces, in degrees (the Z rotation). Drag, or double-click to type."));
		if(ImGui::IsItemDeactivatedAfterEdit() && gTransformPanel.editKind == TRANSFORM_PANEL_ROTATION)
			finishTransformPanelEdit();
	}
	if(rotationMode != UI_ROTATION_FULL)
		return;

	bool rotationDeactivated = false;
	bool rotationCopyClicked = false;
	bool rotationChanged = uiTransformVectorField(
		gTransformPanel.relative ? _("Turn by") : _("Rotation"),
		gTransformPanel.rotation, 0.5f, "%.2f",
		gTransformPanel.relative ?
			_("Degrees. Drag to adjust, double-click to type. Delta rotation uses the World/Local axes.") :
			_("Degrees. Drag to adjust, double-click to type."),
		"Rotation", &rotationDeactivated, &rotationCopyClicked);
	if(rotationChanged){
		if(!finiteTransformValues(gTransformPanel.rotation))
			rejectInvalidTransformValues(gTransformPanel.rotation, gTransformPanel.validRotation);
		else
			previewTransformPanelRotation(inst);
	}
	if(rotationDeactivated && gTransformPanel.editKind == TRANSFORM_PANEL_ROTATION)
		finishTransformPanelEdit();
	if(rotationCopyClicked)
		finishTransformPanelEdit();

	// One row under the fields: Absolute | Delta, then the transform's
	// actions as small buttons.
	bool absolute = !gTransformPanel.relative;
	ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(1.0f, ImGui::GetStyle().ItemSpacing.y));
	bool toAbsolute = uiSegment(_("Absolute"), absolute);
	ImGui::SameLine();
	bool toDelta = uiSegment(_("Delta"), !absolute);
	ImGui::PopStyleVar();
	ImGui::SetItemTooltip(_("Delta values are offsets from the current transform and reset to zero after each edit."));
	if(toAbsolute || toDelta){
		finishTransformPanelEdit();
		gTransformPanel.relative = toDelta;
		refreshTransformPanel(inst);
	}
	ImGuiStyle &style = ImGui::GetStyle();
	float icon = ImGui::GetFrameHeight();
	float resetW = ImGui::CalcTextSize(_("Reset")).x + style.FramePadding.x*2.0f;
	float uprightW = ImGui::CalcTextSize(_("Upright")).x + style.FramePadding.x*2.0f;
	float actionsW = icon*2.0f + resetW + uprightW + style.ItemSpacing.x*3.0f;
	ImGui::SameLine();
	if(ImGui::GetContentRegionAvail().x >= actionsW)
		ImGui::SetCursorPosX(ImGui::GetWindowContentRegionMax().x - actionsW);
	else
		ImGui::NewLine();
	ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 0, 0, 0));
	if(ImGui::Button(ICON_FA_COPY "##copy_transform", ImVec2(icon, 0))){
		finishTransformPanelEdit();
		gTransformClipboard.valid = true;
		gTransformClipboard.position = inst->m_translation;
		gTransformClipboard.rotationDegrees = GetInstanceRotationDegrees(inst);
		char text[256];
		snprintf(text, sizeof(text),
			"Position %.9g %.9g %.9g\nRotation %.9g %.9g %.9g",
			gTransformClipboard.position.x, gTransformClipboard.position.y, gTransformClipboard.position.z,
			gTransformClipboard.rotationDegrees.x, gTransformClipboard.rotationDegrees.y,
			gTransformClipboard.rotationDegrees.z);
		SetEditorClipboardText(text);
		Toast(TOAST_COPY_PASTE, "%s", _("Copied the position and rotation"));
	}
	ImGui::SetItemTooltip("%s", _("Copy the position and rotation, to paste on another object."));
	ImGui::SameLine();
	// The system clipboard is read on the click, not every frame: on Wayland
	// each read of an empty one is a GLFW error.
	if(ImGui::Button(ICON_FA_PASTE "##paste_transform", ImVec2(icon, 0))){
		TransformClipboard systemClipboard = {};
		const char *clipboardText = ImGui::GetClipboardText();
		float px, py, pz, rx, ry, rz;
		if(clipboardText && sscanf(clipboardText, "Position %f %f %f\nRotation %f %f %f",
		   &px, &py, &pz, &rx, &ry, &rz) == 6){
			systemClipboard.position = { px, py, pz };
			systemClipboard.rotationDegrees = { rx, ry, rz };
			systemClipboard.valid = finiteTransformVector(systemClipboard.position) &&
				finiteTransformVector(systemClipboard.rotationDegrees);
		}
		const TransformClipboard &source = systemClipboard.valid ? systemClipboard : gTransformClipboard;
		if(source.valid)
			applyTransformPanelValues(inst, source.position,
				source.rotationDegrees, UNDO_TRANSFORM_POS | UNDO_TRANSFORM_ROT);
		else
			Toast(TOAST_SELECTION, "%s", _("Nothing to paste: Copy a position and rotation first."));
	}
	ImGui::SetItemTooltip("%s", _("Paste a copied position and rotation."));
	ImGui::PopStyleColor();
	ImGui::SameLine();
	if(ImGui::Button(_("Reset"), ImVec2(resetW, 0)))
		applyTransformPanelValues(inst, inst->m_translation, { 0.0f, 0.0f, 0.0f },
			UNDO_TRANSFORM_ROT);
	ImGui::SetItemTooltip(_("Set X, Y and Z rotation to zero."));
	ImGui::SameLine();
	if(ImGui::Button(_("Upright"), ImVec2(uprightW, 0))){
		rw::V3d degrees = GetObjectRotationDegrees(inst->m_rotation);
		applyTransformPanelValues(inst, inst->m_translation, { 0.0f, 0.0f, degrees.z },
			UNDO_TRANSFORM_ROT);
	}
	ImGui::SetItemTooltip(_("Remove tilt while preserving the object's Z heading."));
}

static rw::Geometry*
mostMaterials(rw::Clump *clump)
{
	rw::Geometry *most = nil;
	FORLIST(lnk, clump->atomics){
		rw::Geometry *geometry = rw::Atomic::fromClump(lnk)->geometry;
		if(geometry && (most == nil || geometry->matList.numMaterials > most->matList.numMaterials))
			most = geometry;
	}
	return most;
}

rw::Geometry*
GetModelMaterialGeometry(ObjectDef *obj)
{
	if(obj == nil)
		return nil;
	if(obj->m_type == ObjectDef::ATOMIC)
		return obj->m_atomics[0] ? obj->m_atomics[0]->geometry : nil;
	return obj->m_clump ? mostMaterials(obj->m_clump) : nil;
}

rw::Geometry*
GetInstanceMaterialGeometry(ObjectInst *inst)
{
	ObjectDef *obj = inst ? GetObjectDef(inst->m_objectId) : nil;
	if(obj == nil)
		return nil;
	if(inst->m_rwObject == nil)
		return GetModelMaterialGeometry(obj);
	if(obj->m_type == ObjectDef::ATOMIC)
		return ((rw::Atomic*)inst->m_rwObject)->geometry;
	return mostMaterials((rw::Clump*)inst->m_rwObject);
}

// edited (changed from before) as it applies to another object's slot: only
// what changed, unless that slot isn't of the same kind yet.
static ObjectMaterialOverride
uiMergedMaterial(ObjectInst *target, int slot, const ObjectMaterialOverride &before,
	const ObjectMaterialOverride &edited)
{
	const ObjectMaterialOverride *own = GetObjectMaterialOverride((const ObjectInst*)target, slot);
	if(own == nil || before.active != edited.active || before.textEnabled != edited.textEnabled ||
	   own->active != edited.active || own->textEnabled != edited.textEnabled)
		return edited;
	ObjectMaterialOverride merged = *own;
	// A texture is its model, TXD and name together.
	if(before.hasTexture != edited.hasTexture || before.sourceModel != edited.sourceModel ||
	   strcmp(before.txdName, edited.txdName) != 0 || strcmp(before.textureName, edited.textureName) != 0){
		merged.hasTexture = edited.hasTexture;
		merged.sourceModel = edited.sourceModel;
		merged.txdSlot = edited.txdSlot;
		memcpy(merged.txdName, edited.txdName, sizeof(merged.txdName));
		memcpy(merged.textureName, edited.textureName, sizeof(merged.textureName));
	}
#define MERGE(field) if(memcmp(&before.field, &edited.field, sizeof(before.field)) != 0) \
	memcpy(&merged.field, &edited.field, sizeof(merged.field))
	MERGE(color); MERGE(text); MERGE(font); MERGE(fontSize); MERGE(bold); MERGE(textColor);
	MERGE(backgroundColor); MERGE(alignment); MERGE(materialSize);
#undef MERGE
	return merged;
}

// The objects a material edit of inst's slot goes to: inst, and with "Edit
// all selected" every other selected object that has that slot.
static void
uiMaterialTargets(ObjectInst *inst, int slot, std::vector<ObjectInst*> &out)
{
	out.clear();
	out.push_back(inst);
	if(!gBatchEditSelection)
		return;
	for(CPtrNode *p = selection.first; p; p = p->next){
		ObjectInst *other = (ObjectInst*)p->item;
		if(other == inst || other->m_isDeleted || other->m_isVehicle || !IsPawnObjectEditable(other) ||
		   GetSampElementKind(other) != SAMP_ELEMENT_OBJECT)
			continue;
		rw::Geometry *geometry = GetInstanceMaterialGeometry(other);
		if(geometry && slot < geometry->matList.numMaterials)
			out.push_back(other);
	}
}

bool
GetBatchEditSelection(void)
{
	return gBatchEditSelection;
}

void
SetBatchEditSelection(bool on)
{
	gBatchEditSelection = on;
}

int
GetInstanceMaterialCount(ObjectInst *inst)
{
	rw::Geometry *geometry = GetInstanceMaterialGeometry(inst);
	return geometry ? geometry->matList.numMaterials : 0;
}

static bool
uiTxdChainContains(int txdSlot, int wantedSlot)
{
	for(int depth = 0; txdSlot >= 0 && depth < GetNumTxdSlots(); depth++){
		if(txdSlot == wantedSlot)
			return true;
		TxdDef *txd = GetTxdDef(txdSlot);
		if(txd == nil)
			break;
		txdSlot = txd->parentId;
	}
	return false;
}

static void
uiBuildMaterialTextureChoices(int txdSlot)
{
	gMaterialTextureChoices.clear();
	TxdDef *selectedTxd = GetTxdDef(txdSlot);
	if(selectedTxd == nil)
		return;
	if(!IsTxdLoaded(txdSlot))
		LoadTxd(txdSlot);
	if(!IsTxdLoaded(txdSlot))
		return;

	int sourceModel = -1;
	// Prefer a model that directly uses this TXD. If the user picked a parent
	// dictionary, use a model whose TXD inherits it so Pawn export has a model
	// ID that can resolve the texture.
	for(int i = 0; i < NUMOBJECTDEFS; i++){
		ObjectDef *obj = GetObjectDef(i);
		if(obj && obj->m_txdSlot == txdSlot){
			sourceModel = i;
			break;
		}
	}
	if(sourceModel < 0){
		for(int i = 0; i < NUMOBJECTDEFS; i++){
			ObjectDef *obj = GetObjectDef(i);
			if(obj && uiTxdChainContains(obj->m_txdSlot, txdSlot)){
				sourceModel = i;
				break;
			}
		}
	}

	// Child TXDs can inherit textures from their parents. List the full chain,
	// but retain the selected TXD as the lookup source so the preview and Pawn
	// export use the same dictionary name.
	for(int dictionarySlot = txdSlot, depth = 0;
	    dictionarySlot >= 0 && depth < GetNumTxdSlots(); depth++){
		TxdDef *txd = GetTxdDef(dictionarySlot);
		if(txd == nil || txd->txd == nil)
			break;
		for(int j = 0; j < GetTxdTextureCount(dictionarySlot); j++){
			rw::Texture *texture = GetTxdTexture(dictionarySlot, j);
			if(texture == nil || texture->name[0] == '\0')
				continue;
			bool duplicate = false;
			for(size_t k = 0; k < gMaterialTextureChoices.size(); k++)
				if(rw::strcmp_ci(gMaterialTextureChoices[k].textureName, texture->name) == 0){
					duplicate = true;
					break;
				}
			if(duplicate)
				continue;
			MaterialTextureChoice choice;
			memset(&choice, 0, sizeof(choice));
			choice.txdSlot = txdSlot;
			choice.sourceModel = sourceModel;
			choice.textureDictionarySlot = dictionarySlot;
			choice.textureIndex = j;
			strncpy(choice.txdName, selectedTxd->name, sizeof(choice.txdName)-1);
			strncpy(choice.textureName, texture->name, sizeof(choice.textureName)-1);
			gMaterialTextureChoices.push_back(choice);
		}
		dictionarySlot = txd->parentId;
	}
}

static void
uiInitMaterialOverrideFromBase(ObjectInst *inst, int slot, rw::Geometry *geometry,
	ObjectMaterialOverride *edited)
{
	if(inst == nil || edited == nil)
		return;
	InitObjectMaterialOverride(edited, inst->m_objectId);
	edited->active = true;
	ObjectDef *obj = GetObjectDef(inst->m_objectId);
	TxdDef *txd = obj ? GetTxdDef(obj->m_txdSlot) : nil;
	if(txd){
		strncpy(edited->txdName, txd->name, sizeof(edited->txdName)-1);
		edited->txdSlot = obj->m_txdSlot;
	}
	if(geometry && slot >= 0 && slot < geometry->matList.numMaterials){
		rw::Material *base = geometry->matList.materials[slot];
		if(base){
			// Leave the colour at 0 ("keep the model's colour"): any other value
			// strips the vertex lighting in game, like SA-MP does.
			if(base->texture){
				edited->hasTexture = true;
				strncpy(edited->textureName, base->texture->name,
					sizeof(edited->textureName)-1);
			}
		}
	}
}

static void
uiOpenMaterialTexturePopup(ObjectInst *inst, int slot)
{
	if(inst == nil)
		return;
	gMaterialTextureBrowserInst = inst;
	gMaterialTextureBrowserSlot = slot;
	uiInitMaterialOverrideFromBase(inst, slot, GetInstanceMaterialGeometry(inst),
		&gMaterialTextureBrowserInitial);
	ObjectDef *obj = GetObjectDef(inst->m_objectId);
	gMaterialTextureBrowserTxd = obj ? obj->m_txdSlot : -1;
	if(gMaterialTextureBrowserTxd >= 0 && !IsTxdLoaded(gMaterialTextureBrowserTxd))
		LoadTxd(gMaterialTextureBrowserTxd);
	uiBuildMaterialTextureChoices(gMaterialTextureBrowserTxd);
	gMaterialTextureFilter.Clear();
	gMaterialTxdFilter.Clear();
	// Open from uiMaterialTexturePopup after uiMaterialInfo has popped its
	// per-slot ID scope, so OpenPopup and BeginPopupModal share the same ID.
	gOpenMaterialTexturePopup = true;
}

static void
uiApplyMaterialTextureChoice(const MaterialTextureChoice &choice)
{
	if(gMaterialTextureBrowserInst == nil || gMaterialTextureBrowserSlot < 0)
		return;
	// The texture goes to the same slot of every selected object that has it,
	// each keeping its own colour and other settings; one undo step.
	std::vector<ObjectInst*> targets;
	uiMaterialTargets(gMaterialTextureBrowserInst, gMaterialTextureBrowserSlot, targets);
	UndoBeginGroup();
	for(ObjectInst *target : targets){
		ObjectMaterialOverride edited;
		const ObjectMaterialOverride *current = GetObjectMaterialOverride(target, gMaterialTextureBrowserSlot);
		if(current && (current->active || current->textEnabled))
			edited = *current;
		else if(target == gMaterialTextureBrowserInst)
			edited = gMaterialTextureBrowserInitial;
		else
			uiInitMaterialOverrideFromBase(target, gMaterialTextureBrowserSlot,
				GetInstanceMaterialGeometry(target), &edited);
		edited.active = true;
		edited.textEnabled = false;
		edited.hasTexture = true;
		edited.sourceModel = choice.sourceModel;
		edited.txdSlot = choice.txdSlot;
		strncpy(edited.txdName, choice.txdName, sizeof(edited.txdName)-1);
		edited.txdName[sizeof(edited.txdName)-1] = '\0';
		strncpy(edited.textureName, choice.textureName, sizeof(edited.textureName)-1);
		edited.textureName[sizeof(edited.textureName)-1] = '\0';
		SetObjectMaterialOverride(target, gMaterialTextureBrowserSlot, edited);
	}
	UndoEndGroup();
}

static void
uiMaterialTexturePopup(void)
{
	if(gOpenMaterialTexturePopup){
		ImGui::OpenPopup(L("Choose Material Texture"));
		gOpenMaterialTexturePopup = false;
	}
	if(gMaterialTextureBrowserInst == nil || gMaterialTextureBrowserSlot < 0)
		return;
	if(!ImGui::BeginPopupModal(L("Choose Material Texture"), nil, ImGuiWindowFlags_AlwaysAutoResize))
		return;

	// Typing searches every texture of every TXD by name ("white", "wood"...),
	// with no TXD to pick first; the TXD list below is for browsing one.
	static char globalQuery[64];
	static std::string lastQuery;
	static std::vector<TextureSearchResult> globalResults;
	static bool focusSearch;	// "All TXDs" in the list below
	const int globalLimit = 600;
	// The textures already on the map's objects, the ones most often wanted
	// again: one click puts one on this slot too.
	static std::vector<MaterialTextureChoice> used;
	if(ImGui::IsWindowAppearing()){
		used.clear();
		for(CPtrNode *p = instances.first; p && used.size() < 40; p = p->next){
			ObjectInst *inst = (ObjectInst*)p->item;
			if(inst->m_isDeleted)
				continue;
			for(int slot = 0; slot < MAX_PAWN_MATERIALS && used.size() < 40; slot++){
				const ObjectMaterialOverride *m = GetObjectMaterialOverride((const ObjectInst*)inst, slot);
				if(m == nil || !m->active || !m->hasTexture || m->textureName[0] == '\0' || m->txdSlot < 0)
					continue;
				bool seen = false;
				for(const MaterialTextureChoice &c : used)
					seen |= c.txdSlot == m->txdSlot && strcmp(c.textureName, m->textureName) == 0;
				if(seen)
					continue;
				MaterialTextureChoice c = {};
				c.txdSlot = c.textureDictionarySlot = m->txdSlot;
				c.sourceModel = m->sourceModel;
				c.textureIndex = -1;
				snprintf(c.txdName, sizeof(c.txdName), "%s", m->txdName);
				snprintf(c.textureName, sizeof(c.textureName), "%s", m->textureName);
				used.push_back(c);
			}
		}
	}
	if(ImGui::IsWindowAppearing() || focusSearch){
		ImGui::SetKeyboardFocusHere();
		focusSearch = false;
	}
	ImGui::SetNextItemWidth(520.0f);
	ImGui::InputTextWithHint("##material_search_all", TI(ICON_FA_MAGNIFYING_GLASS, "Search all textures (e.g. white)"),
		globalQuery, sizeof(globalQuery));
	bool searchingAll = strlen(globalQuery) >= 2;
	if(searchingAll && lastQuery != globalQuery){
		lastQuery = globalQuery;
		SearchTextures(globalQuery, globalLimit, globalResults);
	}
	if(searchingAll){
		if((int)globalResults.size() >= globalLimit)
			ImGui::TextDisabled(_("First %d textures found in all TXDs: type more to narrow it down."), globalLimit);
		else
			ImGui::TextDisabled(_("%d texture(s) found in all TXDs"), (int)globalResults.size());
		if(ImGui::BeginChild("##material_search_results", ImVec2(520.0f, 380.0f), true)){
			float availableWidth = ImGui::GetContentRegionAvail().x;
			int columns = clamp((int)(availableWidth / 112.0f), 1, 5);
			if(ImGui::BeginTable("##material_search_grid", columns,
				ImGuiTableFlags_SizingStretchSame | ImGuiTableFlags_BordersInnerV)){
				// Only the rows in view, and only a few TXDs read from disk a
				// frame: a short query matches hundreds of them. One line of
				// text a cell keeps the rows the same height for the clipper.
				int rows = ((int)globalResults.size() + columns - 1) / columns;
				int loadsLeft = 4;
				ImGuiListClipper clipper;
				clipper.Begin(rows);
				while(clipper.Step())
				for(int row = clipper.DisplayStart; row < clipper.DisplayEnd; row++)
				for(int col = 0; col < columns && (size_t)(row*columns + col) < globalResults.size(); col++){
					size_t i = (size_t)(row*columns + col);
					const TextureSearchResult &r = globalResults[i];
					ImGui::TableNextColumn();
					ImGui::PushID((int)i);
					rw::Texture *texture = nil;
					if(r.txdSlot >= 0 && (IsTxdLoaded(r.txdSlot) || loadsLeft-- > 0))
						texture = FindTextureInTxd(r.txdSlot, r.texture.c_str());
					bool clicked;
					if(texture && texture->raster)
						clicked = ImGui::ImageButton("##texture", (void*)(intptr_t)texture, ImVec2(80.0f, 64.0f));
					else
						clicked = ImGui::Button(_("No preview"), ImVec2(80.0f, 64.0f));
					ImGui::SetItemTooltip("%s\n%s %s, %s %d", r.texture.c_str(), _("TXD"), r.txd.c_str(), _("model"), r.model);
					ImGui::TextUnformatted(r.texture.c_str());
					ImGui::TextDisabled("%s", r.txd.c_str());
					if(clicked){
						MaterialTextureChoice choice = {};
						choice.txdSlot = r.txdSlot;
						choice.sourceModel = EditorModelId(r.model);
						choice.textureDictionarySlot = r.txdSlot;
						choice.textureIndex = -1;
						snprintf(choice.txdName, sizeof(choice.txdName), "%s", r.txd.c_str());
						snprintf(choice.textureName, sizeof(choice.textureName), "%s", r.texture.c_str());
						uiApplyMaterialTextureChoice(choice);
						globalQuery[0] = '\0';
						lastQuery.clear();
						ImGui::CloseCurrentPopup();
					}
					ImGui::PopID();
				}
				ImGui::EndTable();
			}
			if(globalResults.empty())
				ImGui::TextDisabled(_("No texture has that in its name or its TXD's name."));
		}
		ImGui::EndChild();
		if((uiDialogButtonsStart(1), uiDialogSecondary(_("Cancel")))){
			globalQuery[0] = '\0';
			lastQuery.clear();
			ImGui::CloseCurrentPopup();
		}
		ImGui::EndPopup();
		return;
	}
	if(!used.empty()){
		ImGui::TextDisabled(_("Used in this map:"));
		if(ImGui::BeginChild("##material_used", ImVec2(520.0f, 0.0f), ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY,
			ImGuiWindowFlags_HorizontalScrollbar)){
			int loadsLeft = 4;
			for(size_t i = 0; i < used.size(); i++){
				const MaterialTextureChoice &c = used[i];
				ImGui::PushID((int)i);
				if(i > 0)
					ImGui::SameLine();
				rw::Texture *texture = nil;
				if(IsTxdLoaded(c.txdSlot) || loadsLeft-- > 0)
					texture = FindTextureInTxd(c.txdSlot, c.textureName);
				bool clicked = texture && texture->raster ?
					ImGui::ImageButton("##used", (void*)(intptr_t)texture, ImVec2(56.0f, 48.0f)) :
					ImGui::Button(c.textureName, ImVec2(56.0f, 48.0f));
				ImGui::SetItemTooltip("%s\n%s %s", c.textureName, _("TXD"), c.txdName);
				if(clicked){
					uiApplyMaterialTextureChoice(c);
					ImGui::CloseCurrentPopup();
				}
				ImGui::PopID();
			}
		}
		ImGui::EndChild();
	}
	ImGui::TextDisabled(_("Or browse one TXD:"));

	// The previous and next TXD (those the TXD filter keeps), by the arrows
	// beside the list or the Left and Right keys, to look through them in turn.
	auto stepTxd = [](int dir){
		int n = GetNumTxdSlots();
		for(int k = 1, i = gMaterialTextureBrowserTxd; k <= n; k++){
			i = ((i < 0 && dir < 0 ? 0 : i) + dir + n) % n;
			TxdDef *txd = GetTxdDef(i);
			if(txd == nil || txd->name[0] == '\0' || !gMaterialTxdFilter.PassFilter(txd->name))
				continue;
			gMaterialTextureBrowserTxd = i;
			LoadTxd(i);
			uiBuildMaterialTextureChoices(i);
			gMaterialTextureFilter.Clear();
			return;
		}
	};
	if(ImGui::ArrowButton("##txd_previous", ImGuiDir_Left))
		stepTxd(-1);
	ImGui::SetItemTooltip("%s", _("Previous TXD (Left arrow)"));
	ImGui::SameLine(0.0f, 2.0f);
	if(ImGui::ArrowButton("##txd_next", ImGuiDir_Right))
		stepTxd(1);
	ImGui::SetItemTooltip("%s", _("Next TXD (Right arrow)"));
	ImGui::SameLine();
	if(!ImGui::GetIO().WantTextInput && ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows)){
		if(ImGui::IsKeyPressed(ImGuiKey_LeftArrow)) stepTxd(-1);
		if(ImGui::IsKeyPressed(ImGuiKey_RightArrow)) stepTxd(1);
	}
	TxdDef *selectedTxd = GetTxdDef(gMaterialTextureBrowserTxd);
	const char *txdPreview = selectedTxd ? selectedTxd->name : _("Select TXD...");
	if(UiBeginCombo("TXD", txdPreview)){
		gMaterialTxdFilter.Draw(_("Filter TXDs"), 220.0f);
		// For whoever looks for every texture here: the search above has them.
		if(ImGui::Selectable(TI(ICON_FA_MAGNIFYING_GLASS, "All TXDs: search every texture"))){
			focusSearch = true;
			ImGui::CloseCurrentPopup();
		}
		if(ImGui::BeginChild("##material_txd_list", ImVec2(500.0f, 180.0f), true)){
			for(int i = 0; i < GetNumTxdSlots(); i++){
				TxdDef *txd = GetTxdDef(i);
				if(txd == nil || txd->name[0] == '\0' ||
				   !gMaterialTxdFilter.PassFilter(txd->name))
					continue;
				ImGui::PushID(i);
				if(ImGui::Selectable(txd->name, i == gMaterialTextureBrowserTxd)){
					gMaterialTextureBrowserTxd = i;
					LoadTxd(i);
					uiBuildMaterialTextureChoices(i);
					gMaterialTextureFilter.Clear();
				}
				if(i == gMaterialTextureBrowserTxd)
					ImGui::SetItemDefaultFocus();
				ImGui::PopID();
			}
			ImGui::EndChild();
		}
		ImGui::EndCombo();
	}
	gMaterialTextureFilter.Draw(_("Filter"), 220.0f);
	ImGui::TextDisabled(_("Choose a TXD, preview its textures, then click one to assign it to this material slot."));
	ImGui::TextDisabled(_("%d texture(s)"), (int)gMaterialTextureChoices.size());
	bool textureChildVisible = ImGui::BeginChild("##material_texture_list", ImVec2(520.0f, 330.0f), true);
	if(textureChildVisible){
		float availableWidth = ImGui::GetContentRegionAvail().x;
		int columns = clamp((int)(availableWidth / 112.0f), 1, 5);
		if(ImGui::BeginTable("##material_texture_grid", columns,
			ImGuiTableFlags_SizingStretchSame | ImGuiTableFlags_BordersInnerV)){
		for(size_t i = 0; i < gMaterialTextureChoices.size(); i++){
			MaterialTextureChoice &choice = gMaterialTextureChoices[i];
			char label[MODELNAMELEN + PAWN_TEXTURE_NAME_LEN + 8];
			snprintf(label, sizeof(label), "%s:%s", choice.txdName, choice.textureName);
			if(!gMaterialTextureFilter.PassFilter(label))
				continue;
			ImGui::TableNextColumn();
			ImGui::PushID((int)i);
			rw::Texture *texture = GetTxdTexture(choice.textureDictionarySlot,
				choice.textureIndex);
			bool clicked;
			if(texture && texture->raster)
				clicked = ImGui::ImageButton("##texture",
					(void*)(intptr_t)texture, ImVec2(80.0f, 64.0f));
			else
				clicked = ImGui::Button(_("No preview"), ImVec2(80.0f, 64.0f));
			ImGui::TextWrapped("%s", choice.textureName);
			if(clicked){
				uiApplyMaterialTextureChoice(choice);
				ImGui::CloseCurrentPopup();
			}
			ImGui::PopID();
		}
		ImGui::EndTable();
		}
		if(gMaterialTextureChoices.empty())
			ImGui::TextDisabled(selectedTxd ? _("No textures found in this TXD or its parents.") : _("Select a TXD to see its textures."));
		else if(gMaterialTextureFilter.IsActive())
			ImGui::TextDisabled(_("Filtered texture names include the source TXD."));
	}
	ImGui::EndChild();
	if((uiDialogButtonsStart(1), uiDialogSecondary(_("Cancel"))))
		ImGui::CloseCurrentPopup();
	ImGui::EndPopup();
}

static void
uiTextureBrowserWindow(void)
{
	DrawTextureBrowserWindow(&showTextureBrowserWindow);
}

static const int uiMaterialSizeValues[] = {
	10, 20, 30, 40, 50, 60, 70, 80, 90, 100, 110, 120, 130, 140
};
static const char *uiMaterialSizeNames[] = {
	"32 x 32", "64 x 32", "64 x 64", "128 x 32", "128 x 64", "128 x 128",
	"256 x 32", "256 x 64", "256 x 128", "256 x 256", "512 x 64", "512 x 128",
	"512 x 256", "512 x 512"
};

static int
uiMaterialSizeIndex(int materialSize)
{
	for(int i = 0; i < IM_ARRAYSIZE(uiMaterialSizeValues); i++)
		if(uiMaterialSizeValues[i] == materialSize)
			return i;
	return 8; // OBJECT_MATERIAL_SIZE_256x128
}

static ImGuiTextFilter gMaterialFontFilter;

enum { UI_MATERIAL_ORIGINAL, UI_MATERIAL_TEXTURE, UI_MATERIAL_TEXT };

static int
uiMaterialMode(const ObjectMaterialOverride &material)
{
	if(material.textEnabled)
		return UI_MATERIAL_TEXT;
	return material.active ? UI_MATERIAL_TEXTURE : UI_MATERIAL_ORIGINAL;
}

// Explains how SA-MP resolves the slot's SetObjectMaterial call. Returns
// false when the game would not show what the user picked.
static bool
uiMaterialTextureStatus(const ObjectMaterialOverride &material, char *buf, size_t size)
{
	return CheckMaterialTexture(material, buf, size, true) == MATERIAL_TEXTURE_OK;
}

// A texture as a framed square, large when hovered, so a slot shows what it
// looks like and not only its name. Returns true when it was drawn.
static void
uiTexturePreviewBox(const char *caption, rw::Texture *tex, const char *name, float side)
{
	ImGui::BeginGroup();
	ImVec2 pos = ImGui::GetCursorScreenPos();
	ImGui::InvisibleButton(caption, ImVec2(side, side));
	bool hovered = ImGui::IsItemHovered();
	ImDrawList *dl = ImGui::GetWindowDrawList();
	dl->AddRectFilled(pos, ImVec2(pos.x + side, pos.y + side), IM_COL32(60, 60, 66, 255), 4.0f);
	if(tex)
		dl->AddImageRounded((ImTextureID)tex, pos, ImVec2(pos.x + side, pos.y + side),
			ImVec2(0, 0), ImVec2(1, 1), IM_COL32_WHITE, 4.0f);
	else{
		ImVec2 ts = ImGui::CalcTextSize("?");
		dl->AddText(ImVec2(pos.x + (side - ts.x)*0.5f, pos.y + (side - ts.y)*0.5f), IM_COL32(150, 150, 158, 255), "?");
	}
	dl->AddRect(pos, ImVec2(pos.x + side, pos.y + side), hovered ? IM_COL32(255, 220, 60, 255) : IM_COL32(20, 20, 24, 255),
		4.0f, 0, hovered ? 2.0f : 1.0f);
	ImGui::EndGroup();
	if(hovered){
		ImGui::BeginTooltip();
		if(tex)
			ImGui::Image((ImTextureID)tex, ImVec2(256, 256));
		ImGui::TextUnformatted(name && name[0] ? name : _("untextured"));
		if(tex)
			ImGui::TextDisabled("%d x %d", tex->raster ? tex->raster->width : 0, tex->raster ? tex->raster->height : 0);
		ImGui::EndTooltip();
	}
}

static void
uiStatusLine(bool ok, const char *text)
{
	if(ok)
		ImGui::TextDisabled("%s", text);
	else{
		ImGui::PushStyleColor(ImGuiCol_Text, UiSemanticColor(UI_COLOR_WARNING));
		ImGui::TextWrapped("%s", text);
		ImGui::PopStyleColor();
	}
}

static bool
uiMaterialFontPicker(ObjectMaterialOverride *material)
{
	bool changed = false;
	float buttonWidth = ImGui::GetFrameHeight();
	ImGui::SetNextItemWidth(ImGui::CalcItemWidth() - buttonWidth - ImGui::GetStyle().ItemInnerSpacing.x);
	if(ImGui::InputText("##font", material->font, sizeof(material->font)))
		changed = true;
	ImGui::SameLine(0.0f, ImGui::GetStyle().ItemInnerSpacing.x);
	if(ImGui::BeginCombo("##fontlist", "", ImGuiComboFlags_NoPreview | ImGuiComboFlags_HeightLarge)){
		if(ImGui::IsWindowAppearing())
			ImGui::SetKeyboardFocusHere();
		gMaterialFontFilter.Draw("##fontfilter", 220.0f);
		const std::vector<std::string> &families = GetMaterialFontFamilies();
		for(size_t i = 0; i < families.size(); i++){
			const char *family = families[i].c_str();
			if(!gMaterialFontFilter.PassFilter(family))
				continue;
			bool selected = rw::strcmp_ci(family, material->font) == 0;
			if(ImGui::Selectable(family, selected)){
				strncpy(material->font, family, sizeof(material->font)-1);
				material->font[sizeof(material->font)-1] = '\0';
				changed = true;
			}
			if(selected)
				ImGui::SetItemDefaultFocus();
		}
		if(families.empty())
			ImGui::TextDisabled(_("No font files found."));
		ImGui::EndCombo();
	}
	ImGui::SameLine(0.0f, ImGui::GetStyle().ItemInnerSpacing.x);
	ImGui::TextUnformatted(_("Font"));

	std::string description;
	int fontStatus = DescribeMaterialFont(material->font, material->bold, &description);
	if(fontStatus == MATERIAL_FONT_FOUND)
		ImGui::TextDisabled(_("Preview font: %s"), description.c_str());
	else if(fontStatus == MATERIAL_FONT_SUBSTITUTE){
		ImGui::TextDisabled(_("Preview font: %s (substitute)"), description.c_str());
		if(ImGui::IsItemHovered())
			ImGui::SetTooltip(_("\"%s\" is not installed here. This free font has the same letter widths,\n"
				"so the text fits as in game; the letter shapes differ a little."), material->font);
	}else{
		char text[512];
		snprintf(text, sizeof(text), _("\"%s\" is not installed here; the preview uses %s. "
			"Players without it get Windows' substitute font."), material->font, description.c_str());
		uiStatusLine(false, text);
	}
	if(strlen(material->font) >= 32)
		uiStatusLine(false, _("SA-MP rejects font names of 32 characters or more."));
	return changed;
}

// The user's fonts folder, made if it isn't there yet.
static void
uiOpenFontsFolder(void)
{
	std::string dir = GetMaterialUserFontsDir();
	if(dir.empty())
		return;
	EnsureParentDirectoriesForPath((dir + "/x").c_str());
	OpenInFileManager(dir);
}

static void
uiMaterialTextPreview(const ObjectMaterialOverride &material)
{
	rw::Texture *texture = GetObjectMaterialTextPreview(material);
	if(texture == nil || texture->raster == nil)
		return;
	int width = texture->raster->width, height = texture->raster->height;
	float maxWidth = min(ImGui::GetContentRegionAvail().x, 384.0f);
	float scale = min(maxWidth / width, 256.0f / height);
	ImVec2 size(width * scale, height * scale);
	// Checkerboard behind the texture so transparent backgrounds read clearly.
	ImVec2 origin = ImGui::GetCursorScreenPos();
	ImDrawList *draw = ImGui::GetWindowDrawList();
	const float cell = 8.0f;
	for(float y = 0.0f; y < size.y; y += cell)
		for(float x = 0.0f; x < size.x; x += cell){
			bool dark = ((int)(x/cell) + (int)(y/cell)) & 1;
			draw->AddRectFilled(ImVec2(origin.x + x, origin.y + y),
				ImVec2(origin.x + min(x + cell, size.x), origin.y + min(y + cell, size.y)),
				dark ? IM_COL32(90, 90, 90, 255) : IM_COL32(130, 130, 130, 255));
		}
	ImGui::Image((void*)(intptr_t)texture, size);
	ImGui::TextDisabled(_("%d x %d texture, as SA-MP renders it"), width, height);
}

// Copy materials / Paste materials (uiMaterialClipboardItems): every slot of
// one object, waiting to go onto others.
static ObjectMaterialOverride gMaterialClipboard[MAX_PAWN_MATERIALS];
static bool gMaterialClipboardFull;
static char gMaterialClipboardFrom[MODELNAMELEN];
static void uiCopyMaterials(ObjectInst *inst);
static int uiPasteMaterials(ObjectInst *inst);

static void
uiMaterialInfo(ObjectInst *inst)
{
	if(inst == nil)
		return;
	if(inst->m_isVehicle){
		ImGui::TextDisabled(_("Vehicle colors and respawn settings are in the Instance panel."));
		return;
	}
	ObjectDef *obj = GetObjectDef(inst->m_objectId);
	if(obj == nil)
		return;
	bool canEdit = IsPawnObjectEditable(inst);
	// A GTA world object says so in the header; its tooltip tells the rest.
	if(!canEdit)
		ImGui::TextDisabled(_("Material controls are locked for this object."));
	if(UiCheckbox(L("Show material indexes"), &gShowMaterialIndexes))
		BumpChangeSeq();
	ImGui::SetItemTooltip("%s", _("Paints each material slot of the selected objects with its number, white on green,\n"
		"as Texture Studio does, to see which part is which index. The game materials stay unchanged."));
	{
		std::vector<ObjectInst*> targets;
		uiMaterialTargets(inst, 0, targets);
		if(targets.size() > 1)
			ImGui::TextDisabled(_("Applies to %d selected (each slot to those that have it)."), (int)targets.size());
	}
	if(canEdit){
		// The whole look of one object onto others.
		float half = floorf((ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) * 0.5f);
		ImGui::BeginDisabled(!HasObjectMaterialOverrides(inst));
		if(ImGui::Button(TI(ICON_FA_COPY, "Copy materials"), ImVec2(half, 0)))
			uiCopyMaterials(inst);
		ImGui::EndDisabled();
		ImGui::SetItemTooltip("%s", _("Copies every slot's texture, colour and material text, to paste on other objects."));
		ImGui::SameLine();
		ImGui::BeginDisabled(!gMaterialClipboardFull);
		if(ImGui::Button(TI(ICON_FA_PASTE, "Paste materials"), ImVec2(-FLT_MIN, 0)))
			uiPasteMaterials(inst);
		ImGui::EndDisabled();
		if(gMaterialClipboardFull)
			ImGui::SetItemTooltip(_("The textures, colours and material text of %s, on the selected objects."),
				gMaterialClipboardFrom);
		else
			ImGui::SetItemTooltip("%s", _("Copy an object's materials first (right-click it > Materials > Copy Materials)."));
	}

	rw::Geometry *geometry = GetInstanceMaterialGeometry(inst);
	int materialCount = geometry ? geometry->matList.numMaterials : 0;
	if(materialCount <= 0){
		ImGui::TextDisabled(_("No material slots are loaded for this object yet."));
		return;
	}
	if(materialCount > MAX_PAWN_MATERIALS){
		ImGui::TextDisabled(_("This model has %d materials; SA-MP can only change the first %d."),
			materialCount, MAX_PAWN_MATERIALS);
		materialCount = MAX_PAWN_MATERIALS;
	}

	bool anyText = false;	// the font buttons are for text slots only
	for(int slot = 0; slot < materialCount; slot++){
		// A color edit can replace the instance's private geometry immediately.
		// Fetch it again after each slot instead of reading a freed geometry on
		// the next iteration of this same ImGui frame.
		geometry = GetInstanceMaterialGeometry(inst);
		if(geometry == nil || slot >= geometry->matList.numMaterials)
			break;
		ObjectMaterialOverride *material = GetObjectMaterialOverride(inst, slot);
		if(material == nil)
			continue;
		ImGui::PushID(slot);
		rw::Material *base = slot < geometry->matList.numMaterials
			? geometry->matList.materials[slot] : nil;
		ObjectDef *def = GetObjectDef(inst->m_objectId);
		rw::Geometry *baseGeometry = GetModelMaterialGeometry(def);
		if(baseGeometry && slot < baseGeometry->matList.numMaterials)
			base = baseGeometry->matList.materials[slot];
		const char *baseName = base && base->texture && base->texture->name[0]
			? base->texture->name : _("untextured");

		ObjectMaterialOverride edited = *material;
		bool changed = false;
		int mode = uiMaterialMode(edited);
		// The slot: its number on the left, what it shows on the right; the
		// model's own texture in the tooltip.
		ImGui::Spacing();
		ImGui::BeginDisabled(!canEdit);
		const char *modes[] = { _("Original"), _("Texture / color"), _("Text") };
		char slotLabel[48];
		snprintf(slotLabel, sizeof(slotLabel), _("Slot %d"), slot);
		bool flash = ImGui::Button(slotLabel);
		ImGui::SetItemTooltip("%s", _("Briefly highlight every face using this slot in the viewport."));
		ImGui::SameLine();
		ImGui::SetNextItemWidth(-FLT_MIN);
		bool modeChanged = ImGui::Combo("##mode", &mode, modes, IM_ARRAYSIZE(modes));
		ImGui::SetItemTooltip("%s", baseName);
		if(modeChanged){
			if(mode == UI_MATERIAL_ORIGINAL){
				edited.active = false;
				edited.textEnabled = false;
			}else if(mode == UI_MATERIAL_TEXTURE){
				if(!edited.active){
					ObjectMaterialOverride fresh;
					uiInitMaterialOverrideFromBase(inst, slot, geometry, &fresh);
					// Keep any text settings so switching back restores them.
					memcpy(fresh.text, edited.text, sizeof(fresh.text));
					memcpy(fresh.font, edited.font, sizeof(fresh.font));
					fresh.fontSize = edited.fontSize;
					fresh.bold = edited.bold;
					fresh.textColor = edited.textColor;
					fresh.backgroundColor = edited.backgroundColor;
					fresh.alignment = edited.alignment;
					fresh.materialSize = edited.materialSize;
					edited = fresh;
				}
				edited.active = true;
				edited.textEnabled = false;
			}else{
				edited.textEnabled = true;
				if(edited.text[0] == '\0')
					strncpy(edited.text, "Text", sizeof(edited.text)-1);
			}
			changed = true;
		}

		// What the slot looks like now: the model's own texture and, when it is
		// replaced, the chosen one.
		{
			float side = ImGui::GetFontSize()*3.6f;
			uiTexturePreviewBox("##orig_tex", base ? base->texture : nil, baseName, side);
			if(mode == UI_MATERIAL_TEXTURE && edited.hasTexture){
				rw::Texture *chosen = nil;
				if(edited.sourceModel > 0 && edited.txdName[0] && edited.textureName[0]){
					int txdSlot = FindTxdSlot(edited.txdName);
					if(txdSlot >= 0)
						chosen = FindTextureInTxd(txdSlot, edited.textureName);
				}
				ImGui::SameLine();
				ImGui::AlignTextToFramePadding();
				ImGui::TextDisabled("->");
				ImGui::SameLine();
				uiTexturePreviewBox("##new_tex", chosen, edited.sourceModel == 0 ? _("blank white") : edited.textureName, side);
			}
		}
		if(mode == UI_MATERIAL_TEXTURE){
			if(ImGui::Button(_("Browse textures..."), ImVec2(-FLT_MIN, 0)))
				uiOpenMaterialTexturePopup(inst, slot);
			int model = edited.hasTexture ? edited.sourceModel : -1;
			if(UiInputInt(_("Model ID"), &model)){
				model = clamp(model, -1, 65534);
				edited.hasTexture = model >= 0;
				edited.sourceModel = model;
				changed = true;
			}
			ImGui::SetItemTooltip(_("-1 keeps the original texture, 0 is SA-MP's blank white texture.\n"
				"Otherwise SA-MP loads this model so its TXD is available."));
			// Whether it resolves in game: said only when it doesn't; when it
			// does, the Texture field's tooltip says what loads it.
			char status[512];
			bool ok = uiMaterialTextureStatus(edited, status, sizeof(status));
			if(edited.hasTexture && edited.sourceModel > 0){
				if(UiInputText("TXD", edited.txdName, sizeof(edited.txdName))) changed = true;
				if(UiInputText(_("Texture"), edited.textureName, sizeof(edited.textureName))) changed = true;
				if(ok && status[0])
					ImGui::SetItemTooltip("%s", status);
			}
			if(!ok)
				uiStatusLine(false, status);

			bool recolor = edited.color.red || edited.color.green ||
				edited.color.blue || edited.color.alpha;
			if(UiCheckbox(_("Change color"), &recolor)){
				edited.color = recolor ? rw::RGBA{ 255, 255, 255, 255 } : rw::RGBA{ 0, 0, 0, 0 };
				changed = true;
			}
			if(recolor){
				// Its own row under the switch: the switch fills its row, so
				// anything on the same line would sit past the panel's edge.
				rw::RGBAf tint;
				convColor(&tint, &edited.color);
				if(UiColorEdit4(_("Colour"), &tint.red, ImGuiColorEditFlags_AlphaBar)){
					convColor(&edited.color, &tint);
					if(!(edited.color.red || edited.color.green || edited.color.blue || edited.color.alpha))
						edited.color.alpha = 1;	// 0x00000000 would mean "no change"
					changed = true;
				}
				ImGui::SetItemTooltip("%s", _("As in game, a color removes the object's vertex lighting and reflections."));
			}
		}else if(mode == UI_MATERIAL_TEXT){
			anyText = true;
			// A box of several lines: its name above it.
			ImGui::TextDisabled("%s", _("Text"));
			if(ImGui::InputTextMultiline("##material_text", edited.text, sizeof(edited.text), ImVec2(-FLT_MIN, 70.0f)))
				changed = true;
			ImGui::SetItemTooltip("%s", _("{RRGGBB} switches color (opaque) for the following text. Enter starts a new line."));
			if(edited.text[0] == '\0')
				uiStatusLine(false, _("SA-MP ignores material text calls with empty text."));
			if(uiMaterialFontPicker(&edited)) changed = true;
			if(UiSliderInt(_("Font size"), &edited.fontSize, 1, 255)) changed = true;
			int materialSizeIndex = uiMaterialSizeIndex(edited.materialSize);
			if(UiCombo(_("Material size"), &materialSizeIndex, uiMaterialSizeNames,
				IM_ARRAYSIZE(uiMaterialSizeNames))){
				edited.materialSize = uiMaterialSizeValues[materialSizeIndex];
				changed = true;
			}
			const char *alignments[] = { _("Left (top)"), _("Center (middle)"), _("Right (top)") };
			if(UiCombo(_("Alignment"), &edited.alignment, alignments, IM_ARRAYSIZE(alignments))) changed = true;
			if(UiCheckbox(_("Bold"), &edited.bold)) changed = true;
			rw::RGBAf textColor;
			convColor(&textColor, &edited.textColor);
			if(UiColorEdit4(_("Text color"), &textColor.red, ImGuiColorEditFlags_AlphaBar)){
				convColor(&edited.textColor, &textColor);
				changed = true;
			}
			rw::RGBAf backgroundColor;
			convColor(&backgroundColor, &edited.backgroundColor);
			if(UiColorEdit4(_("Background"), &backgroundColor.red, ImGuiColorEditFlags_AlphaBar)){
				convColor(&edited.backgroundColor, &backgroundColor);
				changed = true;
			}
			uiMaterialTextPreview(edited);
		}
		if(changed){
			// The same slot of every selected object that has it, one undo step.
			std::vector<ObjectInst*> targets;
			uiMaterialTargets(inst, slot, targets);
			ObjectMaterialOverride before = *material;	// the first Set below may free it
			UndoBeginGroup();
			for(ObjectInst *target : targets)
				SetObjectMaterialOverride(target, slot, target == inst ? edited :
					uiMergedMaterial(target, slot, before, edited));
			UndoEndGroup();
		}
		if(flash){
			std::vector<ObjectInst*> targets;
			uiMaterialTargets(inst, slot, targets);
			FlashMaterialSlot(targets, slot);
		}
		ImGui::EndDisabled();
		ImGui::PopID();
	}

	if(!anyText)
		return;
	ImGui::Spacing();
	float fontButton = floorf((ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) * 0.5f);
	if(ImGui::Button(_("Rescan fonts"), ImVec2(fontButton, 0))){
		RescanMaterialFonts();
		RefreshMaterialTextTextures();
	}
	ImGui::SetItemTooltip(_("Searches your fonts folder, the GTA folder (SA-MP's fonts), the Wine prefix's\n"
		"Windows\\Fonts and the system font folders again."));
	ImGui::SameLine();
	if(ImGui::Button(_("Open fonts folder"), ImVec2(fontButton, 0)))
		uiOpenFontsFolder();
	ImGui::SetItemTooltip(_("Your fonts folder: SA-MP's fonts and the free stand-ins are put there;\n"
		"add other .ttf files to it, then Rescan fonts."));
}


static ImVec4
vehicleColourVec(int index)
{
	uint32 c = GetSampVehicleColour(index);
	return ImVec4((c >> 24 & 0xFF)/255.0f, (c >> 16 & 0xFF)/255.0f, (c >> 8 & 0xFF)/255.0f, 1.0f);
}

// SA-MP's 256 vehicle colours as swatches; -1 is random.
static bool
uiVehicleColourPicker(const char *label, int *colour)
{
	bool changed = false;
	ImGui::PushID(label);
	char unusedId[128];
	UiFieldLabel(label, unusedId, sizeof(unusedId));	// its name in the left column
	ImVec2 swatch(ImGui::GetFrameHeight(), ImGui::GetFrameHeight());
	if(*colour < 0){
		if(ImGui::Button("?", swatch))
			ImGui::OpenPopup("colours");
	}else if(ImGui::ColorButton("##current", vehicleColourVec(*colour), ImGuiColorEditFlags_NoTooltip, swatch))
		ImGui::OpenPopup("colours");
	ImGui::SetItemTooltip(_("Pick a colour"));
	ImGui::SameLine();
	ImGui::SetNextItemWidth(-FLT_MIN);
	int value = *colour;
	if(ImGui::InputInt("##value", &value)){
		*colour = clamp(value, -1, 255);
		changed = true;
	}
	if(ImGui::BeginPopup("colours")){
		if(ImGui::Button(_("Random (-1)"))){
			*colour = -1;
			changed = true;
			ImGui::CloseCurrentPopup();
		}
		ImGui::SameLine();
		ImGui::TextDisabled(_("0-127 are the game's, 128-255 SA-MP's"));
		ImVec2 cell(ImGui::GetFontSize() * 1.2f, ImGui::GetFontSize() * 1.2f);
		ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(2.0f, 2.0f));
		for(int i = 0; i < 256; i++){
			if(i % 16)
				ImGui::SameLine();
			ImGui::PushID(i);
			bool current = i == *colour;
			if(current)
				ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 2.0f);
			if(ImGui::ColorButton("##c", vehicleColourVec(i), ImGuiColorEditFlags_NoTooltip |
			   (current ? 0 : ImGuiColorEditFlags_NoBorder), cell)){
				*colour = i;
				changed = true;
				ImGui::CloseCurrentPopup();
			}
			if(current)
				ImGui::PopStyleVar();
			ImGui::SetItemTooltip("%d", i);
			ImGui::PopID();
		}
		ImGui::PopStyleVar();
		ImGui::EndPopup();
	}
	ImGui::PopID();
	return changed;
}

// The condition as the panel shows it; what changed is set in `changed`,
// for the other selected vehicles too.
static bool
uiVehicleCondition(VehicleCondition &c, VehicleCondition &changed)
{
	bool any = false;
	// Labelled on the left like the panel's other fields.
	auto combo = [](const char *label, int *value, const char *const *items, int count){
		bool picked = false;
		if(UiBeginCombo(label, *value >= 0 && *value < count ? items[*value] : "?")){
			for(int i = 0; i < count; i++)
				if(ImGui::Selectable(items[i], i == *value) && i != *value){
					*value = i;
					picked = true;
				}
			ImGui::EndCombo();
		}
		return picked;
	};
	// `swap`: windows, whose call has open as 0.
	auto choice = [&](const char *label, int &value, int &mark, const char *off, const char *on, bool swap){
		const char *items[] = { _("Not set"), off, on };
		int shown = swap && value ? 3 - value : value;
		if(combo(label, &shown, items, 3)){
			value = swap && shown ? 3 - shown : shown;
			mark = 1;
			any = true;
		}
	};
	choice(_("Engine"), c.params[0], changed.params[0], _("Turned off"), _("Turned on"), false);
	choice(_("Headlights"), c.params[1], changed.params[1], _("Turned off"), _("Turned on"), false);
	choice(_("Alarm"), c.params[2], changed.params[2], _("Turned off"), _("Turned on"), false);
	choice(_("Locks"), c.params[3], changed.params[3], _("Unlocked"), _("Locked"), false);
	choice(_("Bonnet"), c.params[4], changed.params[4], _("Closed"), _("Opened"), false);
	choice(_("Boot"), c.params[5], changed.params[5], _("Closed"), _("Opened"), false);
	choice(_("Arrow above it"), c.params[6], changed.params[6], _("Hidden"), _("Shown"), false);
	ImGui::SetItemTooltip("%s", _("The yellow objective arrow (SetVehicleParamsEx)."));
	if(UiDragFloat(_("Vehicle health"), &c.health, 5.0f, 0.0f, 10000.0f, c.health > 0.0f ? "%.0f" : _("default"))){
		c.health = max(c.health, 0.0f);
		changed.health = 1.0f;
		any = true;
	}
	ImGui::SetItemTooltip("%s", _("SetVehicleHealth. 0 keeps the default, 1000. Under 250 it burns."));

	const char *seats[] = { _("Driver"), _("Passenger"), _("Rear left"), _("Rear right") };
	ImGui::SeparatorText(_("Car doors"));
	ImGui::PushID("doors");
	for(int i = 0; i < 4; i++)
		choice(seats[i], c.doors[i], changed.doors[i], _("Closed"), _("Opened"), false);
	ImGui::PopID();
	ImGui::SeparatorText(_("Car windows"));
	ImGui::PushID("windows");
	for(int i = 0; i < 4; i++)
		choice(seats[i], c.windows[i], changed.windows[i], _("Closed"), _("Opened"), true);
	ImGui::PopID();

	ImGui::SeparatorText(_("Damage"));
	ImGui::PushID("damage");
	// The bits of one part; `mark` collects the bits that changed.
	auto part = [&](const char *label, int word, int shift, int mask, const char *const *items, int count){
		int value = ((uint32)c.damage[word] >> shift) & mask;
		if(combo(label, &value, items, count)){
			c.damage[word] = (int)(((uint32)c.damage[word] & ~((uint32)mask << shift)) | ((uint32)value << shift));
			changed.damage[word] |= (int)((uint32)mask << shift);
			any = true;
		}
	};
	const char *panelStates[] = { _("Whole"), _("Damaged"), _("Badly damaged"), _("Missing") };
	const char *doorStates[] = { _("Whole"), _("Opened"), _("Damaged"), _("Damaged and open"), _("Missing") };
	const char *panels[] = { _("Front left wing"), _("Front right wing"), _("Rear left wing"), _("Rear right wing"),
		_("Windscreen"), _("Front bumper"), _("Rear bumper") };
	const char *doors[] = { _("Bonnet"), _("Boot"), _("Driver door"), _("Passenger door") };
	for(int i = 0; i < 4; i++)
		part(doors[i], 1, i*8, 0xFF, doorStates, IM_ARRAYSIZE(doorStates));
	for(int i = 0; i < 7; i++)
		part(panels[i], 0, i*4, 0xF, panelStates, IM_ARRAYSIZE(panelStates));
	auto flag = [&](const char *label, int word, int bit){
		bool on = (c.damage[word] & bit) != 0;
		if(UiCheckbox(label, &on)){
			c.damage[word] = on ? c.damage[word] | bit : c.damage[word] & ~bit;
			changed.damage[word] |= bit;
			any = true;
		}
	};
	flag(_("Left headlight broken"), 2, 1);
	flag(_("Right headlight broken"), 2, 4);
	flag(_("Rear lights broken"), 2, 64);
	flag(_("Front left tyre flat"), 3, 8);
	flag(_("Rear left tyre flat"), 3, 4);
	flag(_("Front right tyre flat"), 3, 2);
	flag(_("Rear right tyre flat"), 3, 1);
	ImGui::SetItemTooltip("%s", _("On a bike, this is the rear tyre and the front right one is the front tyre."));
	ImGui::PopID();
	return any;
}

static void
uiVehicleSettings(ObjectInst *inst, std::vector<ObjectInst*> &selected, bool batch, bool canEdit)
{
	ImGui::BeginDisabled(!canEdit);
	bool isStatic = inst->m_vehicleStatic;
	int color1 = inst->m_vehicleColor1, color2 = inst->m_vehicleColor2;
	int respawn = inst->m_vehicleRespawnDelay;
	bool staticChanged = UiCheckbox(_("Static vehicle (AddStaticVehicleEx)"), &isStatic);
	if(IsTrainEngineModel(inst->m_objectId)){
		int ids = GetTrainVehicleIds(inst->m_objectId);
		// What it is in one quiet line; how it runs in the tooltip.
		char train[256];
		if(ids > 1)
			snprintf(train, sizeof(train), _("A train: the engine and 3 carriages behind it, %d vehicle ids. Only the engine is "
				"written; the game adds the carriages."), ids);
		else
			snprintf(train, sizeof(train), "%s", _("A tram: no carriages."));
		ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
		ImGui::TextWrapped("%s", train);
		ImGui::PopStyleColor();
		ImGui::SetItemTooltip("%s", _("It runs one way with an angle over 180 and the other way up to 180. Dragging "
			"slides it along the track (hold Alt to move it freely)."));
		if(!isStatic)
			ImGui::TextColored(UiSemanticColor(UI_COLOR_WARNING), _("Trains need Static vehicle: open.mp's CreateVehicle refuses them."));
	}
	bool color1Changed = uiVehicleColourPicker("Colour 1", &color1);
	ImGui::SetItemTooltip(_("A vehicle colour, 0-255. -1 picks one at random when it spawns."));
	bool color2Changed = uiVehicleColourPicker("Colour 2", &color2);
	ImGui::SetItemTooltip(_("A vehicle colour, 0-255. -1 picks one at random when it spawns."));
	bool respawnChanged = UiInputInt(_("Respawn delay"), &respawn);
	ImGui::SetItemTooltip(_("Seconds. -1 with a static vehicle writes AddStaticVehicle."));

	// Paintjob: only models with <model>1.txd have one.
	int numPaintjobs = GetVehiclePaintjobCount(inst->m_objectId);
	int paintjob = inst->m_vehiclePaintjob;
	bool paintjobChanged = false;
	if(numPaintjobs > 0){
		const char *labels[] = { _("None"), _("Paintjob 0"), _("Paintjob 1"), _("Paintjob 2") };
		if(UiBeginCombo(_("Paintjob"), labels[clamp(paintjob, 0, 3)])){
			for(int i = 0; i <= numPaintjobs; i++)
				if(ImGui::Selectable(labels[i], i == paintjob)){
					paintjob = i;
					paintjobChanged = true;
				}
			ImGui::EndCombo();
		}
		ImGui::SetItemTooltip(_("ChangeVehiclePaintjob. Colour 1 tints parts of some paintjobs."));
	}

	char plate[VEHICLE_PLATE_LEN];
	memcpy(plate, inst->m_vehiclePlate, sizeof(plate));
	bool plateChanged = UiInputTextWithHint(_("Number plate"), _("default"), plate, sizeof(plate));
	ImGui::SetItemTooltip(_("SetVehicleNumberPlate, up to 32 characters. Empty keeps the game's plate. GTA's preview displays the first 8 characters."));

	// Parts: one per slot, only those that fit this model.
	int changedSlot = -1, changedComponent = 0;
	if(UiSection(L("Tuning parts"))){
		bool any = false;
		for(int slot = 0; slot < VEHICLE_MOD_SLOTS; slot++){
			int current = inst->m_vehicleMods[slot];
			bool fits = false;
			for(int c = 1000; c <= 1193 && !fits; c++)
				fits = GetVehicleComponentSlot(c) == slot && IsVehicleComponentValid(inst->m_objectId, c);
			if(!fits)
				continue;
			any = true;
			char preview[64];
			ObjectDef *def = current ? GetObjectDef(current) : nil;
			if(current)
				snprintf(preview, sizeof(preview), "%d %s", current, def ? def->m_name : "");
			else
				snprintf(preview, sizeof(preview), "%s", _("None"));
			ImGui::PushID(slot);
			if(UiBeginCombo(GetVehicleComponentSlotName(slot), preview)){
				if(ImGui::Selectable(_("None"), current == 0)){
					changedSlot = slot;
					changedComponent = 0;
				}
				for(int c = 1000; c <= 1193; c++){
					if(GetVehicleComponentSlot(c) != slot || !IsVehicleComponentValid(inst->m_objectId, c))
						continue;
					ObjectDef *part = GetObjectDef(c);
					char item[64];
					snprintf(item, sizeof(item), "%d %s", c, part ? part->m_name : "");
					if(ImGui::Selectable(item, c == current)){
						changedSlot = slot;
						changedComponent = c;
					}
				}
				ImGui::EndCombo();
			}
			ImGui::PopID();
		}
		if(!any)
			ImGui::TextDisabled(_("No parts fit this model."));
	}
	ImGui::SetItemTooltip(_("AddVehicleComponent. Only parts SA-MP accepts on this model are listed."));
	VehicleCondition condition = inst->m_vehicleCondition, conditionMask = {};
	bool conditionChanged = false;
	bool conditionOpen = UiSection(L("Condition"));
	ImGui::SetItemTooltip("%s", _("Engine, lights, doors, windows, health and damage when the map loads. The server resets "
		"them when the vehicle respawns."));
	if(conditionOpen)
		conditionChanged = uiVehicleCondition(condition, conditionMask);
	ImGui::EndDisabled();

	if(staticChanged || color1Changed || color2Changed || respawnChanged ||
	   paintjobChanged || plateChanged || changedSlot >= 0 || conditionChanged){
		// Changed fields go to every selected vehicle when batch editing.
		UndoBeginGroup();
		for(size_t i = 0; i < selected.size(); i++){
			ObjectInst *target = selected[i];
			if(!target->m_isVehicle || (target != inst && !batch))
				continue;
			VehicleState before = GetVehicleState(target);
			bool rebuild = false;
			if(staticChanged) target->m_vehicleStatic = isStatic;
			if(color1Changed) target->m_vehicleColor1 = clamp(color1, -1, 255);
			if(color2Changed) target->m_vehicleColor2 = clamp(color2, -1, 255);
			if(respawnChanged) target->m_vehicleRespawnDelay = clamp(respawn, -1, 86400);
			if(paintjobChanged && paintjob <= GetVehiclePaintjobCount(target->m_objectId)){
				target->m_vehiclePaintjob = paintjob;
				rebuild = true;
			}
			if(plateChanged)
				memcpy(target->m_vehiclePlate, plate, sizeof(plate));
			if(changedSlot >= 0 && (changedComponent == 0 ||
			   IsVehicleComponentValid(target->m_objectId, changedComponent))){
				target->m_vehicleMods[changedSlot] = (uint16)changedComponent;
				rebuild = true;
			}
			if(conditionChanged){
				VehicleCondition &c = target->m_vehicleCondition;
				for(int k = 0; k < NUM_VEHICLE_PARAMS; k++)
					if(conditionMask.params[k]) c.params[k] = condition.params[k];
				for(int k = 0; k < 4; k++){
					if(conditionMask.doors[k]) c.doors[k] = condition.doors[k];
					if(conditionMask.windows[k]) c.windows[k] = condition.windows[k];
					c.damage[k] = (c.damage[k] & ~conditionMask.damage[k]) | (condition.damage[k] & conditionMask.damage[k]);
				}
				if(conditionMask.health > 0.0f) c.health = condition.health;
				rebuild = true;
			}
			StampChangeSeq(target);
			target->m_isDirty = true;
			if(rebuild)
				target->RefreshVehicleUpgrades();
			else{
				target->RefreshVehicleColors();
				if(plateChanged)
					target->RefreshVehiclePlate();
			}
			UndoRecordVehicle(target, before);
		}
		UndoEndGroup();
	}
}

static void
uiInstInfo(ObjectInst *inst)
{
	bool canEdit = IsPawnObjectEditable(inst);
	uiTransformPanel(inst);

	ImGui::BeginDisabled(!canEdit);
	std::vector<ObjectInst*> selected;
	uiSelectedInstances(selected);
	bool batch = gBatchEditSelection && selected.size() > 1;
	int interior = inst->m_area;
	if(UiInputInt(_("Interior"), &interior, 0, 0)){
		interior = clamp(interior, 0, MAX_INTERIOR_AREA_CODE);
		UndoBeginGroup();
		for(ObjectInst *target : selected)
			if(target == inst || batch)
				SetInstanceInterior(target, interior);
		UndoEndGroup();
	}
	if(batch)
		ImGui::SetItemTooltip(_("Sets the interior of all %d selected."), (int)selected.size());
	ImGui::SetItemTooltip(_("Streamer objects and vehicles use it; native CreateObject objects\nshow in every interior."));
	// The streamer tells interior 0 (only there) from -1 (every interior).
	if(interior == 0 && !inst->m_isVehicle && gPawnSaveFormat == PAWN_CODE_STREAMER){
		bool zeroOnly = GetObjectPawnProperties(inst)->interiorZeroOnly;
		if(UiCheckbox(_("Only interior 0"), &zeroOnly)){
			UndoBeginGroup();
			for(ObjectInst *target : selected){
				if((target != inst && !batch) || target->m_isVehicle || target->m_area != 0)
					continue;
				ObjectPawnProperties properties = *GetObjectPawnProperties(target);
				properties.interiorZeroOnly = zeroOnly;
				SetObjectPawnProperties(target, properties);
			}
			UndoEndGroup();
		}
		ImGui::SetItemTooltip(_("Written as interiorid 0: streamed only to players in interior 0 (outside).\n"
			"Off: -1, every interior."));
	}
	ImGui::EndDisabled();
}

// The model's files and its game settings, as detail rows. The ID is in the
// header's Model ID; only what is set is listed.
static void
uiObjInfo(ObjectDef *obj)
{
	TxdDef *txd = GetTxdDef(obj->m_txdSlot);
	UiInfoRow(_("Model"), obj->m_name);
	UiInfoRow("TXD", txd ? txd->name : "");
	if(obj->m_file){
		const char *path = obj->m_file->name;
		const char *base = path + strlen(path);
		while(base > path && base[-1] != '/' && base[-1] != '\\') base--;
		UiInfoRow("IDE", base, path);
	}
	if(obj->m_colModel && !obj->m_gotChildCol && obj->m_colModel->file)
		UiInfoRow("COL", obj->m_colModel->file->name);
	char text[96];
	int n = 0;
	text[0] = '\0';
	for(int i = 0; i < obj->m_numAtomics && n < (int)sizeof(text) - 12; i++)
		n += snprintf(text + n, sizeof(text) - n, i ? " / %.0f m" : "%.0f m", obj->m_drawDist[i]);
	UiInfoRow(_("Draw distance"), text);
	if(obj->m_minDrawDist > 0.0f){
		snprintf(text, sizeof(text), "%.0f m", obj->m_minDrawDist);
		UiInfoRow(_("Shows from"), text, _("The model is only drawn from this far away."));
	}
	if(obj->m_isTimed){
		snprintf(text, sizeof(text), "%02d:00 - %02d:00", obj->m_timeOn, obj->m_timeOff);
		UiInfoRow(_("Hours"), text, IsHourInRange(obj->m_timeOn, obj->m_timeOff) ?
			_("Shown at the editor's time now.") : _("Hidden at the editor's time now."));
	}
	if(obj->m_relatedModel)
		UiInfoRow(_("Related"), obj->m_relatedModel->m_name);
	if(obj->m_relatedTimeModel)
		UiInfoRow(_("Related timed"), obj->m_relatedTimeModel->m_name);
}

struct CamSetting {
	char name[256];
	rw::V3d pos;
	rw::V3d target;
	float fov;

	int hour, minute;
	int weather1, weather2;
	int extracolors;

	int area;
};

std::vector<CamSetting> camSettings;

static void
loadCamSettings(void)
{
	CamSetting cam;
	char line[256], *p, *pp;
	FILE *f;

	f = fopenHaumeaDataRead("camsettings.txt", "camsettings.txt");
	if(f == nil)
		return;
	camSettings.clear();
	while(fgets(line, sizeof(line), f)){
		p = line;
		while(*p && isspace(*p)) p++;
		if(*p != '"')
			continue;
		pp = ++p;
		while(*p && *p != '"') p++;
		if(*p != '"')
			continue;
		*p++ = '\0';
		strncpy(cam.name, pp, sizeof(cam.name));
		sscanf(p, "%f %f %f  %f %f %f  %f  %d %d %d %d  %d",
			&cam.pos.x, &cam.pos.y, &cam.pos.z,
			&cam.target.x, &cam.target.y, &cam.target.z,
			&cam.fov,
			&cam.hour, &cam.minute, &cam.weather1, &cam.weather2,
			&cam.area);
		cam.fov = ClampCameraFov(cam.fov);
		if(cam.area < 0)
			cam.area = 0;
		cam.hour %= 24;
		cam.minute %= 60;
		cam.weather1 %= params.numWeathers;
		cam.weather2 %= params.numWeathers;
		camSettings.push_back(cam);
	}

	fclose(f);
}

static void
loadSaveSettings(void)
{
	FILE *f;
	char line[1024];
	char key[128];
	const char *value;
	std::vector<std::string> recentTextDraws;
	int intValue;
	bool boolValue;
	rw::V3d vecValue;
	int savedSpawnObjectId = -1;
	int loadedSettingsVersion = 0;

	sanitizeAutosaveSettings();
	sanitizeCustomImportSettings();
	gAutosaveLastSeenSeq = gAutosaveLastSavedSeq = GetLatestChangeSeq();
	gRenderMode = gRenderOnlyHD ? 1 : gRenderOnlyLod ? 2 : 0;
	gBrowserTabRestorePending = true;
	loadWindowStateFromSettingsFile();
	gPersistentSettingsLoaded = true;
	gPawnLastSavedChangeSeq = GetLatestChangeSeq();

	f = fopenHaumeaDataRead("savesettings.txt", "savesettings.txt");
	if(f == nil)
		return;

	while(fgets(line, sizeof(line), f)){
		if(!splitSettingLine(line, key, sizeof(key), &value))
			continue;
		if(strcmp(key, "pawn_save_path") == 0){
			parseQuotedStringValue(value, gPawnSavePath, sizeof(gPawnSavePath));
		}else if(strcmp(key, "recent_map") == 0){
			if(gNumRecentMaps < MAX_RECENT_MAPS &&
			   parseQuotedStringValue(value, gRecentMaps[gNumRecentMaps], sizeof(gRecentMaps[0])))
				gNumRecentMaps++;
		}else if(strcmp(key, "recent_textdraws") == 0){
			char path[1024];
			if(parseQuotedStringValue(value, path, sizeof(path)))
				recentTextDraws.push_back(path);
		}else if(LoadTextDrawSetting(key, value) || KeycastLoadSetting(key, value) ||
		         RadarLoadSetting(key, value) || DiscordPresenceLoadSetting(key, value)){
		}else if(strcmp(key, "shortcut") == 0){
			ShortcutParseSetting(value);
		}else if(strcmp(key, "language") == 0){
			// A code like pt-BR: trimmed, no quotes.
			char language[64];
			snprintf(language, sizeof(language), "%s", value + strspn(value, " \t"));
			language[strcspn(language, " \t\r\n")] = '\0';
			I18nSetLanguage(language);
		}else if(strcmp(key, "ui_scale") == 0){
			if(parseFloatSetting(value, &gUiScale)){
				gUiScale = clamp(gUiScale, 0.6f, 2.5f);
				ImGui::GetIO().FontGlobalScale = gUiScale;
			}
		}else if(strcmp(key, "ui_theme") == 0){
			if(parseIntSetting(value, &intValue))
				SetUiTheme(intValue);
		}else if(strcmp(key, "outline_selection") == 0){
			if(parseBoolSetting(value, &boolValue)) gOutlineSelection = boolValue;
		}else if(strcmp(key, "outline_map_objects") == 0){
			if(parseBoolSetting(value, &boolValue)) gOutlineMapObjects = boolValue;
		}else if(strcmp(key, "panel_snap") == 0){
			if(parseBoolSetting(value, &boolValue)) gPanelSnap = boolValue;
		}else if(strcmp(key, "show_code_hint") == 0){
			if(parseBoolSetting(value, &boolValue)) gShowCodeHint = boolValue;
		}else if(strcmp(key, "show_textdraws_hint") == 0){
			if(parseBoolSetting(value, &boolValue)) gShowTextDrawsHint = boolValue;
		}else if(strcmp(key, "show_start_guide") == 0){
			if(parseBoolSetting(value, &boolValue)) gShowStartGuide = boolValue;
		}else if(strcmp(key, "reopen_last_map") == 0){
			if(parseBoolSetting(value, &boolValue)) gReopenLastMap = boolValue;
		}else if(strcmp(key, "pawn_save_format") == 0){
			if(parseIntSetting(value, &intValue) &&
			   (intValue == PAWN_CODE_NATIVE || intValue == PAWN_CODE_STREAMER))
				gPawnSaveFormat = intValue;
		}else if(strcmp(key, "settings_version") == 0){
			parseIntSetting(value, &loadedSettingsVersion);

		}else if(strcmp(key, "save_destination") == 0){
			if(parseIntSetting(value, &intValue) && intValue == SAVE_DESTINATION_MODLOADER)
				gSaveDestination = SAVE_DESTINATION_MODLOADER;
			else
				gSaveDestination = SAVE_DESTINATION_ORIGINAL_FILES;
		}else if(strcmp(key, "confirm_reload_game") == 0){
			if(parseBoolSetting(value, &boolValue))
				gConfirmReloadGame = boolValue;
		}else if(strcmp(key, "autosave") == 0){
			if(parseBoolSetting(value, &boolValue)) gAutosaveEnabled = boolValue;
		}else if(strcmp(key, "autosave_interval") == 0){
			parseIntSetting(value, &gAutosaveIntervalSeconds);
		}else if(strcmp(key, "autosave_keep") == 0){
			parseIntSetting(value, &gAutosaveKeepCount);
		}else if(strcmp(key, "custom_import_start_id") == 0){
			parseIntSetting(value, &gCustomImportPreferredStartId);
		}else if(strcmp(key, "show_editor_window") == 0){
			if(parseBoolSetting(value, &boolValue)) showEditorWindow = boolValue;
		}else if(strcmp(key, "show_instance_window") == 0){
			if(parseBoolSetting(value, &boolValue)) showInstanceWindow = boolValue;
		}else if(strcmp(key, "show_log_window") == 0){
			if(parseBoolSetting(value, &boolValue)) showLogWindow = boolValue;
			}else if(strcmp(key, "show_help_window") == 0){
				if(parseBoolSetting(value, &boolValue)) showHelpWindow = boolValue;
			}else if(strcmp(key, "getting_started") == 0){
				gGettingStarted = atoi(value);
				gGettingStartedRead = true;
			}else if(strcmp(key, "camera_hint_done") == 0){
				if(parseBoolSetting(value, &boolValue)) gCameraHintDone = boolValue;
				// Settings from before the checklist: whoever moved the camera
				// already knows their way. getting_started, written after, wins.
				if(gCameraHintDone && !gGettingStartedRead)
					gGettingStarted = GS_CLOSED;
			}else if(strcmp(key, "show_shortcuts_window") == 0){
				if(parseBoolSetting(value, &boolValue)) showShortcutsWindow = boolValue;
			}else if(strcmp(key, "show_time_weather_window") == 0){
				if(parseBoolSetting(value, &boolValue)) showTimeWeatherWindow = boolValue;
		}else if(strcmp(key, "show_view_window") == 0){
			if(parseBoolSetting(value, &boolValue)) showViewWindow = boolValue;
		}else if(strcmp(key, "show_rendering_window") == 0){
			{ if(parseBoolSetting(value, &boolValue) && boolValue) showViewWindow = true; }
		}else if(strcmp(key, "show_browser_window") == 0){
			if(parseBoolSetting(value, &boolValue)) showBrowserWindow = boolValue;
		}else if(strcmp(key, "show_diff_window") == 0){
			if(parseBoolSetting(value, &boolValue)) showDiffWindow = boolValue;
		}else if(strcmp(key, "show_map_objects_window") == 0){
			if(parseBoolSetting(value, &boolValue)) showMapObjectsWindow = boolValue;
		}else if(strcmp(key, "show_history_window") == 0){
			if(parseBoolSetting(value, &boolValue)) showHistoryWindow = boolValue;
		}else if(strcmp(key, "show_tools_window") == 0){
			if(parseBoolSetting(value, &boolValue)) showToolsWindow = boolValue;
		}else if(strcmp(key, "toast_enabled") == 0){
			if(parseBoolSetting(value, &boolValue)) toastEnabled = boolValue;
		}else if(strncmp(key, "toast_category_", 15) == 0){
			int idx = atoi(key + 15);
			if(idx >= 0 && idx < TOAST_NUM_CATEGORIES && parseBoolSetting(value, &boolValue))
				toastCategoryEnabled[idx] = boolValue;
		}else if(strcmp(key, "time_hour") == 0){
			parseIntSetting(value, &currentHour);
		}else if(strcmp(key, "time_minute") == 0){
			parseIntSetting(value, &currentMinute);
		}else if(strcmp(key, "current_area") == 0){
			parseIntSetting(value, &currentArea);
		}else if(strcmp(key, "weather_old") == 0){
			parseIntSetting(value, &Weather::oldWeather);
		}else if(strcmp(key, "weather_new") == 0){
			parseIntSetting(value, &Weather::newWeather);
		}else if(strcmp(key, "weather_interpolation") == 0){
			parseFloatSetting(value, &Weather::interpolation);
		}else if(strcmp(key, "extra_colours") == 0){
			parseIntSetting(value, &extraColours);
		}else if(strcmp(key, "day_night_balance") == 0){
			parseFloatSetting(value, &gDayNightBalance);
		}else if(strcmp(key, "wet_road_effect") == 0){
			parseFloatSetting(value, &gWetRoadEffect);
		}else if(strcmp(key, "neo_light_map_strength") == 0){
			parseFloatSetting(value, &gNeoLightMapStrength);
		}else if(strcmp(key, "camera_position") == 0){
			if(parseVec3Setting(value, &vecValue))
				TheCamera.m_position = vecValue;
		}else if(strcmp(key, "camera_target") == 0){
			if(parseVec3Setting(value, &vecValue))
				TheCamera.m_target = vecValue;
		}else if(strcmp(key, "camera_fov") == 0){
			parseFloatSetting(value, &TheCamera.m_fov);
		}else if(strcmp(key, "draw_target") == 0){
			if(parseBoolSetting(value, &boolValue)) gDrawTarget = boolValue;
		}else if(strcmp(key, "selection_highlight_opacity") == 0){
			parseIntSetting(value, &gSelectionHighlightOpacity);
		}

		// Keep the settings dispatch in separate chains. A single very long
		// else-if chain exceeds MSVC's nested-block limit as settings are added.
		if(strcmp(key, "render_collision") == 0){
			if(parseBoolSetting(value, &boolValue)) gRenderCollision = boolValue;
		}else if(strcmp(key, "render_bounds") == 0){
			if(parseBoolSetting(value, &boolValue)) gRenderBounds = boolValue;
		}else if(strcmp(key, "render_zones") == 0){
			if(parseBoolSetting(value, &boolValue)) gRenderZones = boolValue;
		}else if(strcmp(key, "render_samp_elements") == 0){
			if(parseBoolSetting(value, &boolValue)) gRenderSampElements = boolValue;
		}else if(strcmp(key, "render_map_zones") == 0){
			if(parseBoolSetting(value, &boolValue)) gRenderMapZones = boolValue;
		}else if(strcmp(key, "render_navig_zones") == 0){
			if(parseBoolSetting(value, &boolValue)) gRenderNavigZones = boolValue;
		}else if(strcmp(key, "render_info_zones") == 0){
			if(parseBoolSetting(value, &boolValue)) gRenderInfoZones = boolValue;
		}else if(strcmp(key, "render_cull_zones") == 0){
			if(parseBoolSetting(value, &boolValue)) gRenderCullZones = boolValue;
		}else if(strcmp(key, "render_attrib_zones") == 0){
			if(parseBoolSetting(value, &boolValue)) gRenderAttribZones = boolValue;
		}else if(strcmp(key, "render_particle_effects") == 0){
			if(parseBoolSetting(value, &boolValue)) ParticlePreview::enabled = boolValue;
		}else if(strcmp(key, "render_light_effects") == 0){
			if(parseBoolSetting(value, &boolValue)) gRenderLightEffects = boolValue;
		}else if(strcmp(key, "render_effect_markers") == 0){
			if(parseBoolSetting(value, &boolValue)) gRenderEffects = boolValue;
		}else if(strcmp(key, "render_legacy_ped_paths") == 0){
			if(parseBoolSetting(value, &boolValue)) gRenderLegacyPedPaths = boolValue;
		}else if(strcmp(key, "render_legacy_car_paths") == 0){
			if(parseBoolSetting(value, &boolValue)) gRenderLegacyCarPaths = boolValue;
		}else if(strcmp(key, "render_sa_ped_paths") == 0){
			if(parseBoolSetting(value, &boolValue)) gRenderSaPedPaths = boolValue;
		}else if(strcmp(key, "render_sa_ped_path_walkers") == 0){
			if(parseBoolSetting(value, &boolValue)) gRenderSaPedPathWalkers = boolValue;
		}else if(strcmp(key, "render_sa_car_paths") == 0){
			if(parseBoolSetting(value, &boolValue)) gRenderSaCarPaths = boolValue;
		}else if(strcmp(key, "render_sa_car_path_traffic") == 0){
			if(parseBoolSetting(value, &boolValue)) gRenderSaCarPathTraffic = boolValue;
		}else if(strcmp(key, "render_sa_area_grid") == 0){
			if(parseBoolSetting(value, &boolValue)) gRenderSaAreaGrid = boolValue;
		}else if(strcmp(key, "sa_ped_path_walker_count") == 0){
			parseIntSetting(value, &gSaPedPathWalkerCount);
		}else if(strcmp(key, "sa_car_path_traffic_count") == 0){
			parseIntSetting(value, &gSaCarPathTrafficCount);
		}else if(strcmp(key, "sa_car_path_traffic_speed_scale") == 0){
			parseFloatSetting(value, &gSaCarPathTrafficSpeedScale);
		}else if(strcmp(key, "sa_car_path_traffic_freeze_routes") == 0){
			if(parseBoolSetting(value, &boolValue)) gSaCarPathTrafficFreezeRoutes = boolValue;
		}else if(strcmp(key, "render_sa_car_path_parked_cars") == 0){
			if(parseBoolSetting(value, &boolValue)) gRenderSaCarPathParkedCars = boolValue;
		}else if(strcmp(key, "sa_car_path_parked_car_count") == 0){
			parseIntSetting(value, &gSaCarPathParkedCarCount);
		}else if(strcmp(key, "render_water") == 0){
			if(parseBoolSetting(value, &boolValue)) gRenderWater = boolValue;
		}else if(strcmp(key, "play_animations") == 0){
			if(parseBoolSetting(value, &boolValue)) gPlayAnimations = boolValue;
		}else if(strcmp(key, "render_mode") == 0){
			parseIntSetting(value, &gRenderMode);
		}else if(strcmp(key, "draw_distance") == 0){
			parseFloatSetting(value, &TheCamera.m_LODmult);
		}else if(strcmp(key, "fly_acceleration") == 0){
			if(parseBoolSetting(value, &boolValue)) gFlyAcceleration = boolValue;
		}else if(strcmp(key, "fly_speed") == 0){
			parseFloatSetting(value, &gFlySpeed);
		}else if(strcmp(key, "fly_fast_mul") == 0){
			parseFloatSetting(value, &gFlyFastMul);
		}else if(UpdaterParseSetting(key, value)){
		}else if(strcmp(key, "fly_slow_mul") == 0){
			parseFloatSetting(value, &gFlySlowMul);
		}else if(strcmp(key, "fov_wheel_step") == 0){
			parseFloatSetting(value, &gFovWheelStep);
		}else if(strcmp(key, "camera_look_button") == 0){
			parseIntSetting(value, &gCameraLookButton);
		}else if(strcmp(key, "render_all_timed_objects") == 0){
			if(parseBoolSetting(value, &boolValue)) gNoTimeCull = boolValue;
		}else if(strcmp(key, "render_all_areas") == 0){
			if(parseBoolSetting(value, &boolValue)) gNoAreaCull = boolValue;
		}else if(strcmp(key, "render_postfx") == 0){
			if(parseBoolSetting(value, &boolValue)) gRenderPostFX = boolValue;
		}else if(strcmp(key, "aa_samples") == 0){
			if(parseIntSetting(value, &intValue))
				gRequestedAASamples = sanitizeAASamples((uint32)max(intValue, 1));
		}else if(strcmp(key, "renderer") == 0 || strcmp(key, "renderer_gl_failed") == 0){
			parseRendererSetting(key, value);
		}else if(strcmp(key, "use_blur_ambient") == 0){
			if(parseBoolSetting(value, &boolValue)) gUseBlurAmb = boolValue;
		}else if(strcmp(key, "override_blur_ambient") == 0){
			if(parseBoolSetting(value, &boolValue)) gOverrideBlurAmb = boolValue;
		}else if(strcmp(key, "colour_filter") == 0){
			parseIntSetting(value, &gColourFilter);
		}else if(strcmp(key, "radiosity") == 0){
			if(parseBoolSetting(value, &boolValue)) gRadiosity = boolValue;
		}else if(strcmp(key, "building_pipe") == 0){
			parseIntSetting(value, &gBuildingPipeSwitch);
		}else if(strcmp(key, "backface_culling") == 0){
			if(parseBoolSetting(value, &boolValue)) gDoBackfaceCulling = boolValue;
		}else if(strcmp(key, "ps2_alpha_test") == 0){
			if(parseBoolSetting(value, &boolValue)) params.ps2AlphaTest = boolValue;
		}else if(strcmp(key, "alpha_ref") == 0){
			parseIntSetting(value, &params.alphaRef);
		}else if(strcmp(key, "render_background") == 0){
			if(parseBoolSetting(value, &boolValue)) gRenderBackground = boolValue;
		}else if(strcmp(key, "enable_fog") == 0){
			// Before the fog modes: off stays off.
			if(parseBoolSetting(value, &boolValue) && !boolValue) gFogMode = FOG_OFF;
		}else if(strcmp(key, "fog_mode") == 0){
			parseIntSetting(value, &gFogMode);
		}else if(strcmp(key, "stream_distance") == 0){
			parseFloatSetting(value, &gStreamDistance);
		}else if(strcmp(key, "vsync") == 0){
			if(parseBoolSetting(value, &boolValue)) gVSync = boolValue;
		}else if(strcmp(key, "frame_limit") == 0){
			parseIntSetting(value, &gFrameLimit);
		}else if(strcmp(key, "focus_my_map") == 0){
			if(parseBoolSetting(value, &boolValue)) gFocusMyMap = boolValue;
		}else if(strcmp(key, "enable_timecycle_boxes") == 0){
			if(parseBoolSetting(value, &boolValue)) gEnableTimecycleBoxes = boolValue;
		}else if(strcmp(key, "gizmo_enabled") == 0){
			if(parseBoolSetting(value, &boolValue)) gGizmoEnabled = boolValue;
		}else if(strcmp(key, "gizmo_mode") == 0){
			parseIntSetting(value, &gGizmoMode);
		}else if(strcmp(key, "gizmo_space") == 0){
			parseIntSetting(value, &gGizmoSpace);
		}else if(strcmp(key, "gizmo_pivot") == 0){
			parseIntSetting(value, &gGizmoPivot);
			gGizmoPivot=clamp(gGizmoPivot,0,3);
		}else if(strcmp(key, "gizmo_custom_pivot") == 0){
			if(parseVec3Setting(value,&vecValue))gGizmoCustomPivot=vecValue;
		}else if(strcmp(key, "gizmo_snap") == 0){
			if(parseBoolSetting(value, &boolValue)) gGizmoSnap = boolValue;
		}else if(strcmp(key, "gizmo_snap_angle") == 0){
			parseFloatSetting(value, &gGizmoSnapAngle);
		}else if(strcmp(key, "gizmo_snap_translate") == 0){
			parseFloatSetting(value, &gGizmoSnapTranslate);
		}else if(strcmp(key, "object_snap_mode") == 0){
			if(parseBoolSetting(value, &boolValue)) gObjectSnapMode = boolValue;
		}else if(strcmp(key, "object_snap_distance") == 0){
			parseFloatSetting(value, &gObjectSnapDistance);
		}else if(strcmp(key, "place_snap_to_objects") == 0){
			if(parseBoolSetting(value, &boolValue)) gPlaceSnapToObjects = boolValue;
		}else if(strcmp(key, "place_snap_to_ground") == 0){
			if(parseBoolSetting(value, &boolValue)) gPlaceSnapToGround = boolValue;
		}else if(strcmp(key, "drag_follow_ground") == 0){
			if(parseBoolSetting(value, &boolValue)) gDragFollowGround = boolValue;
		}else if(strcmp(key, "drag_align_to_surface") == 0){
			if(parseBoolSetting(value, &boolValue)) gDragAlignToSurface = boolValue;
		}else if(strcmp(key, "brush_z_offset") == 0){
			parseFloatSetting(value, &gBrushZOffset);
		}else if(strcmp(key, "brush_align_to_surface") == 0){
			if(parseBoolSetting(value, &boolValue)) gBrushAlignToSurface = boolValue;
		}else if(strcmp(key, "brush_random_yaw") == 0){
			// Legacy setting (pre-range): map to 0/360 range when enabled.
			if(parseBoolSetting(value, &boolValue) && boolValue){
				gBrushYawMin = 0.0f;
				gBrushYawMax = 360.0f;
			}
		}else if(strcmp(key, "brush_yaw_min") == 0){
			parseFloatSetting(value, &gBrushYawMin);
		}else if(strcmp(key, "brush_yaw_max") == 0){
			parseFloatSetting(value, &gBrushYawMax);
		}else if(strcmp(key, "brush_spacing") == 0){
			parseFloatSetting(value, &gBrushSpacing);
		}else if(strcmp(key, "brush_radius") == 0){
			parseFloatSetting(value, &gBrushRadius);
		}else if(strcmp(key, "brush_count") == 0){
			parseIntSetting(value, &gBrushCount);
		}else if(strcmp(key, "brush_delay_ms") == 0){
			parseFloatSetting(value, &gBrushDelayMs);
		}else if(strcmp(key, "editor_camera_name") == 0){
			parseQuotedStringValue(value, gEditorCameraName, sizeof(gEditorCameraName));
		}else if(strcmp(key, "editor_model_filter") == 0){
			char buf[256];
			if(parseQuotedStringValue(value, buf, sizeof(buf)))
				setTextFilterValue(gEditorModelFilter, buf);
		}else if(strcmp(key, "editor_txd_filter") == 0){
			char buf[256];
			if(parseQuotedStringValue(value, buf, sizeof(buf)))
				setTextFilterValue(gEditorTxdFilter, buf);
		}else if(strcmp(key, "editor_highlight_matches") == 0){
			if(parseBoolSetting(value, &boolValue)) gEditorHighlightMatches = boolValue;
		}else if(strcmp(key, "browser_selected_category") == 0){
			parseIntSetting(value, &gBrowserSelectedCategory);
		}else if(strcmp(key, "browser_selected_ide") == 0){
			parseQuotedStringValue(value, gBrowserSelectedIde, sizeof(gBrowserSelectedIde));
		}else if(strcmp(key, "browser_thumbnail_view") == 0){
			if(parseBoolSetting(value, &boolValue)) gBrowserThumbnailView = boolValue;
		}else if(strcmp(key, "browser_tile_size") == 0){
			parseFloatSetting(value, &gBrowserTileSize);
			gBrowserTileSize = clamp(gBrowserTileSize, 4.0f, 14.0f);
		}else if(strcmp(key, "browser_element_feature") == 0){
			parseIntSetting(value, &gBrowserElementFeature);
		}else if(strcmp(key, "browser_element_kind") == 0){
			parseIntSetting(value, &gBrowserElementKind);
		}else if(strcmp(key, "browser_kind") == 0){
			parseIntSetting(value, &gBrowserKind);
		}else if(strcmp(key, "browser_active_tab") == 0){
			parseIntSetting(value, &gBrowserActiveTab);
		}else if(strcmp(key, "browser_category_filter") == 0){
			char buf[256];
			if(parseQuotedStringValue(value, buf, sizeof(buf)))
				setTextFilterValue(gBrowserCategoryFilter, buf);
		}else if(strcmp(key, "browser_ide_filter") == 0){
			char buf[256];
			if(parseQuotedStringValue(value, buf, sizeof(buf)))
				setTextFilterValue(gBrowserIdeFilter, buf);
		}else if(strcmp(key, "browser_filter_preset") == 0){
			char buf[1024];
			if(parseQuotedStringValue(value, buf, sizeof(buf)))
				AddObjectFilterPresetLine(buf);
		}else if(strcmp(key, "browser_search_filter") == 0){
			char buf[256];
			if(parseQuotedStringValue(value, buf, sizeof(buf)))
				setTextFilterValue(gBrowserSearchFilter, buf);
		}else if(strcmp(key, "browser_favourites_filter") == 0){
			char buf[256];
			if(parseQuotedStringValue(value, buf, sizeof(buf)))
				setTextFilterValue(gBrowserFavFilter, buf);
		}else if(strcmp(key, "browser_prefab_filter") == 0){
			char buf[256];
			if(parseQuotedStringValue(value, buf, sizeof(buf)))
				setTextFilterValue(gBrowserPrefabFilter, buf);
		}else if(strcmp(key, "browser_selected_prefab") == 0){
			parseIntSetting(value, &gBrowserSelectedPrefab);
		}else if(strcmp(key, "browser_selected_object") == 0){
			parseIntSetting(value, &savedSpawnObjectId);
		}else if(strcmp(key, "diff_filter") == 0){
			parseIntSetting(value, &gDiffFilter);
		}
	}
	// Saved newest first; each one added goes on top.
	for(size_t i = recentTextDraws.size(); i-- > 0;)
		AddRecentTextDrawFile(recentTextDraws[i].c_str());

	// Version 1 changed the camera target marker to opt-in. Existing settings
	// files stored the old enabled default, so migrate every user once.
	if(loadedSettingsVersion < 1)
		gDrawTarget = false;
	// Version 2 gives every existing user the softer selection highlight once.
	// Later saves retain whatever opacity the user chooses.
	if(loadedSettingsVersion < 2)
		gSelectionHighlightOpacity = 25;
	// Version 3 opens the Asset Browser on recently placed objects instead
	// of the whole catalogue, which starts with vehicles.
	if(loadedSettingsVersion < 3 && gBrowserSelectedCategory == BROWSER_CATEGORY_ALL)
		gBrowserSelectedCategory = BROWSER_CATEGORY_RECENT;

	// Adopt the redesigned workspace once, then retain user docking changes.
	if(loadedSettingsVersion < 5){
		gResetPanelLayout = true;
		showBrowserWindow = showInstanceWindow = true;
		showToolsWindow = showMapObjectsWindow = false;
		gBrowserActiveTab = BROWSER_TAB_CATEGORIES;
		gBrowserSelectedCategory = BROWSER_CATEGORY_ALL;
		savedSpawnObjectId = -1;
		gBrowserThumbnailView = true;
		gBrowserTileSize = 7.0f;
	}
	if(loadedSettingsVersion < 8) gFogMode = FOG_LIGHT;
	// The main toolbar, details left, map objects right and the browsers
	// below: adopt the arrangement once.
	// v12: the TextDraw editor's properties in a window of their own.
	// v13: the side panels full height, the browsers under the 3D view.
	if(loadedSettingsVersion < 13)
		gResetPanelLayout = true;
	if(loadedSettingsVersion < 11){
		gResetPanelLayout = true;
		showBrowserWindow = showInstanceWindow = showMapObjectsWindow = true;
	}
	if(loadedSettingsVersion < 7){
		gStreamDistance = 1000.0f;
		gFogMode = FOG_LIGHT;
	}


	// Haumea writes maps as Pawn source. Mod Loader is no longer used; the
	// setting only keeps old code paths away from the game's own files.
	gSaveDestination = SAVE_DESTINATION_MODLOADER;
	sanitizeAutosaveSettings();
	sanitizeCustomImportSettings();
	normalizePersistentSettings();
	gRequestedAASamples = sanitizeAASamples(gRequestedAASamples,
		rw::Engine::getMaxMultiSamplingLevels());
	sk::requestedMultiSamplingLevels = gRequestedAASamples;

	if(savedSpawnObjectId >= 0 && savedSpawnObjectId < NUMOBJECTDEFS && GetObjectDef(savedSpawnObjectId))
		SetSpawnObjectId(savedSpawnObjectId);
	fclose(f);
	// Older versions kept a single save path and no recent list.
	if(gNumRecentMaps == 0 && gPawnSavePath[0] != '\0'){
		FILE *existing = fopen(gPawnSavePath, "rb");
		if(existing){
			fclose(existing);
			addRecentMap(gPawnSavePath);
		}
	}
}

static void
saveCamSettings(void)
{
	FILE *f;

	f = fopenHaumeaDataWrite("camsettings.txt");
	if(f == nil)
		return;

	for(int i = 0; i < camSettings.size(); i++){
		CamSetting *cam = &camSettings[i];
		fprintf(f, "\"%s\" %f %f %f  %f %f %f  %f  %d %d %d %d  %d\n",
			cam->name,
			cam->pos.x, cam->pos.y, cam->pos.z,
			cam->target.x, cam->target.y, cam->target.z,
			cam->fov,
			cam->hour, cam->minute, cam->weather1, cam->weather2,
			cam->area);
	}

	fclose(f);
}

static void
saveSaveSettings(void)
{
	FILE *f;

	sanitizeAutosaveSettings();
	sanitizeCustomImportSettings();
	sampleEditorWindowState();
	normalizePersistentSettings();
	f = fopenHaumeaDataWrite("savesettings.txt");
	if(f == nil)
		return;

	writeQuotedSetting(f, "pawn_save_path", gPawnSavePath);
	for(int i = 0; i < gNumRecentMaps; i++)
		writeQuotedSetting(f, "recent_map", gRecentMaps[i]);
	for(size_t i = 0; i < GetRecentTextDrawFiles().size(); i++)
		writeQuotedSetting(f, "recent_textdraws", GetRecentTextDrawFiles()[i].c_str());
	SaveTextDrawSettings(f);
	KeycastSaveSettings(f);
	RadarSaveSettings(f);
	fprintf(f, "reopen_last_map %d\n", gReopenLastMap ? 1 : 0);
	fprintf(f, "show_start_guide %d\n", gShowStartGuide ? 1 : 0);
	fprintf(f, "show_textdraws_hint %d\n", gShowTextDrawsHint ? 1 : 0);
	fprintf(f, "show_code_hint %d\n", gShowCodeHint ? 1 : 0);
	fprintf(f, "panel_snap %d\n", gPanelSnap ? 1 : 0);
	fprintf(f, "outline_map_objects %d\n", gOutlineMapObjects ? 1 : 0);
	fprintf(f, "outline_selection %d\n", gOutlineSelection ? 1 : 0);
	fprintf(f, "ui_scale %.3g\n", gUiScale);
	fprintf(f, "ui_theme %d\n", GetUiTheme());
	fprintf(f, "language %s\n", I18nGetLanguage());
	ShortcutWriteSettings(f);
	fprintf(f, "pawn_save_format %d\n", gPawnSaveFormat);
	fprintf(f, "settings_version %d\n", SAVE_SETTINGS_VERSION);

	fprintf(f, "window_width %d\n", gSavedWindowWidth);
	fprintf(f, "window_height %d\n", gSavedWindowHeight);
	if(gSavedWindowPlacementValid){
		fprintf(f, "window_x %d\n", gSavedWindowX);
		fprintf(f, "window_y %d\n", gSavedWindowY);
	}
	fprintf(f, "window_maximized %d\n", gSavedWindowMaximized ? 1 : 0);
	fprintf(f, "save_destination %d\n", (int)gSaveDestination);
	fprintf(f, "confirm_reload_game %d\n", gConfirmReloadGame ? 1 : 0);
	DiscordPresenceSaveSettings(f);
	fprintf(f, "autosave %d\n", gAutosaveEnabled ? 1 : 0);
	fprintf(f, "autosave_interval %d\n", gAutosaveIntervalSeconds);
	fprintf(f, "autosave_keep %d\n", gAutosaveKeepCount);
	fprintf(f, "custom_import_start_id %d\n", gCustomImportPreferredStartId);
	fprintf(f, "show_editor_window %d\n", showEditorWindow ? 1 : 0);
	fprintf(f, "show_instance_window %d\n", showInstanceWindow ? 1 : 0);
	fprintf(f, "show_log_window %d\n", showLogWindow ? 1 : 0);
	fprintf(f, "show_help_window %d\n", showHelpWindow ? 1 : 0);
	fprintf(f, "camera_hint_done %d\n", gCameraHintDone ? 1 : 0);
	fprintf(f, "getting_started %d\n", gGettingStarted);
	fprintf(f, "show_shortcuts_window %d\n", showShortcutsWindow ? 1 : 0);
	fprintf(f, "show_time_weather_window %d\n", showTimeWeatherWindow ? 1 : 0);
	fprintf(f, "show_view_window %d\n", showViewWindow ? 1 : 0);
	fprintf(f, "show_browser_window %d\n", showBrowserWindow ? 1 : 0);
	fprintf(f, "show_diff_window %d\n", showDiffWindow ? 1 : 0);
	fprintf(f, "show_map_objects_window %d\n", showMapObjectsWindow ? 1 : 0);
	fprintf(f, "show_history_window %d\n", showHistoryWindow ? 1 : 0);
	fprintf(f, "show_tools_window %d\n", showToolsWindow ? 1 : 0);
	fprintf(f, "toast_enabled %d\n", toastEnabled ? 1 : 0);
	for(int i = 0; i < TOAST_NUM_CATEGORIES; i++)
		fprintf(f, "toast_category_%d %d\n", i, toastCategoryEnabled[i] ? 1 : 0);
	fprintf(f, "time_hour %d\n", currentHour);
	fprintf(f, "time_minute %d\n", currentMinute);
	fprintf(f, "current_area %d\n", currentArea);
	fprintf(f, "weather_old %d\n", Weather::oldWeather);
	fprintf(f, "weather_new %d\n", Weather::newWeather);
	fprintf(f, "weather_interpolation %.9g\n", Weather::interpolation);
	fprintf(f, "extra_colours %d\n", extraColours);
	fprintf(f, "day_night_balance %.9g\n", gDayNightBalance);
	fprintf(f, "wet_road_effect %.9g\n", gWetRoadEffect);
	fprintf(f, "neo_light_map_strength %.9g\n", gNeoLightMapStrength);
	fprintf(f, "camera_position %.9g %.9g %.9g\n", TheCamera.m_position.x, TheCamera.m_position.y, TheCamera.m_position.z);
	fprintf(f, "camera_target %.9g %.9g %.9g\n", TheCamera.m_target.x, TheCamera.m_target.y, TheCamera.m_target.z);
	fprintf(f, "camera_fov %.9g\n", TheCamera.m_fov);
	fprintf(f, "draw_target %d\n", gDrawTarget ? 1 : 0);
	fprintf(f, "selection_highlight_opacity %d\n", gSelectionHighlightOpacity);
	fprintf(f, "render_collision %d\n", gRenderCollision ? 1 : 0);
	fprintf(f, "render_bounds %d\n", gRenderBounds ? 1 : 0);
	fprintf(f, "render_zones %d\n", gRenderZones ? 1 : 0);
	fprintf(f, "render_samp_elements %d\n", gRenderSampElements ? 1 : 0);
	fprintf(f, "render_map_zones %d\n", gRenderMapZones ? 1 : 0);
	fprintf(f, "render_navig_zones %d\n", gRenderNavigZones ? 1 : 0);
	fprintf(f, "render_info_zones %d\n", gRenderInfoZones ? 1 : 0);
	fprintf(f, "render_cull_zones %d\n", gRenderCullZones ? 1 : 0);
	fprintf(f, "render_attrib_zones %d\n", gRenderAttribZones ? 1 : 0);
	fprintf(f, "render_particle_effects %d\n", ParticlePreview::enabled ? 1 : 0);
	fprintf(f, "render_light_effects %d\n", gRenderLightEffects ? 1 : 0);
	fprintf(f, "render_effect_markers %d\n", gRenderEffects ? 1 : 0);
	fprintf(f, "render_legacy_ped_paths %d\n", gRenderLegacyPedPaths ? 1 : 0);
	fprintf(f, "render_legacy_car_paths %d\n", gRenderLegacyCarPaths ? 1 : 0);
	fprintf(f, "render_sa_ped_paths %d\n", gRenderSaPedPaths ? 1 : 0);
	fprintf(f, "render_sa_ped_path_walkers %d\n", gRenderSaPedPathWalkers ? 1 : 0);
	fprintf(f, "render_sa_car_paths %d\n", gRenderSaCarPaths ? 1 : 0);
	fprintf(f, "render_sa_car_path_traffic %d\n", gRenderSaCarPathTraffic ? 1 : 0);
	fprintf(f, "render_sa_area_grid %d\n", gRenderSaAreaGrid ? 1 : 0);
	fprintf(f, "sa_ped_path_walker_count %d\n", gSaPedPathWalkerCount);
	fprintf(f, "sa_car_path_traffic_count %d\n", gSaCarPathTrafficCount);
	fprintf(f, "sa_car_path_traffic_speed_scale %.9g\n", gSaCarPathTrafficSpeedScale);
	fprintf(f, "sa_car_path_traffic_freeze_routes %d\n", gSaCarPathTrafficFreezeRoutes ? 1 : 0);
	fprintf(f, "render_sa_car_path_parked_cars %d\n", gRenderSaCarPathParkedCars ? 1 : 0);
	fprintf(f, "sa_car_path_parked_car_count %d\n", gSaCarPathParkedCarCount);
	fprintf(f, "render_water %d\n", gRenderWater ? 1 : 0);
	fprintf(f, "play_animations %d\n", gPlayAnimations ? 1 : 0);
	fprintf(f, "render_mode %d\n", gRenderMode);
	fprintf(f, "draw_distance %.9g\n", TheCamera.m_LODmult);
	fprintf(f, "fly_acceleration %d\n", gFlyAcceleration ? 1 : 0);
	fprintf(f, "fly_speed %.9g\n", gFlySpeed);
	fprintf(f, "fly_fast_mul %.9g\n", gFlyFastMul);
	fprintf(f, "fly_slow_mul %.9g\n", gFlySlowMul);
	UpdaterWriteSettings(f);
	fprintf(f, "fov_wheel_step %.9g\n", gFovWheelStep);
	fprintf(f, "camera_look_button %d\n", gCameraLookButton);
	fprintf(f, "render_all_timed_objects %d\n", gNoTimeCull ? 1 : 0);
	fprintf(f, "render_all_areas %d\n", gNoAreaCull ? 1 : 0);
	fprintf(f, "render_postfx %d\n", gRenderPostFX ? 1 : 0);
	fprintf(f, "aa_samples %u\n", (unsigned)gRequestedAASamples);
#ifdef _WIN32
	fprintf(f, "renderer %s\n", rendererNames[gRendererChoice]);
	fprintf(f, "renderer_gl_failed %d\n", gRendererGlFailed ? 1 : 0);
#endif
	fprintf(f, "use_blur_ambient %d\n", gUseBlurAmb ? 1 : 0);
	fprintf(f, "override_blur_ambient %d\n", gOverrideBlurAmb ? 1 : 0);
	fprintf(f, "colour_filter %d\n", gColourFilter);
	fprintf(f, "radiosity %d\n", gRadiosity ? 1 : 0);
	fprintf(f, "building_pipe %d\n", gBuildingPipeSwitch);
	fprintf(f, "backface_culling %d\n", gDoBackfaceCulling ? 1 : 0);
	fprintf(f, "ps2_alpha_test %d\n", params.ps2AlphaTest ? 1 : 0);
	fprintf(f, "alpha_ref %d\n", params.alphaRef);
	fprintf(f, "render_background %d\n", gRenderBackground ? 1 : 0);
	fprintf(f, "fog_mode %d\n", gFogMode);
	fprintf(f, "stream_distance %.9g\n", gStreamDistance);
	fprintf(f, "vsync %d\n", gVSync ? 1 : 0);
	fprintf(f, "frame_limit %d\n", gFrameLimit);
	fprintf(f, "focus_my_map %d\n", gFocusMyMap ? 1 : 0);
	fprintf(f, "enable_timecycle_boxes %d\n", gEnableTimecycleBoxes ? 1 : 0);
	fprintf(f, "gizmo_enabled %d\n", gGizmoEnabled ? 1 : 0);
	fprintf(f, "gizmo_mode %d\n", gGizmoMode);
	fprintf(f, "gizmo_space %d\n", gGizmoSpace);
	fprintf(f, "gizmo_pivot %d\n", gGizmoPivot);
	fprintf(f, "gizmo_custom_pivot %.9g %.9g %.9g\n",gGizmoCustomPivot.x,gGizmoCustomPivot.y,gGizmoCustomPivot.z);
	fprintf(f, "gizmo_snap %d\n", gGizmoSnap ? 1 : 0);
	fprintf(f, "gizmo_snap_angle %.9g\n", gGizmoSnapAngle);
	fprintf(f, "gizmo_snap_translate %.9g\n", gGizmoSnapTranslate);
	fprintf(f, "object_snap_mode %d\n", gObjectSnapMode ? 1 : 0);
	fprintf(f, "object_snap_distance %.9g\n", gObjectSnapDistance);
	fprintf(f, "place_snap_to_objects %d\n", gPlaceSnapToObjects ? 1 : 0);
	fprintf(f, "place_snap_to_ground %d\n", gPlaceSnapToGround ? 1 : 0);
	fprintf(f, "drag_follow_ground %d\n", gDragFollowGround ? 1 : 0);
	fprintf(f, "drag_align_to_surface %d\n", gDragAlignToSurface ? 1 : 0);
	fprintf(f, "brush_z_offset %.9g\n", gBrushZOffset);
	fprintf(f, "brush_align_to_surface %d\n", gBrushAlignToSurface ? 1 : 0);
	fprintf(f, "brush_yaw_min %.9g\n", gBrushYawMin);
	fprintf(f, "brush_yaw_max %.9g\n", gBrushYawMax);
	fprintf(f, "brush_spacing %.9g\n", gBrushSpacing);
	fprintf(f, "brush_radius %.9g\n", gBrushRadius);
	fprintf(f, "brush_count %d\n", gBrushCount);
	fprintf(f, "brush_delay_ms %.9g\n", gBrushDelayMs);
	writeQuotedSetting(f, "editor_camera_name", gEditorCameraName);
	writeQuotedSetting(f, "editor_model_filter", gEditorModelFilter.InputBuf);
	writeQuotedSetting(f, "editor_txd_filter", gEditorTxdFilter.InputBuf);
	fprintf(f, "editor_highlight_matches %d\n", gEditorHighlightMatches ? 1 : 0);
	fprintf(f, "browser_selected_category %d\n", gBrowserSelectedCategory);
	writeQuotedSetting(f, "browser_selected_ide", gBrowserSelectedIde);
	fprintf(f, "browser_thumbnail_view %d\n", gBrowserThumbnailView ? 1 : 0);
	fprintf(f, "browser_tile_size %.3g\n", gBrowserTileSize);
	fprintf(f, "browser_active_tab %d\n", gBrowserActiveTab);
	fprintf(f, "browser_kind %d\n", gBrowserKind);
	fprintf(f, "browser_element_feature %d\n", gBrowserElementFeature);
	fprintf(f, "browser_element_kind %d\n", gBrowserElementKind);
	writeQuotedSetting(f, "browser_category_filter", gBrowserCategoryFilter.InputBuf);
	writeQuotedSetting(f, "browser_ide_filter", gBrowserIdeFilter.InputBuf);
	writeQuotedSetting(f, "browser_search_filter", gBrowserSearchFilter.InputBuf);
	for(int i = 0; i < NumObjectFilterPresets(); i++)
		writeQuotedSetting(f, "browser_filter_preset", GetObjectFilterPresetLine(i).c_str());
	writeQuotedSetting(f, "browser_favourites_filter", gBrowserFavFilter.InputBuf);
	writeQuotedSetting(f, "browser_prefab_filter", gBrowserPrefabFilter.InputBuf);
	fprintf(f, "browser_selected_prefab %d\n", gBrowserSelectedPrefab);
	fprintf(f, "browser_selected_object %d\n", GetSpawnObjectId());
	fprintf(f, "diff_filter %d\n", gDiffFilter);
	fclose(f);
}

void
SaveEditorSettingsNow(void)
{
	if(!gPersistentSettingsLoaded)
		return;
	saveSaveSettings();
}

static void
getCurrentCamSetting(CamSetting *cam)
{
	for(char *p = cam->name; *p; p++)
		if(*p == '"') *p = ' ';
	cam->pos = TheCamera.m_position;
	cam->target = TheCamera.m_target;
	cam->fov = TheCamera.m_fov;
	cam->hour = currentHour;
	cam->minute = currentMinute;
	cam->weather1 = Weather::oldWeather;
	cam->weather2 = Weather::newWeather;
	cam->area = currentArea;
}

bool
UiCombo(const char *label, int *current, const char *const *items, int count)
{
	return ImGui::Combo(label, current,
		[](void *data, int i){ return _(((const char *const *)data)[i]); }, (void*)items, count);
}

static void
uiEditorWindow(void)
{
	static char buf[256];

	CPtrNode *p;
	ObjectInst *inst;
	ObjectDef *obj;
	TxdDef *txd;

	ImGuiWindowFlags flags = UiPlaceToolWindow(TI(ICON_FA_VIDEO, "Camera###Camera & Debug"), 26.0f, true);
	ImGui::Begin(TI(ICON_FA_VIDEO, "Camera###Camera & Debug"), &showEditorWindow, flags);
	uiFitItemsToPanel();
	// Where the camera is, the views kept to come back to, and finding
	// objects by their model or TXD: a tab each.
	static int tab = 0;
	const char *tabs[] = { L("Camera###camera_now"), L("Saved views###camera_views"), L("Find objects###camera_find") };
	UiSegmented("##camera_tabs", tabs, 3, &tab);
	ImGui::Spacing();
	if(tab == 0){
		UiInputFloat3(_("Position"), (float*)&TheCamera.m_position);
		UiInputFloat3(_("Target"), (float*)&TheCamera.m_target);
		// The FOV slider with its reset at the end of the row.
		float resetWidth = ImGui::CalcTextSize(_("Reset")).x + ImGui::GetStyle().FramePadding.x * 2.0f;
		ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - std::min(ImGui::GetFontSize() * 9.4f,
			ImGui::GetContentRegionAvail().x * 0.42f) - resetWidth - ImGui::GetStyle().ItemSpacing.x);
		UiSliderFloat(_("FOV"), &TheCamera.m_fov, CAMERA_FOV_MIN, CAMERA_FOV_MAX, "%.0f");
		TheCamera.m_fov = ClampCameraFov(TheCamera.m_fov);
		ImGui::SameLine();
		if(ImGui::Button(_("Reset##fov")))
			TheCamera.m_fov = CAMERA_FOV_DEFAULT;
		ImGui::SetItemTooltip(_("Restore the default camera FOV (70°)."));
		UiCheckbox(_("Show the target point##show_target"), &gDrawTarget);
		ImGui::SetItemTooltip("%s", _("Camera speed and controls are in Windows > Preferences."));
		char setCam[256];
		snprintf(setCam, sizeof(setCam), "SetPlayerCameraPos(playerid, %.4f, %.4f, %.4f);\n"
			"SetPlayerCameraLookAt(playerid, %.4f, %.4f, %.4f);",
			TheCamera.m_position.x, TheCamera.m_position.y, TheCamera.m_position.z,
			TheCamera.m_target.x, TheCamera.m_target.y, TheCamera.m_target.z);
		if(UiFooterButton(TI(ICON_FA_COPY, "Copy as Pawn")))
			SetEditorClipboardText(setCam);
		ImGui::SetItemTooltip("%s", setCam);
	}else if(tab == 1){
		// A name and Save on one row, then the views: click one to go there;
		// Replace and Delete at its end while the pointer is on it.
		float saveWidth = ImGui::CalcTextSize(_("Save")).x + ImGui::GetStyle().FramePadding.x * 2.0f;
		ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - saveWidth - ImGui::GetStyle().ItemSpacing.x);
		ImGui::InputTextWithHint("##view_name", _("name"), gEditorCameraName, sizeof(gEditorCameraName));
		ImGui::SameLine();
		if(ImGui::Button(_("Save"))){
			CamSetting cam;
			strncpy(cam.name, gEditorCameraName, sizeof(cam.name));
			getCurrentCamSetting(&cam);
			camSettings.push_back(cam);
			saveCamSettings();
		}
		ImGui::SetItemTooltip(_("Keeps this view: the camera, the time, the weather and the interior."));
		if(camSettings.empty()){
			ImGui::Spacing();
			ImGui::TextDisabled("%s", _("No saved views yet."));
			ImGui::TextDisabled("%s", _("Name the current view and Save it to come back to it."));
		}
		float h = ImGui::GetFrameHeight(), spacing = ImGui::GetStyle().ItemSpacing.x;
		float actionsW = ImGui::CalcTextSize(_("Replace")).x + ImGui::CalcTextSize(_("Delete")).x +
			ImGui::GetStyle().FramePadding.x*4.0f + spacing;
		for(int i = 0; i < (int)camSettings.size(); i++){
			CamSetting *cam = &camSettings[i];
			ImGui::PushID(i);
			ImVec2 rowAt = ImGui::GetCursorPos();
			bool go = ImGui::Selectable(cam->name[0] ? cam->name : "-", false, ImGuiSelectableFlags_AllowOverlap,
				ImVec2(0, h));
			bool rowHovered = ImGui::IsItemHovered();
			ImGui::SetItemTooltip(_("Go to this view"));
			if(go){
				strncpy(gEditorCameraName, cam->name, sizeof(gEditorCameraName));
				TheCamera.m_position = cam->pos;
				TheCamera.m_target = cam->target;
				TheCamera.m_fov = cam->fov;
				currentHour = cam->hour;
				currentMinute = cam->minute;
				Weather::oldWeather = cam->weather1;
				Weather::newWeather = cam->weather2;
				if(params.numAreas)
					currentArea = cam->area;
			}
			// Saved views have no undo, so Delete and Replace ask first.
			bool del = false;
			bool asking = ImGui::IsPopupOpen("##delete_view") || ImGui::IsPopupOpen("##replace_view");
			if(rowHovered || asking || ImGui::IsMouseHoveringRect(ImGui::GetItemRectMin(), ImGui::GetItemRectMax())){
				ImGui::SetCursorPos(ImVec2(ImGui::GetWindowContentRegionMax().x - actionsW, rowAt.y));
				if(ImGui::Button(_("Replace")))
					ImGui::OpenPopup("##replace_view");
				ImGui::SetItemTooltip(_("Saves the current view over this one, named as in the field above."));
				ImGui::SameLine();
				if(ImGui::Button(_("Delete")))
					ImGui::OpenPopup("##delete_view");
			}
			if(ImGui::BeginPopup("##delete_view")){
				ImGui::Text(_("Delete the view \"%s\"?"), cam->name);
				if(ImGui::Button(_("Delete##confirm"))){
					del = true;
					ImGui::CloseCurrentPopup();
				}
				ImGui::SameLine();
				if(ImGui::Button(_("Cancel")))
					ImGui::CloseCurrentPopup();
				ImGui::EndPopup();
			}
			if(ImGui::BeginPopup("##replace_view")){
				ImGui::Text(_("Replace \"%s\" with the current view?"), cam->name);
				if(ImGui::Button(_("Replace##confirm"))){
					strncpy(cam->name, gEditorCameraName, sizeof(cam->name));
					getCurrentCamSetting(cam);
					saveCamSettings();
					ImGui::CloseCurrentPopup();
				}
				ImGui::SameLine();
				if(ImGui::Button(_("Cancel")))
					ImGui::CloseCurrentPopup();
				ImGui::EndPopup();
			}
			ImGui::SetCursorPos(ImVec2(rowAt.x, rowAt.y + h + ImGui::GetStyle().ItemSpacing.y));
			ImGui::Dummy(ImVec2(0, 0));
			ImGui::PopID();
			if(del){
				memmove(&camSettings[i], &camSettings[i+1], (camSettings.size()-i-1)*sizeof(CamSetting));
				camSettings.pop_back();
				saveCamSettings();
				i--;
			}
		}
	}

	if(tab == 2){
		// Each filter: its name on the left, the field, Clear at the end.
		auto filterRow = [](ImGuiTextFilter &filter, const char *label, const char *fieldId, const char *clearId){
			char unusedId[96];
			UiFieldLabel(label, unusedId, sizeof(unusedId));
			float clear = ImGui::CalcTextSize(_("Clear")).x + ImGui::GetStyle().FramePadding.x * 2.0f;
			filter.Draw(fieldId,
				ImGui::GetContentRegionAvail().x - clear - ImGui::GetStyle().ItemSpacing.x);
			ImGui::SameLine();
			if(ImGui::Button(clearId))
				filter.Clear();
		};
		filterRow(gEditorModelFilter, _("Model (inc,-exc)"), "##model_filter", _("Clear##Model"));
		filterRow(gEditorTxdFilter, _("Txd (inc,-exc)"), "##txd_filter", _("Clear##Txd"));
		UiCheckbox(_("Highlight matches"), &gEditorHighlightMatches);

		uint32 instanceChangeSeq = GetLatestChangeSeq();
		if(gEditorCachedInstancesFirst != instances.first ||
		   gEditorCachedInstanceChangeSeq != instanceChangeSeq ||
		   gEditorCachedModelFilter != gEditorModelFilter.InputBuf ||
		   gEditorCachedTxdFilter != gEditorTxdFilter.InputBuf){
			gEditorFilteredInstances.clear();
			for(p = instances.first; p; p = p->next){
				inst = (ObjectInst*)p->item;
				if(!IsPawnObjectSelectable(inst))
					continue;
				obj = GetObjectDef(inst->m_objectId);
				txd = GetTxdDef(obj->m_txdSlot);
				if(gEditorModelFilter.PassFilter(obj->m_name) &&
				   gEditorTxdFilter.PassFilter(txd->name))
					gEditorFilteredInstances.push_back(inst);
			}
			gEditorCachedInstancesFirst = instances.first;
			gEditorCachedInstanceChangeSeq = instanceChangeSeq;
			gEditorCachedModelFilter = gEditorModelFilter.InputBuf;
			gEditorCachedTxdFilter = gEditorTxdFilter.InputBuf;
		}

		if(gEditorHighlightMatches)
			for(size_t i = 0; i < gEditorFilteredInstances.size(); i++)
				if(!gEditorFilteredInstances[i]->m_isDeleted){
					gEditorFilteredInstances[i]->m_highlight = HIGHLIGHT_FILTER;
					MarkInstTouched(gEditorFilteredInstances[i]);
				}

		ImGuiListClipper clipper;
		clipper.Begin((int)gEditorFilteredInstances.size());
		while(clipper.Step()){
			for(int i = clipper.DisplayStart; i < clipper.DisplayEnd; i++){
				inst = gEditorFilteredInstances[i];
				obj = GetObjectDef(inst->m_objectId);
				txd = GetTxdDef(obj->m_txdSlot);

				int numPops = 0;
				if(inst->m_isDeleted){
					ImGui::PushStyleColor(ImGuiCol_Text, (ImVec4)ImColor(128, 128, 128));
					numPops++;
				}else if(inst->m_selected){
					ImGui::PushStyleColor(ImGuiCol_Text, (ImVec4)ImColor(255, 0, 0));
					numPops++;
				}
				ImGui::PushID(inst);
				sprintf(buf, "%s%-20s %-20s %8.2f %8.2f %8.2f",
					inst->m_isDeleted ? "[X] " : "",
					obj->m_name, txd->name,
					inst->m_translation.x, inst->m_translation.y, inst->m_translation.z);
				ImGui::Selectable(buf);
				ImGui::PopID();
				if(ImGui::IsItemHovered()){
					if(ImGui::IsMouseClicked(1)){
						if(inst->m_isDeleted && IsPawnObjectEditable(inst))
							RestoreDeletedInstances({ inst });
						else
							inst->Select();
					}
					if(ImGui::IsMouseDoubleClicked(0))
						inst->JumpTo();
				}
				if(numPops)
					ImGui::PopStyleColor(numPops);
				if(!inst->m_isDeleted){
					if(ImGui::IsItemHovered()){
						inst->m_highlight = HIGHLIGHT_HOVER;
						MarkInstTouched(inst);
					}
				}
			}
		}
	}

	ImGui::End();
}

// First-run placement for the main panels, so they open side by side instead
// of stacked in a corner. Panels the user has moved keep their own layout.
enum PanelSlot { PANEL_LEFT_TOP, PANEL_LEFT_BOTTOM, PANEL_RIGHT_TOP, PANEL_RIGHT_BOTTOM };

// Space between panels, and between panels and the screen edges.
static float
uiPanelGap(void)
{
	return floorf(ImGui::GetFontSize() * 0.3f);
}

static float
uiStatusBarHeight(void)
{
	return floorf(ImGui::GetFontSize() + 11.0f);
}

// The part of the main window between the menu bar and the status bar;
// both are viewport side bars, so the work area already leaves them out.
static ImRect
uiPanelWorkArea(void)
{
	ImGuiViewport *viewport = ImGui::GetMainViewport();
	return ImRect(viewport->WorkPos, ImVec2(viewport->WorkPos.x + viewport->WorkSize.x,
		viewport->WorkPos.y + viewport->WorkSize.y));
}

static void
uiDefaultPanelLayout(PanelSlot slot)
{
	ImRect area = uiPanelWorkArea();
	float gap = uiPanelGap();
	float top = area.Min.y + gap;
	float bottom = area.Max.y - gap;
	float width = clamp(area.GetWidth() * 0.24f, ImGui::GetFontSize() * 18.0f, ImGui::GetFontSize() * 30.0f);
	float split = top + (bottom - top) * 0.62f;
	bool left = slot == PANEL_LEFT_TOP || slot == PANEL_LEFT_BOTTOM;
	bool upper = slot == PANEL_LEFT_TOP || slot == PANEL_RIGHT_TOP;
	float x = left ? area.Min.x + gap : area.Max.x - width - gap;
	float y = upper ? top : split + gap;
	float height = upper ? split - top : bottom - split - gap;
#ifdef IMGUI_HAS_DOCK
	// Reset docks the panels instead (uiDockSpace); this is only where a
	// panel floats the first time.
	ImGuiCond cond = ImGuiCond_FirstUseEver;
#else
	ImGuiCond cond = gResetPanelLayout ? ImGuiCond_Always : ImGuiCond_FirstUseEver;
#endif
	ImGui::SetNextWindowPos(ImVec2(x, y), cond);
	ImGui::SetNextWindowSize(ImVec2(width, height), cond);
	if(gResetPanelLayout)
		ImGui::SetNextWindowCollapsed(false, ImGuiCond_Always);
}

// A small window (Time & Weather, View, Camera, Map Check...): each time
// it opens, at the 3D view's top left beside the left panel, under the
// view's pills, never over another panel; fit: as tall as what it holds (the
// caller adds ImGuiWindowFlags_AlwaysAutoResize), else a list's size. Left
// where it is while docked.
ImGuiWindowFlags
UiPlaceToolWindow(const char *name, float widthEm, bool fit)
{
	ImGuiWindow *window = ImGui::FindWindowByName(name);
	if(window && window->DockIsActive)
		return 0;
	float fs = ImGui::GetFontSize(), gap = uiPanelGap();
	ImRect view = uiPanelWorkArea();
#ifdef IMGUI_HAS_DOCK
	if(ImGuiDockNode *central = ImGui::DockBuilderGetCentralNode(ImHashStr("HaumeaDockSpace")))
		view = ImRect(central->Pos, ImVec2(central->Pos.x + central->Size.x, central->Pos.y + central->Size.y));
#endif
	ImGui::SetNextWindowPos(ImVec2(view.Min.x + gap*3.0f, view.Min.y + fs*3.0f), ImGuiCond_Appearing);
	float width = std::min(floorf(widthEm*fs), view.GetWidth() - gap*6.0f);
	float maxHeight = std::max(fs*10.0f, view.GetHeight() - fs*4.0f);
	if(fit){
		ImGui::SetNextWindowSizeConstraints(ImVec2(width, 0.0f), ImVec2(width, maxHeight));
		return ImGuiWindowFlags_AlwaysAutoResize;
	}
	ImGui::SetNextWindowSize(ImVec2(width, floorf(maxHeight*0.75f)), ImGuiCond_Appearing);
	ImGui::SetNextWindowSizeConstraints(ImVec2(fs*20.0f, fs*10.0f), ImVec2(FLT_MAX, FLT_MAX));
	return 0;
}

static void
uiResetPanelLayout(void)
{
	showBrowserWindow = true;
	showInstanceWindow = true;
	showMapObjectsWindow = true;
	showSavedSelectionsWindow = false;
	showToolsWindow = false;
	gResetPanelLayout = true;
}

#ifdef IMGUI_HAS_DOCK
// Default arrangement: the selection's details on the left and the map's
// objects on the right, both the full height; the browsers in a strip under
// the 3D view, between them. The 3D view keeps the middle.
static void
uiBuildDefaultDockLayout(ImGuiID dockspace)
{
	ImGuiViewport *viewport = ImGui::GetMainViewport();
	ImGui::DockBuilderRemoveNode(dockspace);
	ImGui::DockBuilderAddNode(dockspace, ImGuiDockNodeFlags_DockSpace);
	ImGui::DockBuilderSetNodeSize(dockspace, viewport->WorkSize);
	float w = viewport->WorkSize.x, h = viewport->WorkSize.y;
	// Room for Object Info's fields; a wide screen gets a little more.
	float side = clamp(std::max(380.0f * GetUiScale(), w * 0.19f) / w, 0.16f, 0.32f);
	float strip = clamp(std::max(240.0f * GetUiScale(), h * 0.28f) / h, 0.20f, 0.40f);
	// The side columns run the full height; the browsers' strip sits only
	// under the 3D view, between them, so it never cuts a panel short.
	ImGuiID center = dockspace;
	ImGuiID left = ImGui::DockBuilderSplitNode(center, ImGuiDir_Left, side, nil, &center);
	ImGuiID right = ImGui::DockBuilderSplitNode(center, ImGuiDir_Right, side / (1.0f - side), nil, &center);
	ImGuiID bottom = ImGui::DockBuilderSplitNode(center, ImGuiDir_Down, strip, nil, &center);
	ImGui::DockBuilderDockWindow(LI(ICON_FA_CIRCLE_INFO, "Object Info"), left);
	ImGui::DockBuilderDockWindow(LI(ICON_FA_WRENCH, "Tools"), left);
	ImGui::DockBuilderDockWindow(LI(ICON_FA_LAYER_GROUP, "Map Objects"), right);
	ImGui::DockBuilderDockWindow(LI(ICON_FA_CLOCK_ROTATE_LEFT, "History"), right);
	ImGui::DockBuilderDockWindow(LI(ICON_FA_STAR, "Saved selections"), right);
	ImGui::DockBuilderDockWindow(LI(ICON_FA_MAGNIFYING_GLASS, "Asset Browser"), bottom);
	ImGui::DockBuilderDockWindow(LI(ICON_FA_PAINTBRUSH, "Texture Browser"), bottom);
	ImGui::DockBuilderFinish(dockspace);
}

// Panels dock around the edges; the middle stays empty and lets the mouse
// through to the 3D view. The layout is kept in imgui.ini.
static void
uiDockSpace(void)
{
	ImGuiID map = ImHashStr("HaumeaDockSpace");
	ImGuiID textdraws = ImHashStr("HaumeaTextDrawDockSpace");
	bool editingTextDraws = InTextDrawMode();
	// A panel that is closed never asks for its label, which is what moves an
	// old layout's settings to its ### ID: ask for every docked panel's here,
	// so one closed at the upgrade keeps its place and dock too.
	LI(ICON_FA_CIRCLE_INFO, "Object Info");
	LI(ICON_FA_WRENCH, "Tools");
	LI(ICON_FA_LAYER_GROUP, "Map Objects");
	LI(ICON_FA_CLOCK_ROTATE_LEFT, "History");
	LI(ICON_FA_STAR, "Saved selections");
	LI(ICON_FA_MAGNIFYING_GLASS, "Asset Browser");
	LI(ICON_FA_PAINTBRUSH, "Texture Browser");
	if(!editingTextDraws && (gResetPanelLayout || ImGui::DockBuilderGetNode(map) == nil))
		uiBuildDefaultDockLayout(map);
	// Also when the TextDraws Properties window is new to this layout: it
	// docks under the layers, not floating over them.
	if(editingTextDraws && (gResetPanelLayout || ImGui::DockBuilderGetNode(textdraws) == nil ||
	   ImGui::FindWindowSettingsByID(ImHashStr("###td_properties")) == nil)){
		ImGuiViewportP *viewport = (ImGuiViewportP*)ImGui::GetMainViewport();
		ImRect work = viewport->GetBuildWorkRect();
		ImGui::DockBuilderRemoveNode(textdraws);
		ImGui::DockBuilderAddNode(textdraws, ImGuiDockNodeFlags_DockSpace);
		ImGui::DockBuilderSetNodePos(textdraws, work.Min);
		ImGui::DockBuilderSetNodeSize(textdraws, work.GetSize());
		ImGuiID center = textdraws;
		float side = clamp(350.0f * GetUiScale() / work.GetWidth(), 0.22f, 0.42f);
		ImGuiID right = ImGui::DockBuilderSplitNode(center, ImGuiDir_Right, side, nil, &center);
		// The layers on top, the selection's properties under them.
		ImGuiID properties;
		ImGuiID layersNode = ImGui::DockBuilderSplitNode(right, ImGuiDir_Up, 0.42f, nil, &properties);
		ImGui::DockBuilderDockWindow("###textdraws", layersNode);
		ImGui::DockBuilderDockWindow("###td_properties", properties);
		ImGui::DockBuilderFinish(textdraws);
	}
	// The Terminal's first time open: a strip along the bottom of the 3D view,
	// split off only then, so the layout has no empty area without it.
	if(!editingTextDraws && showTerminalWindow && ImGui::FindWindowSettingsByID(ImHashStr("###terminal")) == nil &&
	   ImGui::FindWindowByName(">_ Terminal###terminal") == nil){
		if(ImGuiDockNode *central = ImGui::DockBuilderGetCentralNode(map)){
			ImGuiID centre = central->ID, bottom;
			ImGui::DockBuilderSplitNode(centre, ImGuiDir_Down, 0.30f, &bottom, &centre);
			ImGui::DockBuilderDockWindow(">_ Terminal###terminal", bottom);
			ImGui::DockBuilderFinish(map);
		}
	}
	// Each tab has its own close button: no second one at the end of the strip.
	ImGuiDockNodeFlags flags = ImGuiDockNodeFlags_PassthruCentralNode | ImGuiDockNodeFlags_NoDockingOverCentralNode |
		(ImGuiDockNodeFlags)ImGuiDockNodeFlags_NoCloseButton;
	ImGuiID active = editingTextDraws ? textdraws : map;
	ImGuiID hidden = editingTextDraws ? map : textdraws;
	if(ImGui::DockBuilderGetNode(hidden))
		ImGui::DockSpace(hidden, ImVec2(0, 0), ImGuiDockNodeFlags_KeepAliveOnly);
	ImGui::DockSpaceOverViewport(active, ImGui::GetMainViewport(), flags);
	uiViewportOverlay();
}

static void
uiDrawDockTabUnderlines(void)
{
	ImGuiContext &context = *ImGui::GetCurrentContext();
	float thickness = 2.0f * GetUiScale();
	for(ImGuiWindow *window : context.Windows){
		ImGuiDockNode *node = window->DockNode;
		if(!window->Active || !window->DockIsActive || !window->DockTabIsVisible || !node ||
		   !node->HostWindow || !node->TabBar || node->IsHiddenTabBar() || node->IsNoTabBar())
			continue;
		ImRect tab = window->DC.DockTabItemRect;
		if(tab.GetWidth() <= thickness || tab.GetHeight() <= thickness)
			continue;
		ImDrawList *draw = node->HostWindow->DrawList;
		draw->PushClipRect(tab.Min, tab.Max, false);
		// The open tab of the focused group gets an accent line along its top.
		bool focused = context.NavWindow && context.NavWindow->RootWindowDockTree == window->RootWindowDockTree;
		if(focused)
			draw->AddRectFilled(tab.Min, ImVec2(tab.Max.x, tab.Min.y + thickness), ImGui::GetColorU32(ImGuiCol_CheckMark));
		draw->PopClipRect();
	}
}

#endif

// Panels that can be snapped to: regular editor windows, not popups,
// tooltips, toasts or the fixed status bar.
static bool
uiIsSnappablePanel(ImGuiWindow *window)
{
	if(window == nil || !window->WasActive || window->Hidden)
		return false;
	if(window->Flags & (ImGuiWindowFlags_ChildWindow | ImGuiWindowFlags_Popup |
	   ImGuiWindowFlags_Tooltip | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoMove))
		return false;
#ifdef IMGUI_HAS_VIEWPORT
	if(window->Viewport != (ImGuiViewportP*)ImGui::GetMainViewport())
		return false;
#endif
	return true;
}

// Closest snap target found so far on one axis.
struct PanelSnapAxis
{
	float best;
	float offset;
	float line;
};

static void
uiTrySnap(PanelSnapAxis *axis, float edge, float target)
{
	float d = target - edge;
	if(fabsf(d) < axis->best){
		axis->best = fabsf(d);
		axis->offset = d;
		axis->line = target;
	}
}

static float
uiPanelSnapThreshold(void)
{
	return ImGui::GetFontSize() * 0.9f;
}

enum { PANEL_EDGE_LEFT = 1, PANEL_EDGE_RIGHT = 2, PANEL_EDGE_TOP = 4, PANEL_EDGE_BOTTOM = 8 };

// Snap targets for one edge of panel rect r: the work area, and the edges of
// the other open panels beside it (just past them, or in line with them).
static void
uiSnapPanelEdge(PanelSnapAxis *axis, ImGuiWindow *window, const ImRect &r, int edge)
{
	float gap = uiPanelGap();
	float threshold = uiPanelSnapThreshold();
	ImRect area = uiPanelWorkArea();
	bool xAxis = (edge & (PANEL_EDGE_LEFT | PANEL_EDGE_RIGHT)) != 0;
	bool minSide = (edge & (PANEL_EDGE_LEFT | PANEL_EDGE_TOP)) != 0;
	float pos = xAxis ? (minSide ? r.Min.x : r.Max.x) : (minSide ? r.Min.y : r.Max.y);
	float areaMin = xAxis ? area.Min.x : area.Min.y;
	float areaMax = xAxis ? area.Max.x : area.Max.y;
	uiTrySnap(axis, pos, minSide ? areaMin + gap : areaMax - gap);

	for(ImGuiWindow *other : GImGui->Windows){
		if(other == window || other->RootWindow != other || !uiIsSnappablePanel(other))
			continue;
		ImRect o(other->Pos, ImVec2(other->Pos.x + other->Size.x, other->Pos.y + other->Size.y));
		bool beside = xAxis ?
			r.Min.y < o.Max.y + threshold && r.Max.y > o.Min.y - threshold :
			r.Min.x < o.Max.x + threshold && r.Max.x > o.Min.x - threshold;
		if(!beside)
			continue;
		float oMin = xAxis ? o.Min.x : o.Min.y;
		float oMax = xAxis ? o.Max.x : o.Max.y;
		uiTrySnap(axis, pos, minSide ? oMax + gap : oMin - gap);
		uiTrySnap(axis, pos, minSide ? oMin : oMax);
	}
}

static float gPanelSnapLineX = -1.0f, gPanelSnapLineY = -1.0f;
static ImGuiWindow *gResizeSnapWindow;
static int gResizeSnapEdges;

// Which edges of which panel the user is dragging to resize, if any.
static void
uiFindResizingPanel(void)
{
	static const int cornerEdges[4] = {
		PANEL_EDGE_RIGHT | PANEL_EDGE_BOTTOM, PANEL_EDGE_LEFT | PANEL_EDGE_BOTTOM,
		PANEL_EDGE_LEFT | PANEL_EDGE_TOP, PANEL_EDGE_RIGHT | PANEL_EDGE_TOP
	};
	static const int borderEdges[4] = {
		PANEL_EDGE_LEFT, PANEL_EDGE_RIGHT, PANEL_EDGE_TOP, PANEL_EDGE_BOTTOM
	};
	gResizeSnapWindow = nil;
	gResizeSnapEdges = 0;
	ImGuiContext &g = *GImGui;
	if(!gPanelSnap || g.ActiveId == 0 || ImGui::GetIO().KeyAlt)
		return;
	for(ImGuiWindow *window : g.Windows){
		if(!uiIsSnappablePanel(window) || (window->Flags & ImGuiWindowFlags_NoResize))
			continue;
#ifdef IMGUI_HAS_DOCK
		if(window->DockIsActive)
			continue;
#endif
		for(int n = 0; n < 4; n++){
			if(g.ActiveId == ImGui::GetWindowResizeCornerID(window, n))
				gResizeSnapEdges = cornerEdges[n];
			else if(g.ActiveId == ImGui::GetWindowResizeBorderID(window, (ImGuiDir)n))
				gResizeSnapEdges = borderEdges[n];
		}
		if(gResizeSnapEdges){
			gResizeSnapWindow = window;
			return;
		}
	}
}

// ImGui sizes a panel being resized from the mouse inside Begin, and runs
// this constraint callback on the result: move the dragged edges onto a
// snap target there, keeping the opposite edges where they are.
static void
uiPanelResizeSnapCallback(ImGuiSizeCallbackData *data)
{
	if(GImGui->CurrentWindow != gResizeSnapWindow || gResizeSnapEdges == 0)
		return;
	int edges = gResizeSnapEdges;
	ImVec2 pos = data->Pos, current = data->CurrentSize, size = data->DesiredSize;
	ImRect r;
	r.Min.x = (edges & PANEL_EDGE_LEFT) ? pos.x + current.x - size.x : pos.x;
	r.Min.y = (edges & PANEL_EDGE_TOP) ? pos.y + current.y - size.y : pos.y;
	r.Max = ImVec2(r.Min.x + size.x, r.Min.y + size.y);

	PanelSnapAxis x = { uiPanelSnapThreshold(), 0.0f, -1.0f };
	PanelSnapAxis y = x;
	if(edges & (PANEL_EDGE_LEFT | PANEL_EDGE_RIGHT))
		uiSnapPanelEdge(&x, gResizeSnapWindow, r, edges & (PANEL_EDGE_LEFT | PANEL_EDGE_RIGHT));
	if(edges & (PANEL_EDGE_TOP | PANEL_EDGE_BOTTOM))
		uiSnapPanelEdge(&y, gResizeSnapWindow, r, edges & (PANEL_EDGE_TOP | PANEL_EDGE_BOTTOM));
	float minSize = ImGui::GetFontSize() * 6.0f;
	if(x.line >= 0.0f){
		float w = size.x + ((edges & PANEL_EDGE_LEFT) ? -x.offset : x.offset);
		if(w >= minSize){
			size.x = w;
			gPanelSnapLineX = x.line;
		}
	}
	if(y.line >= 0.0f){
		float h = size.y + ((edges & PANEL_EDGE_TOP) ? -y.offset : y.offset);
		if(h >= minSize){
			size.y = h;
			gPanelSnapLineY = y.line;
		}
	}
	data->DesiredSize = size;
}

// Before a panel's Begin, so resizing it snaps too.
static void
uiNextPanelSizeConstraints(ImVec2 minSize)
{
	ImGui::SetNextWindowSizeConstraints(minSize, ImVec2(FLT_MAX, FLT_MAX), uiPanelResizeSnapCallback);
}

// Magnetic panels: while a panel is dragged by its title bar, its edges stick
// to the work area and to the edges of the other open panels; resizing snaps
// the same way. Hold Alt to move freely. Runs before any window is
// submitted, so the snapped position is the one drawn this frame.
static void
uiSnapPanels(void)
{
	gPanelSnapLineX = gPanelSnapLineY = -1.0f;
	uiFindResizingPanel();
	ImGuiContext &g = *GImGui;
	if(!gPanelSnap || g.MovingWindow == nil || !ImGui::IsMouseDragging(ImGuiMouseButton_Left) ||
	   ImGui::GetIO().KeyAlt)
		return;
	ImGuiWindow *window = g.MovingWindow->RootWindow;
	if(!uiIsSnappablePanel(window))
		return;
#ifdef IMGUI_HAS_DOCK
	if(window->DockIsActive)
		return;
#endif

	ImRect r(window->Pos, ImVec2(window->Pos.x + window->Size.x, window->Pos.y + window->Size.y));
	PanelSnapAxis x = { uiPanelSnapThreshold(), 0.0f, -1.0f };
	PanelSnapAxis y = x;
	uiSnapPanelEdge(&x, window, r, PANEL_EDGE_LEFT);
	uiSnapPanelEdge(&x, window, r, PANEL_EDGE_RIGHT);
	uiSnapPanelEdge(&y, window, r, PANEL_EDGE_TOP);
	uiSnapPanelEdge(&y, window, r, PANEL_EDGE_BOTTOM);
	if(x.line < 0.0f && y.line < 0.0f)
		return;
	ImGui::SetWindowPos(window, ImVec2(window->Pos.x + x.offset, window->Pos.y + y.offset), ImGuiCond_Always);
	gPanelSnapLineX = x.line;
	gPanelSnapLineY = y.line;
}

// A thin accent line where the dragged panel snapped.
static void
uiDrawPanelSnapGuides(void)
{
	if(gPanelSnapLineX < 0.0f && gPanelSnapLineY < 0.0f)
		return;
	ImRect area = uiPanelWorkArea();
	ImDrawList *dl = EditorForegroundDrawList();
	ImU32 col = ImGui::GetColorU32(ImGuiCol_SeparatorActive, 0.8f);
	if(gPanelSnapLineX >= 0.0f)
		dl->AddLine(ImVec2(gPanelSnapLineX, area.Min.y), ImVec2(gPanelSnapLineX, area.Max.y), col, 1.5f);
	if(gPanelSnapLineY >= 0.0f)
		dl->AddLine(ImVec2(area.Min.x, gPanelSnapLineY), ImVec2(area.Max.x, gPanelSnapLineY), col, 1.5f);
}

static void
uiToolsWindow(void)
{
	uiDefaultPanelLayout(PANEL_RIGHT_BOTTOM);
	uiNextPanelSizeConstraints();
	if(!ImGui::Begin(LI(ICON_FA_WRENCH, "Tools"), &showToolsWindow)){
		ImGui::End();
		return;
	}
	uiFitItemsToPanel();

	// What the tools are for, a tab each: placing (where new objects land,
	// how dragging and snapping go, the brush, the pin and pivot), arranging
	// what is selected, and making more of it.
	static int tab = 0;
	int asked = MapToolsRequestedTab();
	if(asked >= 0) tab = asked;
	if(gBrushMode) tab = 0;
	const char *tabs[] = { L("Place###tools_place"), L("Arrange###tools_arrange"), L("Create###tools_create") };
	UiSegmented("##tools_tabs", tabs, 3, &tab);
	ImGui::Spacing();
	if(tab == 1 || tab == 2){
		MapToolsTab(tab);
		if(tab == 2)
			RadarArtPanel();
		ImGui::End();
		return;
	}

	if(UiSection(L("Placement"), ImGuiTreeNodeFlags_DefaultOpen)){
		UiCheckbox(_("Land on objects"), &gPlaceSnapToObjects);
		ImGui::SetItemTooltip(_("New objects sit on the object under the cursor."));
		UiCheckbox(_("Land on ground"), &gPlaceSnapToGround);
		ImGui::SetItemTooltip(_("New objects sit on the ground under the cursor."));
	}
	if(UiSection(L("Dragging"))){
		ImGui::BeginDisabled(!gDragFollowGround);
		UiCheckbox(_("Tilt to slope"), &gDragAlignToSurface);
		ImGui::EndDisabled();
		ImGui::SetItemTooltip(_("Match the object's angle to the ground slope. Enable Follow ground in More on the toolbar."));
	}
	if(UiSection(L("Snapping"))){
		if(isSA()){
			UiInputFloat(_("Snap distance"), &gObjectSnapDistance, 0.05f, 0.5f, "%.2f m");
			ImGui::SetItemTooltip(_("Object snap (%s) uses this distance."), uiKey(SC_OBJECT_SNAP));
			gObjectSnapDistance = clamp(gObjectSnapDistance, 0.01f, 10.0f);
		}
		UiInputFloat(_("Move step"), &gGizmoSnapTranslate, 0.25f, 1.0f, "%g m");
		ImGui::SetItemTooltip(_("Hold Shift while moving with the magnet on."));
		gGizmoSnapTranslate = clamp(gGizmoSnapTranslate, 0.01f, 1000.0f);
		UiInputFloat(_("Rotate step"), &gGizmoSnapAngle, 5.0f, 15.0f, "%g\xC2\xB0");
		ImGui::SetItemTooltip(_("Hold Shift while rotating with the magnet on."));
		gGizmoSnapAngle = clamp(gGizmoSnapAngle, 0.1f, 180.0f);
	}

	if(UiSection(LI(ICON_FA_PAINTBRUSH, "Brush"), gBrushMode ? ImGuiTreeNodeFlags_DefaultOpen : 0)){
		int brushObjId = GetSpawnObjectId();
		ObjectDef *brushObj = brushObjId >= 0 ? GetObjectDef(brushObjId) : nil;

		// What it paints, then one button to start or stop; the keys in its tooltip.
		UiInfoRow(_("Object"), brushObj ? brushObj->m_name : _("Select an object in the Browser first"));
		char keys[160];
		if(gCameraLookButton == 2)
			snprintf(keys, sizeof(keys), "%s", _("LMB = paint   \xC2\xB7   MMB-drag = look around   \xC2\xB7   Esc = cancel"));
		else
			snprintf(keys, sizeof(keys), _("LMB = paint   \xC2\xB7   %s-drag = look around   \xC2\xB7   Esc = cancel"),
				cameraMouseButtonName(cameraBrushLookButton()));
		if(gBrushMode){
			ImVec4 w = UiSemanticColor(UI_COLOR_WARNING);
			ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(w.x, w.y, w.z, 0.25f));
			ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(w.x, w.y, w.z, 0.35f));
			char exitLabel[64];
			snprintf(exitLabel, sizeof(exitLabel), _("Exit Brush (%s)##exit_brush"), uiKey(SC_CANCEL));
			if(ImGui::Button(exitLabel, ImVec2(-FLT_MIN, 0)))
				ExitBrushMode();
			ImGui::PopStyleColor(2);
		}else{
			ImGui::BeginDisabled(brushObjId < 0);
			ImVec4 fill = UiAccentFill();
			ImGui::PushStyleColor(ImGuiCol_Button, fill);
			ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(fill.x*1.12f, fill.y*1.12f, fill.z*1.12f, 1.0f));
			ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1, 1, 1, 1));
			if(ImGui::Button(_("Start Brush"), ImVec2(-FLT_MIN, 0)))
				EnterBrushMode(brushObjId);
			ImGui::PopStyleColor(3);
			ImGui::EndDisabled();
		}
		ImGui::SetItemTooltip("%s", keys);
		ImGui::Spacing();

		UiInputFloat(_("Z offset (m)"), &gBrushZOffset, 0.1f, 1.0f, "%.2f");
		ImGui::SetItemTooltip(_("Shift along Z after ground snap.\n"
			"Negative sinks the object into the ground (useful for trees on slopes).\n"
			"Positive lifts it off the surface."));

		// Brush size + scatter
		UiInputFloat(_("Radius (m)"), &gBrushRadius, 0.5f, 5.0f, "%.2f");
		if(gBrushRadius < 0.0f) gBrushRadius = 0.0f;
		if(gBrushRadius > 500.0f) gBrushRadius = 500.0f;
		ImGui::SetItemTooltip(_("Brush disc size. 0 = single object under cursor.\n"
			"When > 0, each click scatters Count objects inside this radius."));

		ImGui::BeginDisabled(gBrushRadius <= 0.01f);
		UiInputInt(_("Count / click"), &gBrushCount, 1, 5);
		if(gBrushCount < 1) gBrushCount = 1;
		if(gBrushCount > 128) gBrushCount = 128;
		ImGui::SetItemTooltip(_("Number of objects scattered per click when Radius > 0.\n"
			"Capped at 128 to keep a single click undoable as one step."));
		ImGui::EndDisabled();

		// Yaw range
		float yaw[2] = { gBrushYawMin, gBrushYawMax };
		if(UiInputFloat2(_("Yaw min/max (\xC2\xB0)"), yaw, "%.0f")){
			gBrushYawMin = yaw[0];
			gBrushYawMax = yaw[1];
		}
		if(gBrushYawMin < -360.0f) gBrushYawMin = -360.0f;
		if(gBrushYawMax > 360.0f) gBrushYawMax = 360.0f;
		if(gBrushYawMax < gBrushYawMin) gBrushYawMax = gBrushYawMin;
		ImGui::SetItemTooltip(_("Yaw rotation range in degrees.\n"
			"Both equal = fixed angle (0/0 = no rotation).\n"
			"Different = uniform random between them (e.g. 0/360 for full random)."));

		// Drag pacing
		UiInputFloat(_("Spacing (m)"), &gBrushSpacing, 0.25f, 1.0f, "%.2f");
		if(gBrushSpacing < 0.0f) gBrushSpacing = 0.0f;
		ImGui::SetItemTooltip(_("Minimum world distance between drag-paint bursts.\n"
			"0 disables the distance gate (delay alone controls the rate).\n"
			"Single clicks always fire regardless."));

		UiInputFloat(_("Delay (ms)"), &gBrushDelayMs, 10.0f, 100.0f, "%.0f");
		if(gBrushDelayMs < 0.0f) gBrushDelayMs = 0.0f;
		if(gBrushDelayMs > 10000.0f) gBrushDelayMs = 10000.0f;
		ImGui::SetItemTooltip(_("Minimum time between drag-paint bursts, in milliseconds.\n"
			"0 = no delay. Combines with Spacing — both constraints must pass."));
		UiCheckbox(_("Align to surface##brush"), &gBrushAlignToSurface);
		ImGui::SetItemTooltip(_("Rotate placed objects so their up-axis matches the surface normal.\n"
			"Use with care — some tree models look better upright on slopes."));
	}
	MapToolsTab(0);
	ImGui::End();
}

// Settings that are set once and rarely touched again.
static MapCheckResult gMapCheck;
static bool gMapCheckDone;
static bool gMapCheckShowNotes = true;

// Run before saving and testing; it never stops either, only reports.
static void
uiMapCheckBefore(const char *action)
{
	RunMapCheck(gPawnSaveFormat, &gMapCheck, true);
	gMapCheckDone = true;
	std::string summary = MapCheckSummary(gMapCheck);
	if(summary.empty())
		return;
	const char *fmt = strcmp(action, "saving") == 0 ? _("Map check before saving: %s. %s opens the list.") :
		_("Map check before testing: %s. %s opens the list.");
	ToastFor(TOAST_SAVE, 8.0f, fmt, summary.c_str(), uiKey(SC_WINDOW_MAP_CHECK));
}

// What the map sets for the whole server; only what is ticked is written.
static void
uiMapSettingsWindow(void)
{
	ImGuiWindowFlags flags = UiPlaceToolWindow(LI(ICON_FA_SLIDERS, "Map Settings"), 26.0f, true);
	if(!ImGui::Begin(LI(ICON_FA_SLIDERS, "Map Settings"), &showMapSettingsWindow, flags)){
		ImGui::End();
		return;
	}
	uiFitItemsToPanel();
	ImGui::TextWrapped("%s", _("These apply to the whole server. What you leave off keeps the game's default and isn't written."));
	MapSettings s = GetMapSettings();
	bool changed = false;
	auto toggle = [&](const char *label, int flag, const char *tip){
		bool on = s.set & flag;
		bool picked = UiCheckbox(label, &on);
		if(picked){
			s.set ^= flag;
			changed = true;
		}
		ImGui::SetItemTooltip("%s", tip);
		return picked && on;
	};

	ImGui::SeparatorText(_("World"));
	if(toggle(_("Gravity"), MAP_SET_GRAVITY, "SetGravity"))
		s.gravity = 0.008f;
	if(s.set & MAP_SET_GRAVITY){
		if(UiInputFloat(_("Strength"), &s.gravity, 0.001f, 0.002f, "%.4f")) changed = true;
		ImGui::SetItemTooltip("%s", _("The game's own is 0.008. Lower makes players and vehicles float longer."));
	}
	if(toggle(_("World bounds"), MAP_SET_WORLD_BOUNDS, _("SetPlayerWorldBounds: players can't walk out of this "
	   "rectangle. It shows as a red outline in the view."))){
		s.minX = floorf(TheCamera.m_target.x) - 200.0f;
		s.minY = floorf(TheCamera.m_target.y) - 200.0f;
		s.maxX = s.minX + 400.0f;
		s.maxY = s.minY + 400.0f;
	}
	if(s.set & MAP_SET_WORLD_BOUNDS){
		if(UiInputFloat(_("West (min X)"), &s.minX, 5.0f, 50.0f, "%.1f")) changed = true;
		if(UiInputFloat(_("East (max X)"), &s.maxX, 5.0f, 50.0f, "%.1f")) changed = true;
		if(UiInputFloat(_("South (min Y)"), &s.minY, 5.0f, 50.0f, "%.1f")) changed = true;
		if(UiInputFloat(_("North (max Y)"), &s.maxY, 5.0f, 50.0f, "%.1f")) changed = true;
	}
	toggle(_("Close the game's interior entrances"), MAP_SET_NO_INTERIOR_ENTRANCES,
		_("DisableInteriorEnterExits: the yellow markers at shops and houses are gone."));
	toggle(_("No stunt bonuses"), MAP_SET_NO_STUNT_BONUS, "EnableStuntBonusForAll(false)");
	toggle(_("Camera passes through objects"), MAP_SET_NO_OBJECT_CAMERA_COL,
		_("SetObjectsDefaultCameraCol: for every object. One object has its own setting in Object Info."));

	ImGui::SeparatorText(_("Players"));
	toggle(_("Hide name tags"), MAP_SET_HIDE_NAMETAGS, "ShowNameTags(false)");
	if(!(s.set & MAP_SET_HIDE_NAMETAGS)){
		toggle(_("Name tags show through walls"), MAP_SET_NAMETAGS_NO_LOS, "DisableNameTagLOS");
		if(toggle(_("Name tag distance"), MAP_SET_NAMETAG_DISTANCE, "SetNameTagDrawDistance"))
			s.nameTagDistance = 70.0f;
		if(s.set & MAP_SET_NAMETAG_DISTANCE)
			if(UiInputFloat(_("Seen from"), &s.nameTagDistance, 5.0f, 20.0f, "%.1f m")) changed = true;
	}
	const char *modes[] = { _("Not set"), _("Off"), _("All players"), _("Nearby players") };
	int mode = s.set & MAP_SET_MARKERS ? s.playerMarkers + 1 : 0;
	if(UiCombo(_("Player markers"), &mode, modes, IM_ARRAYSIZE(modes))){
		s.set = mode ? s.set | MAP_SET_MARKERS : s.set & ~MAP_SET_MARKERS;
		s.playerMarkers = mode ? mode - 1 : 0;
		changed = true;
	}
	ImGui::SetItemTooltip("%s", _("ShowPlayerMarkers: the players' dots on the radar."));
	if(toggle(_("Limit the marker distance"), MAP_SET_MARKER_RADIUS, "LimitPlayerMarkerRadius"))
		s.markerRadius = 200.0f;
	if(s.set & MAP_SET_MARKER_RADIUS)
		if(UiInputFloat(_("Marker distance"), &s.markerRadius, 10.0f, 50.0f, "%.1f m")) changed = true;
	if(changed)
		SetMapSettings(s, true);
	ImGui::End();
}

static void
uiMapCheckWindow(void)
{
	ImGuiWindowFlags flags = UiPlaceToolWindow(LI(ICON_FA_LIST, "Map Check"), 30.0f, false);
	if(!ImGui::Begin(LI(ICON_FA_LIST, "Map Check"), &showMapCheckWindow, flags)){
		ImGui::End();
		return;
	}
	uiFitItemsToPanel();
	// What will break in game: the verdict, then the issues to click
	// through, then Check again at the foot.
	if(!gMapCheckDone){
		RunMapCheck(gPawnSaveFormat, &gMapCheck, true);
		gMapCheckDone = true;
	}
	std::string summary = MapCheckSummary(gMapCheck);
	ImGui::AlignTextToFramePadding();
	if(summary.empty())
		ImGui::TextColored(UiSemanticColor(UI_COLOR_SUCCESS), TI(ICON_FA_CHECK, "Nothing that will break in game."));
	else
		ImGui::TextColored(UiSemanticColor(UI_COLOR_WARNING), "%s %s", ICON_FA_TRIANGLE_EXCLAMATION, summary.c_str());
	ImGui::SetItemTooltip("%s", gMapCheck.pawnFormat == PAWN_CODE_STREAMER ? _("for Streamer code") : _("for native code"));
	// Notes (what is fine but worth knowing) at the row's end.
	{
		const char *notes = _("Notes");
		float w = ImGui::CalcTextSize(notes).x + ImGui::GetFontSize() * 2.0f + ImGui::GetStyle().ItemInnerSpacing.x;
		ImGui::SameLine(ImGui::GetWindowContentRegionMax().x - w);
		UiCheckbox(notes, &gMapCheckShowNotes);
		ImGui::SetItemTooltip(_("Also list what is fine but worth knowing."));
	}
	ImGui::Spacing();

	float footer = ImGui::GetFrameHeight() + ImGui::GetStyle().ItemSpacing.y * 2.0f;
	ImGui::BeginChild("##map_check_items", ImVec2(0, -footer));
	const char *lastCategory = nil;
	for(size_t i = 0; i < gMapCheck.items.size(); i++){
		const MapCheckItem &item = gMapCheck.items[i];
		if(item.severity == MAPCHECK_INFO && !gMapCheckShowNotes)
			continue;
		if(lastCategory == nil || strcmp(lastCategory, item.category) != 0){
			UiHeading(item.category);
			lastCategory = item.category;
		}
		ImVec4 colour = item.severity == MAPCHECK_ERROR ? UiSemanticColor(UI_COLOR_ERROR) :
			item.severity == MAPCHECK_WARNING ? UiSemanticColor(UI_COLOR_WARNING) :
			ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled);
		const char *icon = item.severity == MAPCHECK_ERROR ? ICON_FA_XMARK :
			item.severity == MAPCHECK_WARNING ? ICON_FA_TRIANGLE_EXCLAMATION : ICON_FA_CIRCLE_INFO;
		ImGui::PushID((int)i);
		ImGui::TextColored(colour, "%s", icon);
		ImGui::SetItemTooltip("%s", MapCheckSeverityName(item.severity));
		ImGui::SameLine();
		ImGui::PushTextWrapPos(0.0f);
		if(item.instances.empty() && item.textDraw < 0)
			ImGui::TextUnformatted(item.text.c_str());
		else if(item.textDraw >= 0){
			if(ImGui::Selectable(item.text.c_str()))
				SelectTextDraw(item.textDraw);
		}
		else if(ImGui::Selectable(item.text.c_str(), false, ImGuiSelectableFlags_AllowDoubleClick)){
			ClearSelection();
			for(int id : item.instances){
				ObjectInst *inst = GetInstanceByID(id);
				if(inst && !inst->m_isDeleted){
					SetInstanceHidden(inst, false);
					inst->Select();
				}
			}
			if(ImGui::IsMouseDoubleClicked(0))
				FocusSelection();
		}
		if(!item.instances.empty())
			ImGui::SetItemTooltip(_("Click to select it, double-click to go there."));
		ImGui::PopTextWrapPos();
		ImGui::PopID();
	}
	ImGui::EndChild();
	if(UiFooterButton(TI(ICON_FA_ROTATE, "Check again"))){
		RunMapCheck(gPawnSaveFormat, &gMapCheck, true);
		gMapCheckDone = true;
	}
	ImGui::End();
}

float
GetUiScale(void)
{
	return gUiScale;
}

void
SetUiScale(float scale)
{
	gUiScale = clamp(scale, 0.6f, 2.5f);
	ImGui::GetIO().FontGlobalScale = gUiScale;
	saveSaveSettings();
}

void
StepUiScale(float steps)
{
	// Tenths, so a few steps land back on 1.0.
	SetUiScale(floorf(gUiScale * 10.0f + 0.5f) / 10.0f + steps * 0.1f);
	Toast(TOAST_SELECTION, _("Interface size %.0f%%"), gUiScale * 100.0f);
}

// The chord being rebound in Preferences > Shortcuts, or -1.
static int gShortcutCaptureAction = -1;
static int gShortcutCaptureSlot;

static void
uiShortcutPreferences(void)
{
	bool changed = false;
	if(gShortcutCaptureAction >= 0){
		// Keys go to the rebind, not to the camera or other shortcuts.
		ImGui::SetNextFrameWantCaptureKeyboard(true);
		ShortcutChord chord;
		if(ShortcutReadPressedChord(&chord)){
			SetShortcutChord(gShortcutCaptureAction, gShortcutCaptureSlot, chord);
			gShortcutCaptureAction = -1;
			changed = true;
		}
	}
	ShortcutsSetCapturing(gShortcutCaptureAction >= 0);

	ImGui::TextWrapped(_("Click a key to change it, then press the new key with any Ctrl, Shift or Alt. "
		"Right-click a key to clear it. Shortcuts never fire while you type in a field."));
	if(ImGui::Button(TI(ICON_FA_ROTATE_LEFT, "Reset all to defaults"))){
		ResetShortcuts();
		gShortcutCaptureAction = -1;
		changed = true;
	}
	static ImGuiTextFilter filter;
	ImGui::SameLine();
	filter.Draw("##shortcut_filter", -FLT_MIN);
	if(!filter.IsActive())
		ImGui::SetItemTooltip(_("Filter by action or key"));

	ImGuiTableFlags flags = ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH |
		ImGuiTableFlags_ScrollY | ImGuiTableFlags_SizingStretchProp;
	if(ImGui::BeginTable("##shortcut_prefs", 4, flags, ImVec2(0.0f, ImGui::GetContentRegionAvail().y))){
		float keyWidth = ImGui::GetFontSize() * 7.5f;
		ImGui::TableSetupScrollFreeze(0, 1);
		ImGui::TableSetupColumn(_("Action"), ImGuiTableColumnFlags_WidthStretch);
		ImGui::TableSetupColumn(_("Key"), ImGuiTableColumnFlags_WidthFixed, keyWidth);
		ImGui::TableSetupColumn(_("Also"), ImGuiTableColumnFlags_WidthFixed, keyWidth);
		ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, ImGui::GetFrameHeight());
		ImGui::TableHeadersRow();
		const char *lastSection = nil;
		for(int action = 0; action < SC_NUM_ACTIONS; action++){
			const ShortcutInfo *info = GetShortcutInfo(action);
			char searchable[256];
			snprintf(searchable, sizeof(searchable), "%s %s %s", _(info->section), _(info->name), ShortcutLabel(action));
			if(filter.IsActive() && !filter.PassFilter(searchable))
				continue;
			if(lastSection == nil || strcmp(lastSection, info->section) != 0){
				ImGui::TableNextRow();
				ImGui::TableSetColumnIndex(0);
				UiHeading(_(info->section));
				lastSection = info->section;
			}
			ImGui::PushID(action);
			ImGui::TableNextRow();
			ImGui::TableSetColumnIndex(0);
			ImGui::AlignTextToFramePadding();
			ImGui::TextUnformatted(_(info->name));
			for(int slot = 0; slot < SHORTCUT_CHORDS; slot++){
				ImGui::TableSetColumnIndex(1 + slot);
				ImGui::PushID(slot);
				bool capturing = gShortcutCaptureAction == action && gShortcutCaptureSlot == slot;
				char name[64];
				ShortcutChordName(GetShortcutChord(action, slot), name, sizeof(name));
				int conflict = capturing ? -1 : ShortcutConflict(action, slot);
				if(capturing)
					ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));
				else if(conflict >= 0)
					ImGui::PushStyleColor(ImGuiCol_Text, UiSemanticColor(UI_COLOR_WARNING));
				char label[96];
				snprintf(label, sizeof(label), "%s##key", capturing ? _("Press a key...") : name[0] ? name : "-");
				if(ImGui::Button(label, ImVec2(-FLT_MIN, 0.0f))){
					if(capturing)
						gShortcutCaptureAction = -1;
					else{
						gShortcutCaptureAction = action;
						gShortcutCaptureSlot = slot;
					}
				}
				if(capturing || conflict >= 0)
					ImGui::PopStyleColor();
				if(ImGui::IsItemClicked(ImGuiMouseButton_Right)){
					SetShortcutChord(action, slot, ShortcutChord{ 0, 0 });
					if(capturing)
						gShortcutCaptureAction = -1;
					changed = true;
				}
				if(conflict >= 0)
					ImGui::SetItemTooltip(_("Also used by \"%s\" (%s). Both run when it is pressed."),
						_(GetShortcutInfo(conflict)->name), _(GetShortcutInfo(conflict)->section));
				else if(capturing)
					ImGui::SetItemTooltip(_("Press the new key. Click again to keep the old one."));
				ImGui::PopID();
			}
			ImGui::TableSetColumnIndex(3);
			if(!ShortcutIsDefault(action)){
				if(ImGui::SmallButton(ICON_FA_ROTATE_LEFT)){
					for(int slot = 0; slot < SHORTCUT_CHORDS; slot++)
						SetShortcutChord(action, slot, GetDefaultShortcutChord(action, slot));
					changed = true;
				}
				char defaults[2][48];
				ShortcutChordName(GetDefaultShortcutChord(action, 0), defaults[0], sizeof(defaults[0]));
				ShortcutChordName(GetDefaultShortcutChord(action, 1), defaults[1], sizeof(defaults[1]));
				ImGui::SetItemTooltip(_("Back to the default: %s%s%s"), defaults[0][0] ? defaults[0] : _("none"),
					defaults[1][0] ? " / " : "", defaults[1]);
			}
			ImGui::PopID();
		}
		ImGui::EndTable();
	}
	if(changed)
		saveSaveSettings();
}

static void
uiGeneralPreferences(void)
{
	bool changed = false;

	UiHeading(_("Interface"));
	if(uiLanguagePreferences())
		changed = true;
	float scale = ImGui::GetIO().FontGlobalScale;
	if(UiSliderFloat(_("UI scale"), &scale, 0.6f, 2.5f, "%.2fx")){
		ImGui::GetIO().FontGlobalScale = scale;
		gUiScale = scale;
	}
	changed |= ImGui::IsItemDeactivatedAfterEdit();
	int theme = GetUiTheme();
	if(UiBeginCombo(_("Theme"), GetUiThemeName(theme))){
		for(int t = 0; t < NumUiThemes(); t++){
			if(t == UI_THEME_FIRST_PALETTE)
				ImGui::Separator();
			if(ImGui::Selectable(GetUiThemeName(t), t == theme)){
				SetUiTheme(t);
				changed = true;
			}
			if(t == theme)
				ImGui::SetItemDefaultFocus();
		}
		ImGui::EndCombo();
	}
	changed |= UiCheckbox(_("Snap panels to edges and each other"), &gPanelSnap);
	ImGui::SetItemTooltip(_("Hold Alt while dragging to place a panel freely."));
	changed |= UiCheckbox(_("Show getting started card on empty maps"), &gShowStartGuide);
	changed |= KeycastPreferences();

	UiHeading(_("Maps"));
	changed |= UiCheckbox(_("Reopen last map on startup"), &gReopenLastMap);
	bool autosaveChanged = UiCheckbox(_("Autosave unsaved maps"), &gAutosaveEnabled);
	ImGui::SetItemTooltip(_("Writes a copy of the open map to the autosave folder in Haumea's config\n"
		"folder while it has unsaved changes. File > Recover Autosave opens them.\n"
		"The map file itself is only written by Save."));
	ImGui::BeginDisabled(!gAutosaveEnabled);
	ImGui::Indent();
	int autosaveMinutes = gAutosaveIntervalSeconds / 60;
	if(UiSliderInt(_("Every (minutes)"), &autosaveMinutes, 1, 30)){
		gAutosaveIntervalSeconds = autosaveMinutes * 60;
		autosaveChanged = true;
	}
	autosaveChanged |= UiSliderInt(_("Copies to keep"), &gAutosaveKeepCount, 1, 50);
	ImGui::Unindent();
	ImGui::EndDisabled();
	if(autosaveChanged){
		sanitizeAutosaveSettings();
		changed = true;
	}
	changed |= UiCheckbox(_("Confirm before reloading game files"), &gConfirmReloadGame);
	ImGui::SetItemTooltip(_("When off, Reload Game Files restarts at once if there are no unsaved changes.\nUnsaved changes always ask first."));

	UiHeading(_("Notifications"));
	uiNotificationSettings();

	if(changed)
		saveSaveSettings();
}

static void
uiCameraPreferences(void)
{
	bool changed = false;
	UiHeading(_("Mouse"));
	char lookId[64];
	UiFieldLabel(_("Look around with"), lookId, sizeof(lookId));
	for(int button = 1; button <= 3; button++){
		if(button > 1) ImGui::SameLine();
		char label[32];
		snprintf(label, sizeof(label), "%s##camera_look_button", cameraMouseButtonName(button));
		if(ImGui::RadioButton(label, gCameraLookButton == button)){
			gCameraLookButton = button;
			changed = true;
		}
	}
	ImGui::SetItemTooltip("%s", gCameraLookButton == 1 ?
		_("Hold it and drag to look, and fly with W/A/S/D (Q/E down and up) while it's held;\n"
		"a click without dragging still selects.\n"
		"While brushing, LMB paints, so hold RMB to look.") :
		_("Hold it and drag to look, and fly with W/A/S/D (Q/E down and up) while it's held;\n"
		"a click without dragging still selects."));
	UiHeading(_("Flying"));
	changed |= UiCheckbox(_("Accelerate fly movement"), &gFlyAcceleration);
	ImGui::SetItemTooltip(_("When off, flying (W/A/S/D and Q/E with the look button held) goes at the constant fly speed below."));
	ImGui::BeginDisabled(gFlyAcceleration);
	UiSliderFloat(_("Fly speed"), &gFlySpeed, 0.1f, 70.0f, "%.2f");
	ImGui::EndDisabled();
	UiSliderFloat(_("Fast (Shift)"), &gFlyFastMul, 1.0f, 10.0f, "x%.2f");
	UiSliderFloat(_("Slow (Alt)"), &gFlySlowMul, 0.05f, 1.0f, "x%.2f");
	UiSliderFloat(_("FOV wheel step"), &gFovWheelStep, 0.1f, 15.0f, "%.2f deg");
	ImGui::SetItemTooltip(_("How much the field of view changes per mouse wheel step."));

	if(changed)
		saveSaveSettings();
}

static void
uiPerformancePreferences(void)
{
	bool changed = false;
	UiHeading(_("View"));
	changed |= UiSliderFloat(_("Stream distance"), &gStreamDistance, 50.0f, 5000.0f, "%.0f m", ImGuiSliderFlags_AlwaysClamp);
	ImGui::SetItemTooltip("%s\n%s", _("One distance for all objects, independent of model, weather and time of day."),
		_("Higher distances show more objects and use more GPU and memory."));
	// The SA-MP client's own far clip (CGame::UpdateFarClippingPlane):
	// players never see further than this, so past it is editor-only.
	if(gStreamDistance > 1250.0f)
		ImGui::TextColored(UiSemanticColor(UI_COLOR_INFO), "%s",
			_("Players see at most 1250 m (400 m inside interiors): objects further away only show in the editor."));
	bool fog = gFogMode != FOG_OFF;
	if(UiCheckbox(_("Distance fog"), &fog)){
		gFogMode = fog ? FOG_LIGHT : FOG_OFF;
		changed = true;
	}
	ImGui::SetItemTooltip(_("Blends distant objects into the horizon to soften the stream cutoff."));
	UiHeading(_("Frame rate"));
	{
		char rate[48];
		snprintf(rate, sizeof(rate), _("%.0f FPS  /  %.1f ms"), ImGui::GetIO().Framerate, 1000.0f/max(ImGui::GetIO().Framerate, 1.0f));
		UiInfoRow(_("Now"), rate, _("Background windows run at up to 30 FPS."));
	}
	changed |= UiCheckbox(_("VSync"), &gVSync);
	ImGui::SetItemTooltip(_("Matches the display refresh rate to reduce tearing. Turn off for uncapped FPS."));
	bool limited = gFrameLimit > 0;
	if(UiCheckbox(_("Limit frame rate"), &limited)){
		gFrameLimit = limited ? 144 : 0;
		changed = true;
	}
	if(limited){
		// Under its switch: the switch row fills the width.
		ImGui::Indent();
		ImGui::SetNextItemWidth(-FLT_MIN);
		changed |= ImGui::SliderInt("##frame_limit", &gFrameLimit, 30, 360, "%d FPS", ImGuiSliderFlags_AlwaysClamp);
		ImGui::Unindent();
	}
	// Renderer details most people never change: folded.
	if(!UiSection(L("Graphics"))){
		if(changed) saveSaveSettings();
		return;
	}
	uint32 activeAASamples = sanitizeAASamples(rw::Engine::getMultiSamplingLevels());
	uint32 maxAASamples = sanitizeAASamples(rw::Engine::getMaxMultiSamplingLevels());
	static const uint32 aaOptions[] = { 1, 2, 4, 8, 16 };
	if(UiBeginCombo(_("Anti-aliasing"), getAASamplesLabel(gRequestedAASamples))){
		for(uint32 samples : aaOptions){
			if(samples > 1 && (maxAASamples <= 1 || samples > maxAASamples))
				continue;

			bool selected = gRequestedAASamples == samples;
			if(ImGui::Selectable(getAASamplesLabel(samples), selected)){
				if(gRequestedAASamples != samples){
					gRequestedAASamples = samples;
					sk::requestedMultiSamplingLevels = samples;
					SaveEditorSettingsNow();
					Toast(TOAST_SAVE, _("Anti-aliasing set to %s. Restart Haumea to apply it."),
						getAASamplesLabel(samples));
				}
			}
			if(selected)
				ImGui::SetItemDefaultFocus();
		}
		ImGui::EndCombo();
	}
	if(maxAASamples <= 1)
		ImGui::TextDisabled(_("MSAA is not reported by the current renderer/device."));
	else if(activeAASamples != gRequestedAASamples)
		ImGui::TextDisabled(_("Restart Haumea to apply the new anti-aliasing level."));
	if(RendererChoiceAvailable()){
		// The renderers' own names aren't translated.
		auto label = [](int i){ return i == RENDERER_AUTO ? _("Automatic") : i == RENDERER_OPENGL ? "OpenGL 3.3" : "Direct3D 9"; };
#ifdef RW_D3D9
		const int running = RENDERER_D3D9;
#else
		const int running = RENDERER_OPENGL;
#endif
		if(UiBeginCombo(_("Renderer"), label(gRendererChoice))){
			for(int i = RENDERER_AUTO; i <= RENDERER_D3D9; i++){
				bool selected = gRendererChoice == i;
				if(ImGui::Selectable(label(i), selected) && !selected){
					gRendererChoice = i;
					gRendererGlFailed = false;	// a choice tries OpenGL again
					SaveEditorSettingsNow();
				}
				if(selected)
					ImGui::SetItemDefaultFocus();
			}
			ImGui::EndCombo();
		}
		ImGui::SetItemTooltip(_("Automatic uses OpenGL, and Direct3D 9 when OpenGL doesn't start on this PC."));
		int wanted = gRendererChoice != RENDERER_AUTO ? gRendererChoice :
			gRendererGlFailed ? RENDERER_D3D9 : RENDERER_OPENGL;
		UiInfoRow(_("Running"), label(running), gRendererGlFailed && gRendererChoice == RENDERER_AUTO ?
			_("OpenGL didn't start on this PC, so Automatic uses Direct3D 9.") : nullptr);
		if(wanted != running){
			ImGui::TextColored(UiSemanticColor(UI_COLOR_WARNING), "%s", _("Restart Haumea to switch renderers."));
			if(ImGui::Button(_("Restart now"), ImVec2(-FLT_MIN, 0)))
				restartHaumeaFromUi();
		}
	}
	UiCheckbox(_("Post effects"), &gRenderPostFX);
	if(params.timecycle == GAME_SA){
		bool colourFilter = gColourFilter != 0;
		if(UiCheckbox(_("Colour filter"), &colourFilter))
			gColourFilter = colourFilter ? PLATFORM_PC : 0;
		ImGui::SetItemTooltip(_("The PC game's time-of-day colour grading."));
	}
	UiCheckbox(_("Sky"), &gRenderBackground);
	UiCheckbox(_("Backface culling"), &gDoBackfaceCulling);
	if(params.timecycle == GAME_SA)
		UiCheckbox(_("Interior and tunnel lighting"), &gEnableTimecycleBoxes);
	if(changed) saveSaveSettings();
}

static void
uiPreferencesWindow(void)
{
	// Leave room for translated tab names, including Privacy and Namaka.
	ImGui::SetNextWindowSize(ImVec2(ImGui::GetFontSize() * 62.0f, ImGui::GetFontSize() * 32.0f), ImGuiCond_FirstUseEver);
	uiNextPanelSizeConstraints();
	if(!ImGui::Begin(LI(ICON_FA_GEAR, "Preferences"), &showPreferencesWindow)){
		ImGui::End();
		gShortcutCaptureAction = -1;
		ShortcutsSetCapturing(false);
		return;
	}
	// A list of sections on the left and the chosen one on the right, like
	// a system settings window: every section's name is always in view.
	enum { PREF_GENERAL, PREF_PERFORMANCE, PREF_CAMERA, PREF_WORKSPACE, PREF_TESTSERVER,
		PREF_SHORTCUTS, PREF_UPDATES, PREF_PRIVACY, PREF_NAMAKA, PREF_COUNT };
	static int section = PREF_GENERAL;
	const char *names[PREF_COUNT] = {
		TI(ICON_FA_GEAR, "General"), TI(ICON_FA_BOLT, "Performance"), TI(ICON_FA_VIDEO, "Camera"),
		TI(ICON_FA_FOLDER_OPEN, "Workspace"), TI(ICON_FA_GAMEPAD, "Test server"), TI(ICON_FA_LIST, "Shortcuts"),
		TI(ICON_FA_ROTATE, "Updates"), TI(ICON_FA_LOCK, "Privacy"), ICON_FA_USERS "  Namaka",
	};
	float fs = ImGui::GetFontSize();
	ImGui::PushStyleColor(ImGuiCol_ChildBg, ImGui::GetStyleColorVec4(ImGuiCol_TitleBg));
	ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 6.0f);
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(6.0f, 6.0f));
	ImGui::BeginChild("##pref_sections", ImVec2(fs*11.5f, 0), ImGuiChildFlags_AlwaysUseWindowPadding);
	ImGui::PushStyleVar(ImGuiStyleVar_SelectableTextAlign, ImVec2(0.0f, 0.5f));
	ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, 2.0f));
	for(int i = 0; i < PREF_COUNT; i++){
		bool on = section == i;
		if(on){
			ImVec4 a = ImGui::GetStyleColorVec4(ImGuiCol_CheckMark);
			ImGui::PushStyleColor(ImGuiCol_Header, ImVec4(a.x, a.y, a.z, 0.28f));
		}
		if(ImGui::Selectable(names[i], on, 0, ImVec2(0, fs*1.9f)))
			section = i;
		if(on)
			ImGui::PopStyleColor();
	}
	ImGui::PopStyleVar(2);
	ImGui::EndChild();
	ImGui::PopStyleVar(2);
	ImGui::PopStyleColor();
	ImGui::SameLine(0.0f, fs*0.8f);

	ImGui::BeginChild("##pref_content", ImVec2(0, 0));
	uiFitItemsToPanel();
	// One width for every field, with its label beside it: the page reads as a column.
	ImGui::PushItemWidth(std::min(fs*18.0f, ImGui::GetContentRegionAvail().x*0.6f));
	if(section != PREF_SHORTCUTS){
		gShortcutCaptureAction = -1;
		ShortcutsSetCapturing(false);
	}
	switch(section){
	case PREF_GENERAL: {
		uiGeneralPreferences();
		ImGui::Spacing();
		float half = floorf((ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) * 0.5f);
		if(ImGui::Button(TI(ICON_FA_TABLE_COLUMNS, "Reset panel layout"), ImVec2(half, 0)))
			uiResetPanelLayout();
		ImGui::SameLine();
		if(ImGui::Button(_("Open fonts folder"), ImVec2(half, 0)))
			uiOpenFontsFolder();
		ImGui::SetItemTooltip(_("Fonts for material text: SA-MP's own and the free stand-ins are put\n"
			"there; add other .ttf files to it."));
		break;
	}
	case PREF_PERFORMANCE: uiPerformancePreferences(); break;
	case PREF_CAMERA: uiCameraPreferences(); break;
	case PREF_WORKSPACE: uiWorkspaceSettings(); break;
	case PREF_TESTSERVER: TestServerPreferences(); break;
	case PREF_SHORTCUTS: uiShortcutPreferences(); break;
	case PREF_UPDATES: UpdaterPreferences(); break;
	case PREF_PRIVACY:
		if(DiscordPresencePreferences())saveSaveSettings();
		ImGui::Spacing();
		TelemetryPreferences();
		ImGui::Spacing();
		CrashReportsPreferences();
		break;
	case PREF_NAMAKA:
		NamakaListenSwitch();
		if(ImGui::Button(_("Open Namaka..."), ImVec2(-FLT_MIN, 0)))
			showNamakaWindow = true;
		ImGui::SetItemTooltip(_("Install, repair or update Namaka, and connect an AI assistant (Claude, Codex…)."));
		break;
	}
	ImGui::PopItemWidth();
	ImGui::EndChild();
	ImGui::End();
}

static const char*
uiObjectLabel(const ObjectInst *inst, char *buf, size_t size)
{
	const ObjectPawnProperties *properties = GetObjectPawnProperties(inst);
	ObjectDef *obj = inst ? GetObjectDef(inst->m_objectId) : nil;
	int kind = GetSampElementKind(inst);
	char what[64];
	if(kind == SAMP_ELEMENT_LABEL){
		// The label's first line, without colour embeds.
		size_t n = 0;
		for(const char *p = properties->labelText; *p && *p != '\n' && n + 1 < 28; p++){
			if(p[0] == '{' && strlen(p) >= 8 && p[7] == '}'){ p += 7; continue; }
			what[n++] = *p;
		}
		what[n] = '\0';
		if(strlen(properties->labelText) > n)
			snprintf(what + n, sizeof(what) - n, "...");
	}else if(kind != SAMP_ELEMENT_OBJECT)
		snprintf(what, sizeof(what), "%s", _(GetSampElementKindName(kind)));
	else
		snprintf(what, sizeof(what), "%s", obj ? obj->m_name : "?");
	if(inst == nil)
		snprintf(buf, size, "%s", _("(none)"));
	else if(properties->name[0])
		snprintf(buf, size, "%s (%s)", properties->name, what);
	else if(kind == SAMP_ELEMENT_LABEL)
		snprintf(buf, size, "\"%s\" #%d", what, inst->m_id);
	else
		snprintf(buf, size, "%s #%d", what, inst->m_id);
	return buf;
}

// Distinct groups used by live objects, sorted.
static void
uiCollectObjectGroups(std::vector<std::string> &groups)
{
	groups.clear();
	for(CPtrNode *p = instances.first; p; p = p->next){
		ObjectInst *inst = (ObjectInst*)p->item;
		if(inst->m_isDeleted || inst->m_pawnProperties == nil ||
		   inst->m_pawnProperties->group[0] == '\0')
			continue;
		std::string group = inst->m_pawnProperties->group;
		if(std::find(groups.begin(), groups.end(), group) == groups.end())
			groups.push_back(group);
	}
	std::sort(groups.begin(), groups.end());
}

static bool
uiGroupPicker(const char *label, char *group, size_t size)
{
	bool changed = false;
	float buttonWidth = ImGui::GetFrameHeight();
	ImGui::PushID(label);
	// Its name in the left column, then the field and the list of groups.
	char unusedId[128];
	UiFieldLabel(label, unusedId, sizeof(unusedId));
	ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - buttonWidth - ImGui::GetStyle().ItemInnerSpacing.x);
	if(ImGui::InputTextWithHint("##group", _("no group"), group, size))
		changed = true;
	ImGui::SameLine(0.0f, ImGui::GetStyle().ItemInnerSpacing.x);
	if(ImGui::BeginCombo("##groups", "", ImGuiComboFlags_NoPreview)){
		std::vector<std::string> groups;
		uiCollectObjectGroups(groups);
		if(ImGui::Selectable(_("(no group)"), group[0] == '\0')){
			group[0] = '\0';
			changed = true;
		}
		for(size_t i = 0; i < groups.size(); i++)
			if(ImGui::Selectable(groups[i].c_str(), groups[i] == group)){
				strncpy(group, groups[i].c_str(), size-1);
				group[size-1] = '\0';
				changed = true;
			}
		ImGui::EndCombo();
	}
	ImGui::PopID();
	return changed;
}

// ---- SA-MP elements ----

struct UiNamedValue { int value; const char *name; };

// The search text of the open ID combo; one popup is open at a time.
static char uiIdComboFilter[48];

static const UiNamedValue uiPickupModels[] = {
	{ 1239, N_("Info") }, { 1240, N_("Health (heart)") }, { 1242, N_("Armour") },
	{ 1241, N_("Adrenaline") }, { 1247, N_("Bribe (star)") }, { 1212, N_("Money") },
	{ 1274, N_("Dollar sign") }, { 1550, N_("Money bag") }, { 1210, N_("Briefcase") },
	{ 1272, N_("House (blue)") }, { 1273, N_("House (green)") }, { 1277, N_("Save disk") },
	{ 1275, N_("Clothes") }, { 1254, N_("Skull") }, { 1313, N_("Two skulls") },
	{ 1252, N_("Bomb") }, { 1253, N_("Camera") }, { 1276, N_("Tiki") },
	{ 1318, N_("Arrow") }, { 1559, N_("Diamond (entrance)") }, { 1248, N_("GTA III sign") },
	{ 1314, N_("Two players") }, { 1310, N_("Parachute") },
};

static const UiNamedValue uiPickupTypes[] = {
	{ 0, N_("0  Not pickupable") }, { 1, N_("1  Always there, cannot be picked up by script") },
	{ 2, N_("2  Respawns 30 s after pickup") }, { 3, N_("3  Respawns after death") },
	{ 4, N_("4  Disappears 15-20 s after creation") }, { 8, N_("8  Disappears without effect") },
	{ 11, N_("11  Blows up vehicles") }, { 12, N_("12  Blows up vehicles") },
	{ 13, N_("13  Slows vehicles down") }, { 14, N_("14  Picked up from vehicles only") },
	{ 15, N_("15  Respawns 30 s after pickup") }, { 19, N_("19  Disappears, plays pickup sound") },
	{ 22, N_("22  Respawns after death") }, { 23, N_("23  Disappears, can be walked through") },
};

static const char *uiWeaponNames[47] = {
	N_("Fist"), N_("Brass knuckles"), N_("Golf club"), N_("Nightstick"), N_("Knife"), N_("Baseball bat"),
	N_("Shovel"), N_("Pool cue"), N_("Katana"), N_("Chainsaw"), N_("Purple dildo"), N_("Dildo"),
	N_("Vibrator"), N_("Silver vibrator"), N_("Flowers"), N_("Cane"), N_("Grenade"), N_("Tear gas"),
	N_("Molotov"), N_(""), N_(""), N_(""), N_("Colt 45"), N_("Silenced pistol"), N_("Desert Eagle"),
	N_("Shotgun"), N_("Sawn-off"), N_("Combat shotgun"), N_("Micro SMG / Uzi"), N_("MP5"), N_("AK-47"),
	N_("M4"), N_("Tec-9"), N_("Country rifle"), N_("Sniper rifle"), N_("RPG"), N_("Heat-seeking RPG"),
	N_("Flamethrower"), N_("Minigun"), N_("Satchel charge"), N_("Detonator"), N_("Spraycan"),
	N_("Fire extinguisher"), N_("Camera"), N_("Night vision"), N_("Thermal goggles"), N_("Parachute"),
};

static const char *uiMapIconNames[64] = {
	N_("Marker (colour)"), N_("White square"), N_("Player"), N_("Player menu map"), N_("North"),
	N_("Airyard"), N_("Ammu-Nation"), N_("Barber"), N_("Big Smoke"), N_("Boatyard"), N_("Burger Shot"),
	N_("Quarry"), N_("Catalina"), N_("Cesar"), N_("Cluckin' Bell"), N_("Carl Johnson"), N_("C.R.A.S.H."),
	N_("Diner"), N_("Emmet"), N_("Enemy attack"), N_("Fire"), N_("Girlfriend"), N_("Hospital"), N_("Loco"),
	N_("Madd Dogg"), N_("Caligula's"), N_("MC Strap"), N_("Mod garage"), N_("OG Loc"), N_("Well Stacked Pizza"),
	N_("Police"), N_("Property (free)"), N_("Property (taken)"), N_("Race"), N_("Ryder"), N_("Save house"),
	N_("School"), N_("Mystery"), N_("Sweet"), N_("Tattoo"), N_("The Truth"), N_("Waypoint"), N_("Toreno's ranch"),
	N_("Triads"), N_("Triads casino"), N_("Clothes"), N_("Woozie"), N_("Zero"), N_("Date disco"),
	N_("Date drink"), N_("Date food"), N_("Truck"), N_("Cash"), N_("Flag"), N_("Gym"), N_("Impound"),
	N_("Light (red dot)"), N_("Runway"), N_("Gang (Ballas)"), N_("Gang (purple)"), N_("Gang (yellow)"),
	N_("Gang (neutral)"), N_("Gang (Grove)"), N_("Pay 'n' Spray"),
};

static const char *uiMapIconStyles[] = {
	N_("Local (MAPICON_LOCAL)"), N_("Global (MAPICON_GLOBAL)"),
	N_("Local checkpoint (MAPICON_LOCAL_CHECKPOINT)"), N_("Global checkpoint (MAPICON_GLOBAL_CHECKPOINT)"),
};

// Pawn colours are 0xRRGGBBAA.
// A numbered thing (skin, pickup model, sound) as one combo showing
// "id  name". Its popup takes any ID typed in and searches the named ones;
// draw the items with uiIdComboItem between this and ImGui::EndCombo().
// "id  name", unless the name already starts with its number.
static void
uiIdComboText(char *out, size_t size, int id, const char *name)
{
	char number[16];
	int length = snprintf(number, sizeof(number), "%d", id);
	if(name && strncmp(name, number, length) == 0 && name[length] == ' ')
		snprintf(out, size, "%s", name);
	else
		snprintf(out, size, "%d  %s", id, name ? name : "");
}

static bool
uiIdComboBegin(const char *label, int *value, const char *name, bool *changed)
{
	char preview[96];
	uiIdComboText(preview, sizeof(preview), *value, name);
	if(!ImGui::BeginCombo(label, preview, ImGuiComboFlags_HeightLarge))
		return false;
	ImGui::SetNextItemWidth(ImGui::GetFontSize() * 6.0f);
	if(UiInputInt(_("ID"), value, 0, 0)){
		*value = max(*value, 0);
		*changed = true;
	}
	ImGui::SameLine();
	if(ImGui::IsWindowAppearing())
		ImGui::SetKeyboardFocusHere();
	ImGui::SetNextItemWidth(-FLT_MIN);
	ImGui::InputTextWithHint("##filter", _("search"), uiIdComboFilter, sizeof(uiIdComboFilter));
	ImGui::Separator();
	return true;
}

static void
uiIdComboItem(int id, const char *name, int *value, bool *changed)
{
	char item[128];
	uiIdComboText(item, sizeof(item), id, name);
	if(uiIdComboFilter[0] && !ImStristr(item, nil, uiIdComboFilter, nil))
		return;
	if(ImGui::Selectable(item, id == *value)){
		*value = id;
		*changed = true;
	}
}

static bool
uiNamedValueCombo(const char *label, int *value, const UiNamedValue *values, int numValues)
{
	const char *name = nil;
	for(int i = 0; i < numValues; i++)
		if(values[i].value == *value){
			name = _(values[i].name);
			break;
		}
	bool changed = false;
	if(uiIdComboBegin(label, value, name, &changed)){
		for(int i = 0; i < numValues; i++)
			uiIdComboItem(values[i].value, _(values[i].name), value, &changed);
		ImGui::EndCombo();
	}
	return changed;
}

// "The Truth (truth)": the wiki's name for a game skin, then its model.
static void
uiSkinName(int skin, const char *model, char *out, size_t size)
{
	const char *wiki = nil;
	for(const WikiSkin &w : wikiSkins)
		if(w.id == skin){
			wiki = w.name;
			if(model)
				model = w.model;	// written the same way for every skin
			break;
		}
	if(wiki && model)
		snprintf(out, size, "%s (%s)", wiki, model);
	else
		snprintf(out, size, "%s", wiki ? wiki : model ? model : _("(no model)"));
}

static bool
uiSkinPicker(const char *label, int *skin)
{
	ObjectDef *obj = GetObjectDef(*skin);
	bool changed = false;
	// Skin 0 (CJ) has no model file and is drawn as skin 7.
	char name[128];
	uiSkinName(*skin, *skin == 0 ? "cj" : obj && obj->m_isPed ? obj->m_name : nil, name, sizeof(name));
	if(uiIdComboBegin(label, skin, name, &changed)){
		// Game skins, then the server's AddCharModel skins (20001-30000).
		for(int i = 0; i < 30001; i = i == 399 ? 20001 : i + 1){
			ObjectDef *ped = GetObjectDef(i);
			if(ped && ped->m_isPed){
				uiSkinName(i, ped->m_name, name, sizeof(name));
				uiIdComboItem(i, name, skin, &changed);
			}
		}
		ImGui::EndCombo();
	}
	return changed;
}

// Settings of a pickup, label, actor, class, gang zone or map icon.
static void uiStartSampPlacement(int kind, int model);

// An NPC path by name: the map's paths, or a new name typed in.
// Pawn colours are 0xRRGGBBAA.
static bool
uiPawnColorEdit(const char *label, uint32 *color)
{
	float c[4] = {
		((*color >> 24) & 0xFF) / 255.0f, ((*color >> 16) & 0xFF) / 255.0f,
		((*color >> 8) & 0xFF) / 255.0f, (*color & 0xFF) / 255.0f,
	};
	if(!ImGui::ColorEdit4(label, c, ImGuiColorEditFlags_AlphaBar))
		return false;
	uint32 out = 0;
	for(int i = 0; i < 4; i++)
		out = (out << 8) | (uint32)clamp((int)(c[i] * 255.0f + 0.5f), 0, 255);
	*color = out;
	return true;
}

static bool
uiNameListCombo(const char *label, int *value, const char *const *names, int numNames)
{
	char preview[96];
	if(*value >= 0 && *value < numNames && names[*value][0])
		snprintf(preview, sizeof(preview), "%d  %s", *value, _(names[*value]));
	else
		snprintf(preview, sizeof(preview), "%d", *value);
	bool changed = false;
	if(ImGui::BeginCombo(label, preview, ImGuiComboFlags_HeightLarge)){
		for(int i = 0; i < numNames; i++){
			if(names[i][0] == '\0')
				continue;
			char item[96];
			snprintf(item, sizeof(item), "%d  %s", i, _(names[i]));
			if(ImGui::Selectable(item, i == *value)){
				*value = i;
				changed = true;
			}
		}
		ImGui::EndCombo();
	}
	return changed;
}

// An NPC path by name: the map's paths, or a new name typed in.
static bool
uiNpcPathPicker(const char *label, char *pathName, size_t size, bool allowNone)
{
	std::vector<std::string> names;
	GetNpcPathNames(names);
	bool changed = false;
	if(ImGui::BeginCombo(label, pathName[0] ? pathName : _("None"))){
		if(allowNone && ImGui::Selectable(_("None"), pathName[0] == '\0')){
			pathName[0] = '\0';
			changed = true;
		}
		for(size_t i = 0; i < names.size(); i++){
			std::vector<ObjectInst*> points;
			GetNpcPathPoints(names[i].c_str(), points);
			char item[96];
			snprintf(item, sizeof(item), _("%s  (%d points)"), names[i].c_str(), (int)points.size());
			if(ImGui::Selectable(item, names[i] == pathName)){
				snprintf(pathName, size, "%s", names[i].c_str());
				changed = true;
			}
		}
		ImGui::Separator();
		static char newName[PAWN_OBJECT_NAME_LEN];
		ImGui::TextDisabled(_("New path"));
		ImGui::SetNextItemWidth(-FLT_MIN);
		bool enter = ImGui::InputTextWithHint("##newpath", _("new path name"), newName, sizeof(newName),
			ImGuiInputTextFlags_EnterReturnsTrue);
		ImGui::BeginDisabled(!IsValidPawnObjectName(newName));
		if((ImGui::Button(_("Use"), ImVec2(-FLT_MIN, 0)) || enter) && IsValidPawnObjectName(newName)){
			snprintf(pathName, size, "%s", newName);
			newName[0] = '\0';
			changed = true;
			ImGui::CloseCurrentPopup();
		}
		ImGui::EndDisabled();
		ImGui::EndCombo();
	}
	return changed;
}

static void
uiSelectNpcPath(const char *pathName)
{
	std::vector<ObjectInst*> points;
	GetNpcPathPoints(pathName, points);
	if(points.empty())
		return;
	ClearSelection();
	for(size_t i = 0; i < points.size(); i++)
		points[i]->Select();
}

// CreateDynamicRaceCP / SetPlayerRaceCheckpoint types.
static bool uiIsDirectory(const std::string &path);

static const char *uiRaceCheckpointTypes[] = {
	N_("0  Normal"), N_("1  Finish"), N_("2  Nothing"), N_("3  Air normal"), N_("4  Air finish"),
	N_("5  Air (rotates and stops)"), N_("6  Air (grows, shrinks, disappears)"),
	N_("7  Air (swings down and up)"), N_("8  Air (swings up and down)"),
	N_("9  Automatic (normal, finish at the end)"), N_("10  Automatic air"),
};

static void
uiSelectRace(const char *raceName)
{
	std::vector<ObjectInst*> race;
	GetRaceCheckpoints(raceName, race);
	if(race.empty())
		return;
	ClearSelection();
	for(size_t i = 0; i < race.size(); i++)
		race[i]->Select();
}

// Common PlayerPlaySound IDs, from the open.mp wiki's Sound IDs page. Any
// AudioEvents.txt ID works; these are the ones worth finding by name.
static const UiNamedValue uiSoundIds[] = {
	{ 1002, N_("Weak hit") }, { 1009, N_("Crash") }, { 1020, N_("Constant machinery noise") },
	{ 1021, N_("Machinery") }, { 1022, N_("Motor, stopping") }, { 1027, N_("Weaker hit") },
	{ 1035, N_("Garage door opening") }, { 1039, N_("Parachute opening") }, { 1052, N_("Blip A") },
	{ 1053, N_("Blip B") }, { 1056, N_("Race: green light") }, { 1057, N_("Race: red light (start)") },
	{ 1058, N_("Selection") }, { 1062, N_("Videogame music: Go Go Space Monkey") },
	{ 1068, N_("Videogame music: Duality") }, { 1076, N_("Videogame music: Let's Get Ready to Bumble") },
	{ 1083, N_("Map: place a marker") }, { 1084, N_("Map: remove a marker") }, { 1085, N_("Blip C") },
	{ 1095, N_("Loud hit") }, { 1097, N_("Background music") }, { 1100, N_("Metal fence rattle A") },
	{ 1101, N_("Metal fence rattle B") }, { 1130, N_("Punch A") }, { 1131, N_("Hit wooden object") },
	{ 1132, N_("Camera click") }, { 1133, N_("Vehicle component added (Transfender)") },
	{ 1134, N_("Spray can") }, { 1135, N_("Hit") }, { 1136, N_("Punch B") }, { 1137, N_("High blip") },
	{ 1140, N_("Crash A") }, { 1141, N_("Crash B") }, { 1142, N_("Stadium crowd") }, { 1144, N_("Splash") },
	{ 1145, N_("Throw a satchel") }, { 1147, N_("Car horn") }, { 1148, N_("Crash C") },
	{ 1150, N_("Selection B") }, { 1159, N_("Explosion") }, { 1163, N_("Two-feet stomp") },
	{ 1165, N_("Hangar doors") }, { 1183, N_("Driving school results music") },
	{ 1185, N_("Bike and boat school results music") }, { 1187, N_("Flight school results music") },
	{ 1190, N_("Slap") }, { 3200, N_("Air horn") }, { 3201, N_("Air horn (long)") },
	{ 3400, N_("Air conditioning") }, { 3401, N_("Ringing bell (continuous)") }, { 3600, N_("Calling tone") },
	{ 3800, N_("Videotape (continuous)") }, { 4200, N_("Bandit wheel start") }, { 4201, N_("Falling coins") },
	{ 4202, N_("Casino blip A") }, { 4203, N_("Casino blip B") }, { 4400, N_("Barber's electric razor") },
	{ 5200, N_("Continuous buzz") }, { 5201, N_("Bling") }, { 6000, N_("Blast door sliding") },
	{ 6001, N_("Repeating siren") }, { 6002, N_("Heavy door") }, { 6003, N_("Electricity") },
	{ 6200, N_("Seagulls") }, { 6400, N_("Door buzzer") }, { 6401, N_("Lift bell") },
	{ 135, N_("Ventilation (0.3.7-R2)") }, { 137, N_("Ammu-Nation interior (0.3.7-R2)") },
	{ 138, N_("Area 51 interior (0.3.7-R2)") }, { 140, N_("Disco, rock (0.3.7-R2)") },
	{ 143, N_("Marco's Bistro music (0.3.7-R2)") }, { 144, N_("Diner music (0.3.7-R2)") },
	{ 146, N_("Casino music (0.3.7-R2)") }, { 147, N_("Disco, electro (0.3.7-R2)") },
	{ 148, N_("Plane interior hum (0.3.7-R2)") }, { 151, N_("Fan (0.3.7-R2)") },
	{ 152, N_("Bar (0.3.7-R2)") }, { 157, N_("Disco, hip-hop (0.3.7-R2)") },
	{ 159, N_("Horse race (0.3.7-R2)") }, { 166, N_("Riot (0.3.7-R2)") }, { 167, N_("Rain (0.3.7-R2)") },
	{ 170, N_("Strip club (0.3.7-R2)") }, { 174, N_("Water (0.3.7-R2)") },
	{ 176, N_("SA intro music (0.3.7-R2)") }, { 182, N_("Mission passed theme (0.3.7-R2)") },
};

static const char*
uiSoundIdName(int id)
{
	for(size_t i = 0; i < IM_ARRAYSIZE(uiSoundIds); i++)
		if(uiSoundIds[i].value == id)
			return _(uiSoundIds[i].name);
	for(const WikiSound &w : wikiSounds)
		if(w.id == id)
			return w.text;
	return nil;
}

static bool
uiIsCommonSoundId(int id)
{
	for(size_t i = 0; i < IM_ARRAYSIZE(uiSoundIds); i++)
		if(uiSoundIds[i].value == id)
			return true;
	return false;
}

static bool
uiSoundIdPicker(const char *label, int *value)
{
	bool changed = false;
	const char *name = uiSoundIdName(*value);
	if(uiIdComboBegin(label, value, name ? name : _("other sound"), &changed)){
		for(size_t i = 0; i < IM_ARRAYSIZE(uiSoundIds); i++)
			uiIdComboItem(uiSoundIds[i].value, _(uiSoundIds[i].name), value, &changed);
		// The rest of the open.mp wiki's list, in its own words.
		ImGui::Separator();
		for(const WikiSound &w : wikiSounds)
			if(!uiIsCommonSoundId(w.id))
				uiIdComboItem(w.id, w.text, value, &changed);
		ImGui::EndCombo();
	}
	return changed;
}

// The vehicle list for an NPC: "infernus #50774", and who already sits in a seat.
static void
uiVehicleLabel(const ObjectInst *vehicle, char *out, size_t size)
{
	ObjectDef *obj = GetObjectDef(vehicle->m_objectId);
	const ObjectPawnProperties *properties = GetObjectPawnProperties(vehicle);
	if(properties->name[0])
		snprintf(out, size, "%s (%s)", properties->name, obj ? obj->m_name : _("vehicle"));
	else
		snprintf(out, size, "%s #%d", obj ? obj->m_name : _("vehicle"), vehicle->m_id);
}

static const char *uiNpcSeats[] = { N_("Driver"), N_("Front passenger"), N_("Back left"), N_("Back right") };

// A menu of the map's vehicles; true and *picked when one is chosen.
static bool
uiVehicleMenuItems(const ObjectInst *current, ObjectInst **picked)
{
	bool any = false, chosen = false;
	for(CPtrNode *p = instances.first; p; p = p->next){
		ObjectInst *vehicle = (ObjectInst*)p->item;
		if(!vehicle->m_isVehicle || vehicle->m_isDeleted)
			continue;
		any = true;
		char label[128];
		uiVehicleLabel(vehicle, label, sizeof(label));
		ImGui::PushID(vehicle->m_id);
		if(ImGui::Selectable(label, vehicle == current)){
			*picked = vehicle;
			chosen = true;
		}
		ImGui::PopID();
	}
	if(!any)
		ImGui::TextDisabled(_("No vehicles in the map yet."));
	return chosen;
}

// AttachTrailerToVehicle: the vehicle that tows this one.
static void
uiVehicleTowedBy(ObjectInst *inst)
{
	ObjectPawnProperties edited = *GetObjectPawnProperties(inst);
	ObjectInst *vehicle = GetTowingVehicle(inst);
	char preview[128];
	if(vehicle)
		uiVehicleLabel(vehicle, preview, sizeof(preview));
	else
		snprintf(preview, sizeof(preview), "%s", edited.npcVehicle >= 0 ? _("(deleted vehicle)") : _("None"));
	if(UiBeginCombo(_("Towed by"), preview, ImGuiComboFlags_HeightLarge)){
		ObjectInst *picked = nil;
		if(ImGui::Selectable(_("None"), edited.npcVehicle < 0) && edited.npcVehicle >= 0){
			edited.npcVehicle = -1;
			SetObjectPawnProperties(inst, edited);
		}else if(uiVehicleMenuItems(vehicle, &picked)){
			if(CanTowVehicle(picked, inst)){
				edited.npcVehicle = picked->m_id;
				SetObjectPawnProperties(inst, edited);
			}else
				Toast(TOAST_SELECTION, "%s", _("That vehicle can't tow this one: it is this one, or is towed by it."));
		}
		ImGui::EndCombo();
	}
	ImGui::SetItemTooltip("%s", _("AttachTrailerToVehicle: the game hangs this vehicle from that one's hitch. Lorries tow "
		"trailers and the tow truck tows cars. Place it right behind."));
}

// NPC_PutInVehicle: the vehicle and seat, picked from a list or from the
// selection (select the NPC and a vehicle).
static bool
uiNpcVehicle(ObjectInst *inst, ObjectPawnProperties &edited)
{
	bool changed = false;
	ObjectInst *vehicle = edited.npcVehicle >= 0 ? GetInstanceByID(edited.npcVehicle) : nil;
	if(vehicle && (vehicle->m_isDeleted || !vehicle->m_isVehicle))
		vehicle = nil;
	char preview[128];
	if(vehicle)
		uiVehicleLabel(vehicle, preview, sizeof(preview));
	else
		snprintf(preview, sizeof(preview), "%s", edited.npcVehicle >= 0 ? _("(deleted vehicle)") : _("On foot"));
	if(UiBeginCombo(_("In vehicle"), preview, ImGuiComboFlags_HeightLarge)){
		if(ImGui::Selectable(_("On foot"), edited.npcVehicle < 0)){
			edited.npcVehicle = -1;
			changed = true;
		}
		ObjectInst *picked = nil;
		if(uiVehicleMenuItems(vehicle, &picked)){
			edited.npcVehicle = picked->m_id;
			changed = true;
		}
		ImGui::EndCombo();
	}
	ImGui::SetItemTooltip(_("NPC_PutInVehicle, written once the NPC and the vehicle exist.\n"
		"Select the NPC and a vehicle together to pick it from the world."));
	// The other half of a two-instance selection, when it is a vehicle.
	ObjectInst *other = nil;
	int numSelected = 0;
	for(CPtrNode *p = selection.first; p; p = p->next){
		ObjectInst *selected = (ObjectInst*)p->item;
		if(selected->m_isDeleted)
			continue;
		numSelected++;
		if(selected != inst)
			other = selected;
	}
	if(numSelected == 2 && other && other->m_isVehicle && other != vehicle){
		char label[160], name[128];
		uiVehicleLabel(other, name, sizeof(name));
		snprintf(label, sizeof(label), _("Put in %s"), name);
		if(ImGui::SmallButton(label)){
			edited.npcVehicle = other->m_id;
			changed = true;
		}
	}
	if(edited.npcVehicle >= 0){
		if(UiCombo(_("Seat"), &edited.npcSeat, uiNpcSeats, IM_ARRAYSIZE(uiNpcSeats))) changed = true;
		for(CPtrNode *p = instances.first; p; p = p->next){
			ObjectInst *npc = (ObjectInst*)p->item;
			if(npc != inst && !npc->m_isDeleted && GetNpcVehicle(npc) == vehicle && vehicle &&
			   npc->m_pawnProperties->npcSeat == edited.npcSeat){
				ImGui::TextColored(UiSemanticColor(UI_COLOR_WARNING), _("%s already sits there."),
					npc->m_pawnProperties->npcName);
				break;
			}
		}
		if(vehicle && ImGui::SmallButton(_("Select vehicle"))){
			ClearSelection();
			vehicle->Select();
		}
	}
	return changed;
}

static const char *uiNpcMoveTypes[] = { N_("None"), N_("Walk"), N_("Jog"), N_("Sprint"), N_("Drive"), N_("Auto") };

// ApplyActorAnimation / NPC_ApplyAnimation: a library, then one of its
// animations from a searchable list. Picking one plays it in the viewport.
// What an animation shows, from the open.mp wiki, or nil.
static const char*
uiAnimationText(const char *library, const char *name)
{
	char lib[64], anim[64];
	size_t n;
	for(n = 0; library[n] && n < sizeof(lib)-1; n++) lib[n] = (char)toupper((unsigned char)library[n]);
	lib[n] = '\0';
	for(n = 0; name[n] && n < sizeof(anim)-1; n++) anim[n] = (char)toupper((unsigned char)name[n]);
	anim[n] = '\0';
	const WikiAnimation *first = wikiAnimations, *last = wikiAnimations + IM_ARRAYSIZE(wikiAnimations);
	const WikiAnimation *it = std::lower_bound(first, last, 0, [&](const WikiAnimation &a, int){
		int c = strcmp(a.library, lib);
		return c < 0 || (c == 0 && strcmp(a.name, anim) < 0);
	});
	if(it != last && strcmp(it->library, lib) == 0 && strcmp(it->name, anim) == 0)
		return it->text;
	return nil;
}

static bool
uiAnimationPicker(ObjectInst *inst, ObjectPawnProperties &edited)
{
	bool changed = false;
	ImGui::PushID("animation");
	static int libInstance = -1, shownLib = -1;
	static char filter[PAWN_ANIM_NAME_LEN];
	if(libInstance != inst->m_id){
		libInstance = inst->m_id;
		shownLib = edited.animLib[0] ? AnimFindLibrary(edited.animLib) : -1;
		filter[0] = '\0';
	}
	int numLibs = AnimNumLibraries();
	if(numLibs == 0){
		ImGui::TextDisabled(_("No animation libraries found (anim/ped.ifp, anim/anim.img)."));
		ImGui::PopID();
		return false;
	}
	if(UiBeginCombo(_("Library"), shownLib >= 0 ? AnimLibraryName(shownLib) : _("Pick a library"),
		ImGuiComboFlags_HeightLarge)){
		for(int lib = 0; lib < numLibs; lib++)
			if(ImGui::Selectable(AnimLibraryName(lib), lib == shownLib))
				shownLib = lib;
		ImGui::EndCombo();
	}
	ImGui::InputTextWithHint("##filter", _("search animations"), filter, sizeof(filter));
	if(shownLib >= 0 &&
	   ImGui::BeginListBox("##names", ImVec2(-FLT_MIN, ImGui::GetTextLineHeightWithSpacing() * 8.0f))){
		int count = AnimNumInLibrary(shownLib);
		for(int i = 0; i < count; i++){
			const char *name = AnimName(shownLib, i);
			const char *about = uiAnimationText(AnimLibraryName(shownLib), name);
			if(filter[0] && !ImStristr(name, nil, filter, nil) && !(about && ImStristr(about, nil, filter, nil)))
				continue;
			bool current = rw::strcmp_ci(edited.animName, name) == 0 &&
				rw::strcmp_ci(edited.animLib, AnimLibraryName(shownLib)) == 0;
			char item[192];
			if(about)
				snprintf(item, sizeof(item), "%s  (%.1f s)  %s", name, AnimDuration(shownLib, i), about);
			else
				snprintf(item, sizeof(item), "%s  (%.1f s)", name, AnimDuration(shownLib, i));
			// Shown dim: a skin can't play it, or it twists the skin.
			int problem = AnimPedProblem(AnimLibraryName(shownLib), name);
			if(problem != ANIM_PED_OK)
				ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
			bool picked = ImGui::Selectable(item, current);
			if(problem != ANIM_PED_OK){
				ImGui::PopStyleColor();
				ImGui::SetItemTooltip("%s", problem == ANIM_PED_OBJECT_ONLY ?
					_("Moves only an object's parts: a skin stands still.") : _("Twists the skin out of shape."));
			}
			if(picked && !current){
				if(!edited.animName[0]){
					// First pick: ApplyActorAnimation's usual values.
					edited.animDelta = 4.1f;
					edited.animLoop = true;
					edited.animLockX = edited.animLockY = edited.animFreeze = false;
					edited.animTime = 0;
				}
				snprintf(edited.animLib, sizeof(edited.animLib), "%s", AnimLibraryName(shownLib));
				snprintf(edited.animName, sizeof(edited.animName), "%s", name);
				changed = true;
			}
		}
		ImGui::EndListBox();
	}
	if(edited.animName[0]){
		ImGui::Text(_("Plays %s / %s"), edited.animLib, edited.animName);
		const char *about = uiAnimationText(edited.animLib, edited.animName);
		if(about)
			ImGui::SetItemTooltip("%s", about);
		ImGui::SameLine();
		if(ImGui::SmallButton(_("None"))){
			edited.animLib[0] = edited.animName[0] = '\0';
			changed = true;
		}
		int problem = AnimPedProblem(edited.animLib, edited.animName);
		if(problem != ANIM_PED_OK)
			ImGui::TextColored(UiSemanticColor(UI_COLOR_WARNING), "%s", problem == ANIM_PED_OBJECT_ONLY ?
				_("Moves only an object's parts: a skin stands still.") : _("Twists the skin out of shape."));
		if(UiInputFloat(_("Delta"), &edited.animDelta, 0.1f, 1.0f, "%.2f")) changed = true;
		ImGui::SetItemTooltip(_("Playback speed in game (4.1 is normal). The editor plays at normal speed."));
		// Switch rows: side by side they ran past a narrow panel's edge.
		if(UiCheckbox(_("Loop"), &edited.animLoop)) changed = true;
		if(UiCheckbox(_("Lock X"), &edited.animLockX)) changed = true;
		if(UiCheckbox(_("Lock Y"), &edited.animLockY)) changed = true;
		if(UiCheckbox(_("Freeze"), &edited.animFreeze)) changed = true;
		ImGui::SetItemTooltip(_("Hold the last frame when it ends."));
		if(UiInputInt(_("Time (ms)"), &edited.animTime, 100, 1000)){
			edited.animTime = max(edited.animTime, 0);
			changed = true;
		}
		ImGui::SetItemTooltip(_("How long it plays; 0 plays until stopped."));
	}else
		ImGui::TextDisabled(_("None: the skin stands still."));
	ImGui::PopID();
	return changed;
}

// An action in a panel: a full-width button on its own line, its own
// width when it follows something on the same line.
static bool
uiPanelButton(const char *label)
{
	bool inRow = ImGui::GetCurrentWindow()->DC.IsSameLine;
	return ImGui::Button(label, ImVec2(inRow ? 0.0f : -FLT_MIN, 0.0f));
}

static bool
uiSampElementSettings(ObjectInst *inst, ObjectPawnProperties &edited)
{
	bool changed = false;
	switch(edited.elementKind){
	case SAMP_ELEMENT_PICKUP:
		if(uiNamedValueCombo(_("Model"), &edited.elementModel, uiPickupModels, IM_ARRAYSIZE(uiPickupModels)))
			changed = true;
		if(inst->m_objectId != edited.elementModel)
			ImGui::TextDisabled(_("Model %d is not loaded; the pickup is drawn as model %d."),
				edited.elementModel, inst->m_objectId);
		if(uiNamedValueCombo(_("Type"), &edited.pickupType, uiPickupTypes, IM_ARRAYSIZE(uiPickupTypes)))
			changed = true;
		break;
	case SAMP_ELEMENT_LABEL:
		if(ImGui::InputTextMultiline(_("Text"), edited.labelText, sizeof(edited.labelText),
			ImVec2(0.0f, ImGui::GetTextLineHeight() * 4.0f)))
			changed = true;
		ImGui::SetItemTooltip(_("{RRGGBB} changes the colour from there on, as in game."));
		if(uiPawnColorEdit(_("Colour"), &edited.labelColor)) changed = true;
		if(UiInputFloat(_("Draw distance"), &edited.drawDistance, 1.0f, 10.0f, "%.1f")) changed = true;
		if(UiCheckbox(_("Hide behind walls (test LOS)"), &edited.labelTestLOS)) changed = true;
		break;
	case SAMP_ELEMENT_ACTOR:
		if(uiSkinPicker(_("Skin"), &edited.elementModel)) changed = true;
		if(UiSection(L("Advanced###actor_advanced"))){
			if(UiCheckbox(_("Invulnerable"), &edited.actorInvulnerable)) changed = true;
			if(UiInputFloat(_("Health"), &edited.actorHealth, 1.0f, 10.0f, "%.1f")) changed = true;
		}
		if(UiSection(L("Animation###actor-animation"),
		   edited.animName[0] ? ImGuiTreeNodeFlags_DefaultOpen : 0))
			if(uiAnimationPicker(inst, edited)) changed = true;
		break;
	case SAMP_ELEMENT_CLASS: {
		if(uiSkinPicker(_("Skin"), &edited.elementModel)) changed = true;
		bool hasTeam = edited.classTeam >= 0;
		if(UiCheckbox(_("Team (AddPlayerClassEx)"), &hasTeam)){
			edited.classTeam = hasTeam ? 0 : -1;
			changed = true;
		}
		if(hasTeam){
			// Under its switch (the switch row fills the width), indented to it.
			ImGui::Indent();
			ImGui::SetNextItemWidth(-FLT_MIN);
			if(ImGui::InputInt("##team", &edited.classTeam)){
				edited.classTeam = clamp(edited.classTeam, 0, 255);
				changed = true;
			}
			ImGui::SetItemTooltip("%s", _("Team (AddPlayerClassEx)"));
			ImGui::Unindent();
		}
		for(int w = 0; w < PAWN_CLASS_WEAPONS; w++){
			ImGui::PushID(w);
			char label[32];
			snprintf(label, sizeof(label), _("Weapon %d"), w + 1);
			// The name on the left, the weapon and its ammo filling the row.
			char unusedId[48];
			UiFieldLabel(label, unusedId, sizeof(unusedId));
			float rest = ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x;
			ImGui::SetNextItemWidth(floorf(rest * 0.65f));
			if(uiNameListCombo("##weapon", &edited.classWeapons[w], uiWeaponNames, IM_ARRAYSIZE(uiWeaponNames)))
				changed = true;
			ImGui::SameLine();
			ImGui::SetNextItemWidth(-FLT_MIN);
			ImGui::BeginDisabled(edited.classWeapons[w] == 0);
			if(ImGui::InputInt("##ammo", &edited.classAmmo[w], 0, 0)) changed = true;
			ImGui::EndDisabled();
			ImGui::SetItemTooltip("%s", _("Ammo"));
			ImGui::PopID();
		}
		break;
	}
	case SAMP_ELEMENT_NPC: {
		UiBadge(_("open.mp only"));
		ImGui::SetItemTooltip(_("Saved as NPC_Create and NPC_Spawn. SA-MP 0.3.7 servers have no\n"
			"NPC natives; there NPCs are separate npcmodes scripts."));
		// The name buffer is per NPC so an invalid name can be typed out.
		static int npcNameInstance = -1;
		static bool npcNameEditing;
		static char npcNameBuffer[PAWN_NPC_NAME_LEN];
		if(npcNameInstance != inst->m_id || (!npcNameEditing && strcmp(npcNameBuffer, edited.npcName) != 0)){
			strncpy(npcNameBuffer, edited.npcName, sizeof(npcNameBuffer));
			npcNameInstance = inst->m_id;
		}
		UiInputText(_("Name"), npcNameBuffer, sizeof(npcNameBuffer));
		npcNameEditing = ImGui::IsItemActive();
		ImGui::SetItemTooltip(_("Its player name, shown over its head and in the player list."));
		ObjectInst *nameOwner = IsValidNpcName(npcNameBuffer) ? FindNpcByName(npcNameBuffer, inst) : nil;
		if(!IsValidNpcName(npcNameBuffer))
			ImGui::TextColored(UiSemanticColor(UI_COLOR_ERROR),
				_("3-24 characters: letters, digits and [ ] ( ) $ @ . _ ="));
		else if(nameOwner)
			ImGui::TextColored(UiSemanticColor(UI_COLOR_ERROR), _("Another NPC is already called that."));
		else if(strcmp(npcNameBuffer, edited.npcName) != 0){
			strncpy(edited.npcName, npcNameBuffer, sizeof(edited.npcName));
			changed = true;
		}
		if(uiSkinPicker(_("Skin"), &edited.elementModel)) changed = true;
		{
			char unusedId[48];
			UiFieldLabel(_("Weapon"), unusedId, sizeof(unusedId));
			float rest = ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x;
			ImGui::SetNextItemWidth(floorf(rest * 0.65f));
			if(uiNameListCombo("##npcweapon", &edited.npcWeapon, uiWeaponNames, IM_ARRAYSIZE(uiWeaponNames)))
				changed = true;
			ImGui::SameLine();
			ImGui::SetNextItemWidth(-FLT_MIN);
			ImGui::BeginDisabled(edited.npcWeapon == 0);
			if(ImGui::InputInt("##npcammo", &edited.npcAmmo, 0, 0)) changed = true;
			ImGui::EndDisabled();
			ImGui::SetItemTooltip("%s", _("Ammo"));
		}
		if(UiInputFloat(_("Health"), &edited.actorHealth, 1.0f, 10.0f, "%.1f")) changed = true;
		if(UiInputFloat(_("Armour"), &edited.npcArmour, 1.0f, 10.0f, "%.1f")) changed = true;
		if(UiCheckbox(_("Invulnerable"), &edited.actorInvulnerable)) changed = true;
		if(UiSection(L("Animation###npc-animation"),
		   edited.animName[0] ? ImGuiTreeNodeFlags_DefaultOpen : 0))
			if(uiAnimationPicker(inst, edited)) changed = true;
		if(UiSection(L("Vehicle###npc-vehicle"),
		   edited.npcVehicle >= 0 ? ImGuiTreeNodeFlags_DefaultOpen : 0))
			if(uiNpcVehicle(inst, edited)) changed = true;

		// One thing at a time: open.mp stops a path when a node or a
		// recording starts, so the choice is explicit.
		enum { NPC_STANDS, NPC_FOLLOWS_PATH, NPC_PLAYS_NODE, NPC_PLAYS_RECORDING };
		static const char *npcModes[] = { N_("Stand still"), N_("Follow a path"), N_("Walk the nodes"),
			N_("Play a recording") };
		int mode = edited.npcRecording[0] ? NPC_PLAYS_RECORDING : edited.npcPlaysNode ? NPC_PLAYS_NODE :
			edited.pathName[0] ? NPC_FOLLOWS_PATH : NPC_STANDS;
		bool showMovement = UiSection(L("Movement###npc-movement"),
			mode != NPC_STANDS ? ImGuiTreeNodeFlags_DefaultOpen : 0);
		if(showMovement){
			static int pendingModeInstance = -1, pendingMode;
			if(pendingModeInstance == inst->m_id && mode == NPC_STANDS)
				mode = pendingMode;	// chosen, but nothing picked for it yet
			else
				pendingModeInstance = -1;
			if(UiCombo(_("Does"), &mode, npcModes, IM_ARRAYSIZE(npcModes))){
				if(mode != NPC_FOLLOWS_PATH)
					edited.pathName[0] = '\0';
				if(mode != NPC_PLAYS_RECORDING){
					edited.npcRecording[0] = '\0';
					edited.npcRecordingAtNpc = false;
				}
				edited.npcPlaysNode = mode == NPC_PLAYS_NODE;
				pendingModeInstance = inst->m_id;
				pendingMode = mode;
				changed = true;
			}
			if(mode == NPC_FOLLOWS_PATH || mode == NPC_PLAYS_NODE){
				if(UiCombo(_("Move"), &edited.npcMoveType, uiNpcMoveTypes, IM_ARRAYSIZE(uiNpcMoveTypes)))
					changed = true;
				ImGui::SetItemTooltip(_("Drive needs the NPC in a vehicle."));
				bool autoSpeed = edited.npcMoveSpeed < 0.0f;
				if(UiCheckbox(_("Speed for the move type"), &autoSpeed)){
					edited.npcMoveSpeed = autoSpeed ? -1.0f : 0.56444f;
					changed = true;
				}
				if(!autoSpeed){
					ImGui::SameLine();
					ImGui::SetNextItemWidth(ImGui::GetFontSize() * 6.0f);
					if(ImGui::InputFloat("##speed", &edited.npcMoveSpeed, 0.05f, 0.1f, "%.3f")){
						edited.npcMoveSpeed = max(edited.npcMoveSpeed, 0.0f);
						changed = true;
					}
				}
			}
			if(mode == NPC_FOLLOWS_PATH || mode == NPC_PLAYS_NODE){
				bool previewing = NpcPreviewIsActive(inst);
				if(uiPanelButton(previewing ? TI(ICON_FA_STOP, "Stop preview") : TI(ICON_FA_PLAY, "Preview movement"))){
					if(previewing)
						NpcPreviewStop(inst);
					else if(!NpcPreviewStart(inst))
						ToastFor(TOAST_SELECTION, 3.0f, _("Nothing to walk yet: pick a path with points, or a node."));
				}
				ImGui::SetItemTooltip(_("Walks the NPC in the viewport the way open.mp moves it.\n"
					"It goes back to its place when the preview stops."));
			}
			if(mode == NPC_FOLLOWS_PATH){
				if(uiNpcPathPicker(_("Path"), edited.pathName, sizeof(edited.pathName), false)) changed = true;
				ImGui::SetItemTooltip(_("NPC_MoveByPath: once spawned, the NPC moves along this path once."));
				std::vector<ObjectInst*> points;
				GetNpcPathPoints(edited.pathName, points);
				if(!edited.pathName[0])
					ImGui::TextDisabled(_("Pick a path, or type a new name and place its points."));
				else if(points.empty())
					ImGui::TextColored(UiSemanticColor(UI_COLOR_WARNING),
						_("No points yet. Choose Paths in the browser to add them."));
				if(UiCheckbox(_("Last point first (reversed)"), &edited.npcPathReversed)) changed = true;
				static const char *repeatModes[] = { N_("Once"), N_("Loop"), N_("Back and forth") };
				if(UiCombo(_("Repeat"), &edited.npcPathRepeat, repeatModes, IM_ARRAYSIZE(repeatModes))) changed = true;
				ImGui::SetItemTooltip(_("open.mp's NPC_MoveByPath walks the path once. Loop and Back and forth save\n"
					"a <map>_OnNPCFinishMovePath(npcid, pathid) helper: call it from your\n"
					"OnNPCFinishMovePath and the NPC starts the path again (reversed each time\n"
					"for back and forth)."));
				if(!points.empty() && uiPanelButton(_("Select the path's points")))
					uiSelectNpcPath(edited.pathName);
			}else if(mode == NPC_PLAYS_NODE){
				if(UiInputInt(_("Node file"), &edited.npcNode)){
					edited.npcNode = clamp(edited.npcNode, 0, 63);
					changed = true;
				}
				ImGui::SetItemTooltip(_("NODES%d.DAT in the server's scriptfiles/NPCs/nodes."), edited.npcNode);
				if(UiInputInt(_("Start point"), &edited.npcNodePoint)){
					edited.npcNodePoint = clamp(edited.npcNodePoint, 0, 65535);
					changed = true;
				}
				ImGui::SetItemTooltip(_("NPC_SetNodePoint. The NPC is moved onto this point and walks on from it."));
				int area, point;
				bool vehicle;
				rw::V3d nodePos;
				bool haveNode = SAPaths::selectedNode &&
					SAPaths::GetNodeInfo(SAPaths::selectedNode, &area, &point, &vehicle, &nodePos);
				ImGui::BeginDisabled(!haveNode);
				if(uiPanelButton(_("Use the selected node"))){
					edited.npcNode = area;
					edited.npcNodePoint = point;
					changed = true;
				}
				ImGui::EndDisabled();
				if(haveNode)
					ImGui::SetItemTooltip(_("NODES%d.DAT point %d"), area, point);
				else
					ImGui::SetItemTooltip(_("Select a node in the Nodes window (Game > Nodes) first."));
				if(UiInputFloat(_("Radius"), &edited.npcNodeRadius, 0.1f, 1.0f, "%.2f m")) changed = true;
				ImGui::SetItemTooltip(_("Random sideways offset from the node line, so NPCs do not walk in single file."));
				if(UiCheckbox(_("Face the way it walks"), &edited.npcNodeSetAngle)) changed = true;
			}else if(mode == NPC_PLAYS_RECORDING){
				// A driver recording moves the NPC's vehicle; the NPC rides along.
				ObjectInst *vehicle = edited.npcVehicle >= 0 ? GetInstanceByID(edited.npcVehicle) : nil;
				if(vehicle && (vehicle->m_isDeleted || !vehicle->m_isVehicle))
					vehicle = nil;
				bool driving = vehicle && edited.npcSeat == 0;
				if(uiRecPlayer(driving ? vehicle : inst, edited.npcRecording, sizeof(edited.npcRecording))) changed = true;
				int recType = RecTypeOfName(edited.npcRecording);
				if(recType == REC_DRIVER && !driving){
					if(uiPanelButton(_("Use a vehicle...")))
						ImGui::OpenPopup("##recvehicle");
					ImGui::SetItemTooltip(_("Puts the NPC in a vehicle as its driver."));
					if(ImGui::BeginPopup("##recvehicle")){
						ObjectInst *picked = nil;
						if(uiVehicleMenuItems(vehicle, &picked)){
							edited.npcVehicle = picked->m_id;
							edited.npcSeat = 0;
							changed = true;
						}
						ImGui::EndPopup();
					}
				}else if(recType == REC_ONFOOT && vehicle){
					ImGui::TextColored(UiSemanticColor(UI_COLOR_WARNING), _("An on-foot recording: the NPC has to be on foot."));
					if(uiPanelButton(_("Get out"))){
						edited.npcVehicle = -1;
						changed = true;
					}
				}
				if(edited.npcRecording[0]){
					if(UiCheckbox(_("Start the route at the NPC"), &edited.npcRecordingAtNpc)) changed = true;
					ImGui::SetItemTooltip(_("Off plays it where it was recorded. On moves the whole route so it\n"
						"starts where the NPC stands (NPC_StartPlayback's start position)."));
				}
			}
		}
		break;
	}
	case SAMP_ELEMENT_PATHPOINT: {
		UiBadge(_("open.mp only"));
		ImGui::SetItemTooltip(_("Saved as NPC_CreatePath and NPC_AddPointToPath."));
		if(uiNpcPathPicker(_("Path"), edited.pathName, sizeof(edited.pathName), false)) changed = true;
		ImGui::SetItemTooltip(_("The path's Pawn variable. NPCs follow it by this name."));
		std::vector<ObjectInst*> points;
		GetNpcPathPoints(edited.pathName, points);
		int position = 0;
		for(size_t i = 0; i < points.size(); i++)
			if(points[i] == inst)
				position = (int)i + 1;
		if(UiInputInt(_("Order"), &edited.pathOrder)){
			edited.pathOrder = max(edited.pathOrder, 0);
			changed = true;
		}
		ImGui::SetItemTooltip(_("Point %d of %d. Points are walked from the lowest order up."),
			position, (int)points.size());
		if(UiInputFloat(_("Stop range"), &edited.pathStopRange, 0.1f, 1.0f, "%.2f m")) changed = true;
		ImGui::SetItemTooltip(_("How close the NPC has to get before it heads for the next point."));
		float pathButton = floorf((ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) * 0.5f);
		if(ImGui::Button(_("Select whole path"), ImVec2(pathButton, 0)))
			uiSelectNpcPath(edited.pathName);
		ImGui::SameLine();
		if(ImGui::Button(TI(ICON_FA_PLUS, "Add points"), ImVec2(pathButton, 0))){
			SetSpawnPathName(edited.pathName);
			uiStartSampPlacement(SAMP_ELEMENT_PATHPOINT, GetSampElementProxyModel(SAMP_ELEMENT_PATHPOINT));
		}
		ImGui::SetItemTooltip(_("Click in the world to add points to the end of this path.\n"
			"Shift+click keeps placing."));
		break;
	}
	case SAMP_ELEMENT_CHECKPOINT: {
		UiBadge(_("streamer only"));
		ImGui::SetItemTooltip(_("Saved as CreateDynamicCP / CreateDynamicRaceCP."));
		if(gPawnSaveFormat != PAWN_CODE_STREAMER){
			ImGui::TextColored(UiSemanticColor(UI_COLOR_WARNING), _("Not saved: this map is native code."));
			ImGui::SetItemTooltip(_("Native code has no map checkpoints: a player has one checkpoint at a\n"
				"time there (SetPlayerCheckpoint / SetPlayerRaceCheckpoint). Save the map\n"
				"as streamer code to keep them."));
		}
		static const char *cpKinds[] = { N_("Checkpoint"), N_("Race checkpoint") };
		if(UiCombo(_("Kind"), &edited.cpKind, cpKinds, IM_ARRAYSIZE(cpKinds))){
			if(edited.cpKind == SAMP_CHECKPOINT_RACE && edited.cpRace[0] == '\0'){
				snprintf(edited.cpRace, sizeof(edited.cpRace), "%s",
					GetSpawnRaceName()[0] ? GetSpawnRaceName() : "race");
				std::vector<ObjectInst*> race;
				GetRaceCheckpoints(edited.cpRace, race);
				edited.cpOrder = race.empty() ? 0 : GetObjectPawnProperties(race.back())->cpOrder + 1;
			}
			changed = true;
		}
		if(UiInputFloat(_("Size"), &edited.cpSize, 0.5f, 2.0f, "%.1f")){
			edited.cpSize = max(edited.cpSize, 0.0f);
			changed = true;
		}
		ImGui::SetItemTooltip(_("The checkpoint's size; players enter it within about this distance."));
		if(edited.cpKind == SAMP_CHECKPOINT_RACE){
			if(UiCombo(_("Type"), &edited.cpRaceType, uiRaceCheckpointTypes, IM_ARRAYSIZE(uiRaceCheckpointTypes)))
				changed = true;
			ImGui::SetItemTooltip(_("Normal shows an arrow to the next checkpoint; Finish a flag.\n"
				"The Air types are rings for planes. Automatic is Normal until the race's end, then Finish."));
			char race[PAWN_OBJECT_NAME_LEN];
			snprintf(race, sizeof(race), "%s", edited.cpRace);
			if(UiInputText(_("Race"), race, sizeof(race)) && IsValidPawnObjectName(race)){
				// Joining another race puts it on that race's end.
				std::vector<ObjectInst*> joined;
				GetRaceCheckpoints(race, joined);
				int end = 0;
				bool batch = false;	// others come along, each as far after its place
				for(size_t i = 0; i < joined.size(); i++)
					if(joined[i] != inst)
						end = max(end, GetObjectPawnProperties(joined[i])->cpOrder + 1);
				for(CPtrNode *p = selection.first; p && gBatchEditSelection; p = p->next)
					batch |= p->item != inst && uiSameElementKind(inst, (ObjectInst*)p->item);
				edited.cpOrder = batch ? edited.cpOrder + end : end;
				snprintf(edited.cpRace, sizeof(edited.cpRace), "%s", race);
				changed = true;
			}
			ImGui::SetItemTooltip(_("Checkpoints of one race point at each other in order."));
			std::vector<ObjectInst*> points;
			GetRaceCheckpoints(edited.cpRace, points);
			int position = 0;
			for(size_t i = 0; i < points.size(); i++)
				if(points[i] == inst)
					position = (int)i + 1;
			if(UiInputInt(_("Order"), &edited.cpOrder)){
				edited.cpOrder = max(edited.cpOrder, 0);
				changed = true;
			}
			ImGui::SetItemTooltip(_("Checkpoint %d of %d. Each points at the next one up; the last at none."),
				position, (int)points.size());
			if(position == (int)points.size() && edited.cpRaceType != 1 && edited.cpRaceType != 4 &&
			   edited.cpRaceType < SAMP_RACE_CP_AUTO_GROUND && edited.cpRaceMode != SAMP_RACE_CIRCUIT)
				ImGui::TextDisabled(_("The last checkpoint: Finish (or Air finish) shows a flag."));

			// The whole race's settings, on every one of its checkpoints.
			bool raceChanged = false;
			static const char *raceModes[] = { N_("Point to point"), N_("Circuit") };
			if(UiCombo(_("Route"), &edited.cpRaceMode, raceModes, IM_ARRAYSIZE(raceModes))){
				if(edited.cpRaceMode == SAMP_RACE_CIRCUIT && edited.cpRaceLaps < 1)
					edited.cpRaceLaps = 3;
				raceChanged = true;
			}
			ImGui::SetItemTooltip(_("Circuit: the last checkpoint leads back to the first, lap after lap."));
			if(edited.cpRaceMode == SAMP_RACE_CIRCUIT && UiInputInt(_("Laps"), &edited.cpRaceLaps)){
				edited.cpRaceLaps = clamp(edited.cpRaceLaps, 1, (int)SAMP_RACE_MAX_LAPS);
				raceChanged = true;
			}
			if(UiCheckbox(_("Playable race"), &edited.cpRacePlayable))
				raceChanged = true;
			ImGui::SetItemTooltip(_("Saved for haumea_races.inc: each player races on their own with\n"
				"StartMapRace, seeing one checkpoint at a time, with laps and times.\n"
				"Works without the streamer. Off: every checkpoint is a fixed marker."));
			if(raceChanged){
				SetRaceSettings(edited.cpRace, edited.cpRaceMode, edited.cpRaceLaps, edited.cpRacePlayable);
				changed = true;
			}
			if(edited.cpRacePlayable){
				std::string include = WorkspacePath("qawno/include");
				if(include.empty() || !uiIsDirectory(include))
					include = WorkspacePath("pawno/include");
				ImGui::BeginDisabled(include.empty() || !uiIsDirectory(include));
				if(uiPanelButton(_("Save haumea_races.inc to the workspace"))){
					std::string path = include + "/haumea_races.inc";
					if(WriteHaumeaRacesInclude(path.c_str()))
						Toast(TOAST_SAVE, _("Saved %s"), path.c_str());
					else
						Toast(TOAST_SAVE, _("Could not write %s"), path.c_str());
				}
				ImGui::EndDisabled();
				ImGui::SetItemTooltip(_("Into the workspace's qawno/include (or pawno/include), where pawncc finds it."));
			}

			// Driving it in the editor.
			bool previewing = RacePreviewActive() && strcmp(RacePreviewRace(), edited.cpRace) == 0;
			auto frameTarget = [&](){
				std::vector<ObjectInst*> race;
				GetRaceCheckpoints(RacePreviewRace(), race);
				int target = RacePreviewTarget();
				if(target < 0 || target >= (int)race.size())
					return;
				rw::V3d d = sub(race[target]->m_translation, TheCamera.m_target);
				TheCamera.m_target = add(TheCamera.m_target, d);
				TheCamera.m_position = add(TheCamera.m_position, d);
			};
			if(!previewing){
				if(uiPanelButton(TI(ICON_FA_PLAY, "Preview race")) && StartRacePreview(edited.cpRace))
					frameTarget();
				ImGui::SetItemTooltip(_("Shows the race as a player drives it: one checkpoint at a time."));
			}else{
				if(RacePreviewLaps() > 1)
					ImGui::Text(_("Lap %d of %d, checkpoint %d of %d"), RacePreviewLap(), RacePreviewLaps(),
						RacePreviewTarget() + 1, RacePreviewCount());
				else
					ImGui::Text(_("Checkpoint %d of %d"), RacePreviewTarget() + 1, RacePreviewCount());
				if(uiPanelButton(_("Next checkpoint"))){
					AdvanceRacePreview();
					if(RacePreviewActive())
						frameTarget();
					else
						Toast(TOAST_SELECTION, _("Race finished"));
				}
				ImGui::SameLine();
				if(uiPanelButton(TI(ICON_FA_STOP, "Stop preview")))
					StopRacePreview();
			}
			if(uiPanelButton(_("Select whole race")))
				uiSelectRace(edited.cpRace);
			ImGui::SameLine();
			if(uiPanelButton(TI(ICON_FA_PLUS, "Add checkpoints"))){
				SetSpawnRaceName(edited.cpRace);
				uiStartSampPlacement(SAMP_ELEMENT_CHECKPOINT, GetSampElementProxyModel(SAMP_ELEMENT_CHECKPOINT));
			}
			ImGui::SetItemTooltip(_("Click in the world to add checkpoints to the end of this race.\n"
				"Shift+click keeps placing."));
		}
		break;
	}
	case SAMP_ELEMENT_AREA: {
		UiBadge(_("streamer only"));
		ImGui::SetItemTooltip(_("Saved as CreateDynamicCircle .. CreateDynamicPolygon. Streamer items\n"
			"limited to it are shown only to players inside it."));
		if(gPawnSaveFormat != PAWN_CODE_STREAMER){
			ImGui::TextColored(UiSemanticColor(UI_COLOR_WARNING), _("Not saved: this map is native code."));
			ImGui::SetItemTooltip(_("Native code has no dynamic areas. Save the map as streamer code to keep\n"
				"them, and the items limited to them."));
		}
		static const char *shapes[] = { N_("Circle"), N_("Cylinder"), N_("Sphere"), N_("Rectangle"), N_("Cuboid"), N_("Cube"), N_("Polygon") };
		if(UiCombo(_("Shape"), &edited.areaShape, shapes, IM_ARRAYSIZE(shapes))){
			if(edited.areaShape == SAMP_AREA_POLYGON && edited.areaPointCount == 0){
				// A square to start from, the size of the box or circle it was.
				float h = edited.areaSize.x > 0.0f ? edited.areaSize.x * 0.5f : max(edited.areaRadius, 5.0f);
				float square[4][2] = { { -h, -h }, { h, -h }, { h, h }, { -h, h } };
				memcpy(edited.areaPoints, square, sizeof(square));
				edited.areaPointCount = 4;
			}
			changed = true;
		}
		ImGui::SetItemTooltip(_("Circle and rectangle cover every height. The others go up from where the\n"
			"area stands (a sphere is around it)."));
		switch(edited.areaShape){
		case SAMP_AREA_CIRCLE: case SAMP_AREA_CYLINDER: case SAMP_AREA_SPHERE:
			if(UiDragFloat(_("Radius"), &edited.areaRadius, 0.25f, 0.5f, 20000.0f, "%.1f m")) changed = true;
			break;
		case SAMP_AREA_RECTANGLE:
			if(UiDragFloat2(_("Size (X, Y)"), &edited.areaSize.x, 0.25f, 0.5f, 40000.0f, "%.1f m")) changed = true;
			break;
		case SAMP_AREA_CUBOID: case SAMP_AREA_CUBE:
			if(UiDragFloat3(_("Size (X, Y, Z)"), &edited.areaSize.x, 0.25f, 0.5f, 40000.0f, "%.1f m")) changed = true;
			break;
		}
		if(edited.areaShape == SAMP_AREA_CYLINDER || edited.areaShape == SAMP_AREA_POLYGON){
			if(UiDragFloat(_("Height"), &edited.areaHeight, 0.25f, 0.0f, 20000.0f, "%.1f m")) changed = true;
			if(edited.areaShape == SAMP_AREA_POLYGON)
				ImGui::SetItemTooltip(_("Up from where the area stands. 0 covers every height."));
		}
		if(edited.areaShape == SAMP_AREA_POLYGON){
			char corners[48];
			snprintf(corners, sizeof(corners), _("%d corner(s)"), edited.areaPointCount);
			ImGui::TextDisabled("%s", corners);
			bool picking = IsAreaPointPicking(inst);
			float cornerButton = floorf((ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) * 0.5f);
			if(ImGui::Button(picking ? _("Stop adding") : TI(ICON_FA_PLUS, "Add corners"), ImVec2(cornerButton, 0))){
				if(picking)
					StopAreaPointPicking();
				else
					StartAreaPointPicking(inst);
			}
			ImGui::SetItemTooltip(_("Click in the world to add a corner; Shift+click keeps adding.\n"
				"Esc or a right click stops. Drag a corner's handle to move it."));
			ImGui::SameLine();
			if(ImGui::Button(_("Remove last"), ImVec2(cornerButton, 0)) && edited.areaPointCount > 0){
				edited.areaPointCount--;
				changed = true;
			}
			if(edited.areaPointCount < 3)
				ImGui::TextColored(UiSemanticColor(UI_COLOR_WARNING), _("A polygon needs at least 3 corners."));
		}
		int items = CountItemsInArea(edited.name);
		ImGui::TextDisabled(_("%d item(s) shown only inside it"), items);
		ImGui::SetItemTooltip(_("Pick this area in an object's World & streaming, under \"Only inside area\".\n"
			"Items name the area by its variable (Name above)."));
		if(items > 0){
			ImGui::SameLine();
			if(uiPanelButton(_("Select them"))){
				std::string name = edited.name;
				ClearSelection();
				for(CPtrNode *p = instances.first; p; p = p->next){
					ObjectInst *item = (ObjectInst*)p->item;
					if(!item->m_isDeleted && name == GetObjectPawnProperties(item)->areaName)
						item->Select();
				}
			}
		}
		break;
	}
	case SAMP_ELEMENT_SOUND: {
		static const char *soundKinds[] = { N_("Audio stream"), N_("Game sound") };
		if(UiCombo(_("Kind"), &edited.soundKind, soundKinds, IM_ARRAYSIZE(soundKinds))) changed = true;
		ImGui::SetItemTooltip(_("Audio stream: a URL every player hears near here, in every world.\n"
			"Game sound: a GTA sound played when a player walks in. It needs _SoundTick on a\n"
			"timer, or _SoundArea with the streamer; the saved file's header says how."));
		if(edited.soundKind == SAMP_SOUND_STREAM){
			if(UiInputTextWithHint(_("URL"), _("http://... .mp3, .ogg or .pls"), edited.soundUrl,
				sizeof(edited.soundUrl))) changed = true;
			ImGui::SetItemTooltip(_("PlayAudioStreamForPlayer. Started for each player in _ShowForPlayer."));
			if(!edited.soundUrl[0])
				ImGui::TextColored(UiSemanticColor(UI_COLOR_WARNING), _("No URL yet."));
			if(UiCheckbox(_("Use position"), &edited.soundUsePos)) changed = true;
			ImGui::SetItemTooltip(_("On: it gets louder as the player walks up to it and fades out at\n"
				"the distance. Off: the player hears it everywhere at full volume."));
			ImGui::BeginDisabled(!edited.soundUsePos);
			if(UiInputFloat(_("Distance"), &edited.soundRadius, 1.0f, 10.0f, "%.1f m")) changed = true;
			ImGui::EndDisabled();
			int streams = 0;
			for(CPtrNode *p = instances.first; p; p = p->next){
				ObjectInst *other = (ObjectInst*)p->item;
				if(!other->m_isDeleted && GetSampElementKind(other) == SAMP_ELEMENT_SOUND &&
				   GetObjectPawnProperties(other)->soundKind == SAMP_SOUND_STREAM)
					streams++;
			}
			if(streams > 1)
				ImGui::TextColored(UiSemanticColor(UI_COLOR_WARNING),
					_("%d audio streams: a player hears one at a time, the last one started."), streams);
		}else{
			if(uiSoundIdPicker(_("Sound"), &edited.soundId)) changed = true;
			ImGui::SetItemTooltip(_("PlayerPlaySound. Any ID from the game's data/AudioEvents.txt works."));
			if(UiInputFloat(_("Radius"), &edited.soundRadius, 1.0f, 10.0f, "%.1f m")) changed = true;
			ImGui::SetItemTooltip(_("It plays when a player walks within this distance."));
			if(UiCheckbox(_("Stop when the player leaves"), &edited.soundStopOnLeave)) changed = true;
			ImGui::SetItemTooltip(_("Plays sound 0, which stops the sound playing. Use it for music and loops."));
		}
		break;
	}
	case SAMP_ELEMENT_GANGZONE:
		if(ImGui::Button(TI(ICON_FA_GLOBE, "Edit on the Full Map"), ImVec2(-FLT_MIN, 0)))
			RadarOpenMap(0, true, inst->m_translation.x, inst->m_translation.y);
		ImGui::SetItemTooltip("%s", _("Move it and drag its corners on the game's map. Draw zone there makes new ones."));
		if(UiDragFloat2(_("Size (X, Y)"), &edited.zoneSizeX, 0.5f, 1.0f, 12000.0f, "%.1f")) changed = true;
		if(uiPawnColorEdit(_("Colour"), &edited.zoneColor)) changed = true;
		{
			static const char *zoneModes[] = { N_("Global"), N_("Per player"), N_("Streamed per player") };
			if(UiCombo(_("Shown as"), &edited.zoneMode, zoneModes, IM_ARRAYSIZE(zoneModes))) changed = true;
			ImGui::SetItemTooltip(_("Global: GangZoneCreate, 1024 on the whole server.\n"
				"Per player: CreatePlayerGangZone for every player, 1024 each.\n"
				"Streamed: per-player zones made around each player as they move (streamer areas)."));
			if(edited.zoneMode != SAMP_ZONE_GLOBAL){
				UiBadge(_("open.mp only"), _("CreatePlayerGangZone is an open.mp native; SA-MP 0.3.7 has no per-player zones."));
				if(edited.zoneMode == SAMP_ZONE_STREAMED){
					ImGui::SameLine();
					UiBadge(_("streamer"), _("The map includes the streamer for its areas."));
				}
			}else{
				bool flashes = edited.zoneFlashColor != 0;
				if(UiCheckbox(_("Flashes"), &flashes)){
					edited.zoneFlashColor = flashes ? 0xFFFFFFAA : 0;
					changed = true;
				}
				ImGui::SetItemTooltip("%s", _("GangZoneFlashForPlayer: it blinks between its colour and this one."));
				if(flashes && uiPawnColorEdit(_("Flash colour"), &edited.zoneFlashColor)){
					if(edited.zoneFlashColor == 0)
						edited.zoneFlashColor = 0xFFFFFF00;	// 0 would be "doesn't flash"
					changed = true;
				}
			}
		}
		break;
	case SAMP_ELEMENT_EXPLOSION: {
		ImGui::TextWrapped("%s", _("It goes off when your gamemode calls <map>_Explode()."));
		// The game's eExplosionType, in its order.
		static const char *types[] = { N_("Grenade"), N_("Molotov"), N_("Rocket"), N_("Weak rocket"), N_("Car"),
			N_("Car, quick"), N_("Boat"), N_("Aircraft"), N_("Land mine"), N_("Object"), N_("Tank shell"), N_("Small"),
			N_("RC vehicle") };
		int type = edited.explosionType;
		char number[16];
		snprintf(number, sizeof(number), "%d", type);
		if(UiBeginCombo(_("Type"), type < IM_ARRAYSIZE(types) ? _(types[type]) : number)){
			for(int i = 0; i < 14; i++){
				char row[96];
				if(i < IM_ARRAYSIZE(types)) snprintf(row, sizeof(row), "%d  %s", i, _(types[i]));
				else snprintf(row, sizeof(row), "%d", i);
				if(ImGui::Selectable(row, i == type) && i != type){
					edited.explosionType = i;
					changed = true;
				}
			}
			ImGui::EndCombo();
		}
		if(UiInputFloat(_("Radius"), &edited.explosionRadius, 1.0f, 10.0f, "%.1f m")) changed = true;
		break;
	}
	case SAMP_ELEMENT_MAPICON:
		if(ImGui::Button(TI(ICON_FA_GLOBE, "Edit on the Full Map"), ImVec2(-FLT_MIN, 0)))
			RadarOpenMap(0, true, inst->m_translation.x, inst->m_translation.y);
		ImGui::SetItemTooltip("%s", _("See and drag the map icons on the game's map. Map icon there adds new ones."));
		if(uiNameListCombo(_("Icon"), &edited.mapIconType, uiMapIconNames, IM_ARRAYSIZE(uiMapIconNames)))
			changed = true;
		if(uiPawnColorEdit(_("Colour"), &edited.mapIconColor)) changed = true;
		ImGui::SetItemTooltip(_("Only used by icons 0 and 1 (the coloured markers)."));
		if(UiCombo(_("Style"), &edited.mapIconStyle, uiMapIconStyles, IM_ARRAYSIZE(uiMapIconStyles)))
			changed = true;
		break;
	}
	return changed;
}

// Batch editing: a field changed on the primary selection is copied to the
// other selected instances that have it, leaving their other fields alone.

struct UiBatchField { size_t offset, size; bool elementOnly; };
// The fields a vehicle has too: its group and note.
static bool
uiVehicleHasField(size_t offset)
{
	return offset == offsetof(ObjectPawnProperties, group) || offset == offsetof(ObjectPawnProperties, comment);
}

#define UI_BATCH_FIELD(field, elementOnly) \
	{ offsetof(ObjectPawnProperties, field), sizeof(((ObjectPawnProperties*)0)->field), elementOnly }
static const UiBatchField uiBatchFields[] = {
	UI_BATCH_FIELD(group, false), UI_BATCH_FIELD(comment, false),
	UI_BATCH_FIELD(drawDistance, false), UI_BATCH_FIELD(streamDistance, false),
	UI_BATCH_FIELD(virtualWorld, false),
	UI_BATCH_FIELD(moveEnabled, false), UI_BATCH_FIELD(moveOffset, false), UI_BATCH_FIELD(moveRotation, false),
	UI_BATCH_FIELD(moveRotates, false), UI_BATCH_FIELD(moveSpeed, false), UI_BATCH_FIELD(moveTrigger, false),
	UI_BATCH_FIELD(gateKey, false), UI_BATCH_FIELD(gateRange, false), UI_BATCH_FIELD(gateCloseDelay, false),
	UI_BATCH_FIELD(gateSilent, false),
	UI_BATCH_FIELD(pickupType, true), UI_BATCH_FIELD(labelText, true),
	UI_BATCH_FIELD(labelColor, true), UI_BATCH_FIELD(labelTestLOS, true),
	UI_BATCH_FIELD(elementModel, true), UI_BATCH_FIELD(actorInvulnerable, true),
	UI_BATCH_FIELD(actorHealth, true), UI_BATCH_FIELD(classTeam, true),
	UI_BATCH_FIELD(classWeapons[0], true), UI_BATCH_FIELD(classWeapons[1], true),
	UI_BATCH_FIELD(classWeapons[2], true), UI_BATCH_FIELD(classAmmo[0], true),
	UI_BATCH_FIELD(classAmmo[1], true), UI_BATCH_FIELD(classAmmo[2], true),
	UI_BATCH_FIELD(zoneSizeX, true), UI_BATCH_FIELD(zoneSizeY, true),
	UI_BATCH_FIELD(zoneColor, true), UI_BATCH_FIELD(zoneMode, true), UI_BATCH_FIELD(zoneFlashColor, true),
	UI_BATCH_FIELD(explosionType, true), UI_BATCH_FIELD(explosionRadius, true),
	UI_BATCH_FIELD(noCameraCol, false), UI_BATCH_FIELD(cameraMount, false),
	UI_BATCH_FIELD(mapIconType, true),
	UI_BATCH_FIELD(mapIconColor, true), UI_BATCH_FIELD(mapIconStyle, true),
	UI_BATCH_FIELD(npcArmour, true), UI_BATCH_FIELD(npcWeapon, true),
	UI_BATCH_FIELD(npcAmmo, true), UI_BATCH_FIELD(pathName, true),
	UI_BATCH_FIELD(pathStopRange, true), UI_BATCH_FIELD(npcMoveType, true),
	UI_BATCH_FIELD(npcMoveSpeed, true), UI_BATCH_FIELD(npcPathReversed, true), UI_BATCH_FIELD(npcPathRepeat, true),
	UI_BATCH_FIELD(npcRecording, true), UI_BATCH_FIELD(npcRecordingAtNpc, true),
	UI_BATCH_FIELD(npcPlaysNode, true), UI_BATCH_FIELD(npcNode, true),
	UI_BATCH_FIELD(npcNodePoint, true), UI_BATCH_FIELD(npcNodeRadius, true),
	UI_BATCH_FIELD(npcNodeSetAngle, true), UI_BATCH_FIELD(animLib, true),
	UI_BATCH_FIELD(animName, true), UI_BATCH_FIELD(animDelta, true),
	UI_BATCH_FIELD(animLoop, true), UI_BATCH_FIELD(animLockX, true),
	UI_BATCH_FIELD(animLockY, true), UI_BATCH_FIELD(animFreeze, true),
	UI_BATCH_FIELD(animTime, true), UI_BATCH_FIELD(soundKind, true),
	UI_BATCH_FIELD(soundUrl, true), UI_BATCH_FIELD(soundId, true),
	UI_BATCH_FIELD(soundRadius, true), UI_BATCH_FIELD(soundUsePos, true),
	UI_BATCH_FIELD(soundStopOnLeave, true), UI_BATCH_FIELD(cpKind, true),
	UI_BATCH_FIELD(cpSize, true), UI_BATCH_FIELD(cpRaceType, true),
	UI_BATCH_FIELD(cpRace, true),
	UI_BATCH_FIELD(areaShape, true), UI_BATCH_FIELD(areaRadius, true), UI_BATCH_FIELD(areaSize, true),
	UI_BATCH_FIELD(areaHeight, true),
	// Any item kind that takes an area: select the canal's objects, pick the area.
	UI_BATCH_FIELD(areaName, false),
};
#undef UI_BATCH_FIELD

static void
uiSelectedInstances(std::vector<ObjectInst*> &out)
{
	out.clear();
	for(CPtrNode *p = selection.first; p; p = p->next){
		ObjectInst *selected = (ObjectInst*)p->item;
		if(selected && !selected->m_isDeleted)
			out.push_back(selected);
	}
}

void
OpenObjectInspector(void)
{
	showInstanceWindow = true;
}

static void
uiReplayParticlesAction(ObjectInst *inst, bool menu)
{
	if(!ParticlePreview::HasParticleEffect(inst)) return;
	bool clicked=menu ? ImGui::MenuItem(_("Replay particles")) : ImGui::Button(_("Replay particles"));
	ImGui::SetItemTooltip(_("Restart the selected particle emitters, including one-shot effects such as explosions."));
	if(clicked){
		if(inst->m_selected){
			std::vector<ObjectInst*> targets;
			uiSelectedInstances(targets);
			for(ObjectInst *target:targets) ParticlePreview::Restart(target);
		}else ParticlePreview::Restart(inst);
	}
}

// Explicitly include an original GTA object, or the current selection, in Pawn.
// Whether it was offered.
static bool
uiConvertWorldObjectAction(ObjectInst *inst, bool menu)
{
	if(IsIplMapDocumentOpen()) return false;
	std::vector<ObjectInst*> targets;
	if(inst->m_selected) uiSelectedInstances(targets);
	else targets.push_back(inst);
	bool available = false;
	for(ObjectInst *target : targets)
		if(IsPawnWorldObject(target) && IsInstInIplMapDocument(target) &&
		   !target->m_isDeleted && !GetObjectPawnProperties(target)->forceWorldReplacement)
			available = true;
	if(!available) return false;
	bool clicked = menu ? ImGui::MenuItemEx(L("Convert to Map Object"), ICON_FA_CUBE) :
		ImGui::SmallButton(L("Convert to Map Object"));
	ImGui::SetItemTooltip(_("Keep the selected GTA objects in place. Saving removes the originals and recreates them as CreateObject or CreateDynamicObject, using the map's format."));
	if(clicked){
		finishTransformPanelEdit();
		ConvertWorldObjectsToMapObjects(targets);
	}
	return true;
}

// Same kind of thing: objects with objects, labels with labels, and so on.
static bool
uiSameElementKind(const ObjectInst *a, const ObjectInst *b)
{
	return a->m_isVehicle == b->m_isVehicle && GetSampElementKind(a) == GetSampElementKind(b);
}

// Applies edited (changed from before) to source and, when batch editing,
// the changed fields to the rest of the selection. One undo step.
static void
uiCommitProperties(ObjectInst *source, const ObjectPawnProperties &before,
	const ObjectPawnProperties &edited)
{
	UndoBeginGroup();
	SetObjectPawnProperties(source, edited);
	std::vector<ObjectInst*> selected;
	uiSelectedInstances(selected);
	if(gBatchEditSelection && selected.size() > 1){
		const char *b = (const char*)&before;
		const char *e = (const char*)&edited;
		for(size_t i = 0; i < selected.size(); i++){
			ObjectInst *other = selected[i];
			if(other == source)
				continue;
			ObjectPawnProperties properties = *GetObjectPawnProperties(other);
			bool sameKind = uiSameElementKind(source, other);
			bool any = false;
			for(size_t f = 0; f < IM_ARRAYSIZE(uiBatchFields); f++){
				const UiBatchField &field = uiBatchFields[f];
				if(memcmp(b + field.offset, e + field.offset, field.size) == 0 ||
				   (field.elementOnly && !sameKind) || (other->m_isVehicle && !uiVehicleHasField(field.offset)))
					continue;
				memcpy((char*)&properties + field.offset, e + field.offset, field.size);
				any = true;
			}
			// A race moved as a whole keeps its order.
			if(any && sameKind && strcmp(before.cpRace, edited.cpRace) != 0 &&
			   edited.cpKind == SAMP_CHECKPOINT_RACE)
				properties.cpOrder = max(properties.cpOrder + edited.cpOrder - before.cpOrder, 0);
			if(any)
				SetObjectPawnProperties(other, properties);
		}
	}
	UndoEndGroup();
}

// How many selected instances a batch edit reaches, for the panel heading.
// "Select all" for elements and vehicles, next to Delete.
static void
uiBatchEditHeader(ObjectInst *inst)
{
	std::vector<ObjectInst*> selected;
	uiSelectedInstances(selected);
	if(selected.size() < 2)
		return;
	int same = 0;
	for(size_t i = 0; i < selected.size(); i++)
		if(uiSameElementKind(inst, selected[i]))
			same++;
	UiCheckbox(_("Edit all selected"), &gBatchEditSelection);
	ImGui::SetItemTooltip(_("A field you change here is set on every selected instance that has it,\n"
		"and Position & Rotation move and turn the whole selection, keeping its layout\n"
		"(the first selected is the pivot). Other fields keep their own values.\n"
		"%s undoes the whole change."), uiKey(SC_UNDO));
	ImGui::SameLine();
	if(gBatchEditSelection)
		ImGui::TextDisabled(_("%d selected, %d of this kind"), (int)selected.size(), same);
	else
		ImGui::TextDisabled(_("only this one"));
}

// Object Info shows an instance's Pawn settings in parts, in this order:
// the variable, the element's own settings, world and streaming, the group
// and note, and (objects only) the attachment.
enum { UI_PROPS_VARIABLE, UI_PROPS_ELEMENT, UI_PROPS_WORLD, UI_PROPS_NOTES, UI_PROPS_ATTACH, UI_PROPS_MOVE };

// Whether an element kind has anything under World & streaming.
static bool
uiHasWorldSettings(int kind)
{
	return kind != SAMP_ELEMENT_CLASS && kind != SAMP_ELEMENT_GANGZONE && kind != SAMP_ELEMENT_PATHPOINT &&
		kind != SAMP_ELEMENT_EXPLOSION;
}

// "Only inside area": the dynamic area a streamer item is limited to (its
// areaid), from the map's areas. Streamer only.
static bool
uiAreaPicker(ObjectPawnProperties &edited)
{
	std::vector<std::string> names;
	for(CPtrNode *p = instances.first; p; p = p->next){
		ObjectInst *inst = (ObjectInst*)p->item;
		const ObjectPawnProperties *properties = GetObjectPawnProperties(inst);
		if(!inst->m_isDeleted && properties->elementKind == SAMP_ELEMENT_AREA && properties->name[0])
			names.push_back(properties->name);
	}
	std::sort(names.begin(), names.end());
	bool changed = false;
	bool missing = edited.areaName[0] && FindAreaByName(edited.areaName) == nil;
	char preview[64];
	if(missing)
		snprintf(preview, sizeof(preview), _("%s (missing)"), edited.areaName);
	else
		snprintf(preview, sizeof(preview), "%s", edited.areaName[0] ? edited.areaName : _("Everywhere"));
	if(UiBeginCombo(_("Only inside area"), preview)){
		if(ImGui::Selectable(_("Everywhere"), edited.areaName[0] == '\0')){
			edited.areaName[0] = '\0';
			changed = true;
		}
		for(const std::string &name : names)
			if(ImGui::Selectable(name.c_str(), name == edited.areaName)){
				snprintf(edited.areaName, sizeof(edited.areaName), "%s", name.c_str());
				changed = true;
			}
		if(names.empty())
			ImGui::TextDisabled(_("No dynamic areas. Choose Zones in the browser to add one."));
		ImGui::EndCombo();
	}
	ImGui::SetItemTooltip(_("Shown only to players inside this dynamic area (the streamer's areaid).\n"
		"Select several items to set it on all of them."));
	ImGui::SameLine();
	UiBadge(_("streamer only"));
	if(edited.areaName[0] && gPawnSaveFormat != PAWN_CODE_STREAMER)
		ImGui::TextColored(UiSemanticColor(UI_COLOR_WARNING), _("Ignored: this map is native code."));
	return changed;
}

static bool
uiAttachmentFields(ObjectPawnProperties &edited, bool playerTarget, bool showSlot, bool syncRotation,
	bool hasObject = true)
{
	bool changed = false;
	if(hasObject){
		if(UiDragFloat3(_("Offset"), &edited.attachOffset.x, 0.01f, 0.0f, 0.0f, "%.3f")) changed = true;
		if(UiDragFloat3(_("Rotation"), &edited.attachRotation.x, 0.5f, -360.0f, 360.0f, "%.2f")) changed = true;
	}
	if(playerTarget){
		static const char *bones[] = {
			N_("Spine"), N_("Head"), N_("Left upper arm"), N_("Right upper arm"),
			N_("Left hand"), N_("Right hand"), N_("Left thigh"), N_("Right thigh"),
			N_("Left foot"), N_("Right foot"), N_("Right calf"), N_("Left calf"),
			N_("Left forearm"), N_("Right forearm"), N_("Left clavicle"),
			N_("Right clavicle"), N_("Neck"), N_("Jaw")
		};
		int bone = clamp(edited.attachBone - 1, 0, 17);
		if(UiCombo(_("Bone"), &bone, bones, 18)){
			edited.attachBone = bone + 1;
			changed = true;
		}
		ImGui::SetItemTooltip(_("Choose the ped bone. Its coloured axes are marked in the viewport."));
		if(showSlot && UiSliderInt(_("Player slot"), &edited.attachSlot, 0, 9)) changed = true;
		if(UiDragFloat3(_("Scale"), &edited.attachScale.x, 0.01f, 0.01f, 50.0f, "%.3f")) changed = true;
		if(hasObject){
			if(ImGui::InputScalar(_("Material colour 1"), ImGuiDataType_U32, &edited.attachColor1,
				nil, nil, "0x%08X", ImGuiInputTextFlags_CharsHexadecimal)) changed = true;
			if(ImGui::InputScalar(_("Material colour 2"), ImGuiDataType_U32, &edited.attachColor2,
				nil, nil, "0x%08X", ImGuiInputTextFlags_CharsHexadecimal)) changed = true;
			ImGui::SetItemTooltip(_("Optional material colours for the attached model."));
		}
	}else if(hasObject && syncRotation){
		if(UiCheckbox(_("Sync rotation"), &edited.attachSyncRotation)) changed = true;
		ImGui::SetItemTooltip(_("On: the object turns with its parent. Off: it keeps the rotation above\n"
			"in world space (AttachObjectToObject's SyncRotation)."));
	}
	return changed;
}

static void
uiObjectProperties(ObjectInst *inst, int part)
{
	// Vehicles have their own section; their variable and group are shared.
	if(inst == nil || (inst->m_isVehicle && part != UI_PROPS_VARIABLE && part != UI_PROPS_NOTES))
		return;
	bool canEdit = IsPawnObjectEditable(inst);
	const ObjectPawnProperties before = *GetObjectPawnProperties(inst);
	ObjectPawnProperties edited = before;
	int kind = edited.elementKind;
	bool changed = false;
	char label[128];
	ImGui::BeginDisabled(!canEdit);
	if(part == UI_PROPS_VARIABLE){
	// The name buffer is per object so an invalid name can be typed out.
	static int nameInstance = -1;
	static bool nameEditing;
	static char nameBuffer[PAWN_OBJECT_NAME_LEN];
	if(nameInstance != inst->m_id || (!nameEditing && strcmp(nameBuffer, edited.name) != 0)){
		strncpy(nameBuffer, edited.name, sizeof(nameBuffer));
		nameInstance = inst->m_id;
	}
	char nameId[64];
	UiFieldLabel(_("Name"), nameId, sizeof(nameId));	// its name on the left, as the other fields
	ImGui::InputTextWithHint("##pawn_variable", _("automatic"), nameBuffer, sizeof(nameBuffer));
	nameEditing = ImGui::IsItemActive();
	ImGui::SetItemTooltip(_("Pawn variable for this object, e.g. bank_door. Leave empty and Haumea\n"
		"names it only when materials or attachments need a handle."));
	bool nameValid = nameBuffer[0] == '\0' || IsValidPawnObjectName(nameBuffer);
	ObjectInst *nameOwner = nameValid ? FindObjectByPawnName(nameBuffer, inst) : nil;
	if(!nameValid)
		ImGui::TextColored(UiSemanticColor(UI_COLOR_ERROR),
			_("Use letters, digits and _, not starting with a digit, and no Pawn keyword."));
	else if(nameOwner)
		ImGui::TextColored(UiSemanticColor(UI_COLOR_ERROR), _("%s already uses this name."),
			uiObjectLabel(nameOwner, label, sizeof(label)));
	else if(strcmp(nameBuffer, edited.name) != 0){
		strncpy(edited.name, nameBuffer, sizeof(edited.name));
		changed = true;
	}
	}

	if(part == UI_PROPS_NOTES){
		if(uiGroupPicker(_("Group"), edited.group, sizeof(edited.group))) changed = true;
		ImGui::SetItemTooltip(_("Groups sort Map Objects and get a heading comment in the .pwn."));
		if(UiInputTextWithHint(_("Note"), _("comment in the .pwn"),
			edited.comment, sizeof(edited.comment))) changed = true;
		ImGui::SetItemTooltip(_("Written as a comment after this line in the saved map."));
	}

	if(part == UI_PROPS_ELEMENT && kind != SAMP_ELEMENT_OBJECT)
		if(uiSampElementSettings(inst, edited)) changed = true;

	if(part == UI_PROPS_WORLD){
	if(kind == SAMP_ELEMENT_OBJECT){
		if(UiInputFloat(_("Draw distance"), &edited.drawDistance, 10.0f, 100.0f, "%.1f")) changed = true;
		ImGui::SetItemTooltip(_("CreateObject DrawDistance / streamer drawdistance. 0 uses the default\n"
			"(the model's own distance natively, STREAMER_OBJECT_DD for the streamer)."));
	}
	if(kind != SAMP_ELEMENT_CLASS && kind != SAMP_ELEMENT_GANGZONE && kind != SAMP_ELEMENT_NPC &&
	   kind != SAMP_ELEMENT_PATHPOINT && kind != SAMP_ELEMENT_SOUND && kind != SAMP_ELEMENT_AREA &&
	   kind != SAMP_ELEMENT_EXPLOSION){
		if(UiInputFloat(_("Stream distance"), &edited.streamDistance, 10.0f, 100.0f, "%.1f")) changed = true;
		ImGui::SetItemTooltip(_("Streamer only. 0 uses the streamer's default for this kind."));
	}
	if(kind == SAMP_ELEMENT_NPC){
		if(UiInputInt(_("Virtual world"), &edited.virtualWorld)) changed = true;
		ImGui::SetItemTooltip(_("NPC_SetVirtualWorld. NPCs are in one world; the interior is set\n"
			"under Position."));
	}else if(kind == SAMP_ELEMENT_SOUND){
		ImGui::BeginDisabled(edited.soundKind == SAMP_SOUND_STREAM);
		if(UiInputInt(_("Virtual world"), &edited.virtualWorld)) changed = true;
		ImGui::EndDisabled();
		ImGui::SetItemTooltip(_("Game sounds only: -1 plays it in every world. The interior is set\n"
			"under Position."));
	}else if(uiHasWorldSettings(kind)){
		if(UiInputInt(_("Virtual world"), &edited.virtualWorld)) changed = true;
		ImGui::SetItemTooltip("%s", kind == SAMP_ELEMENT_OBJECT ?
			_("Streamer only; -1 shows the object in every world.\n"
			"Native CreateObject objects exist in all worlds.") :
			_("-1 shows it in every world (with the streamer; native labels and\n"
			"actors use world 0 then)."));
	}
	if(SampElementTakesArea(kind) && !inst->m_isVehicle)
		if(uiAreaPicker(edited)) changed = true;
	}

	if(part == UI_PROPS_WORLD && kind == SAMP_ELEMENT_OBJECT && !inst->m_isVehicle && !IsPlayerAttachedObject(inst)){
		if(UiCheckbox(_("Camera passes through"), &edited.noCameraCol)) changed = true;
		ImGui::SetItemTooltip("%s", _("SetObjectNoCameraCol: the player's camera isn't pushed in by it."));
		if(UiCheckbox(_("Carries a camera"), &edited.cameraMount)) changed = true;
		ImGui::SetItemTooltip("%s", _("Writes <map>_AttachCamera(playerid, number), which puts the player's camera on this "
			"object. With a moving object it makes a camera ride."));
	}

	if(part == UI_PROPS_MOVE && kind == SAMP_ELEMENT_OBJECT){
		if(UiCheckbox(_("Moves"), &edited.moveEnabled)){
			if(edited.moveEnabled && edited.moveSpeed <= 0.0f){
				edited.moveSpeed = 2.0f;
				edited.moveOffset = { 0.0f, 0.0f, 3.0f };
			}
			changed = true;
		}
		ImGui::SetItemTooltip(_("MoveObject (MoveDynamicObject with the streamer) right after the object is made."));
		if(edited.moveEnabled){
			const char *starts[] = { _("When the map loads"), _("When a player presses a key"),
				_("When a driver sounds the horn") };
			int trigger = edited.moveTrigger;
			if(UiCombo(_("Starts"), &trigger, starts, IM_ARRAYSIZE(starts))){
				if(edited.moveTrigger == MOVE_ON_LOAD && trigger != MOVE_ON_LOAD){
					// A gate: these are reset while it isn't one.
					edited.gateKey = GATE_DEFAULT_KEY;
					edited.gateRange = 10.0f;
					edited.gateCloseDelay = 5000;
					edited.gateSilent = false;
				}
				edited.moveTrigger = trigger;
				changed = true;
			}
			if(edited.moveTrigger != MOVE_ON_LOAD){
				ImGui::SetItemTooltip(_("A gate: it moves back after a while. The map's code needs\n"
					"<map>_Gates(playerid, newkeys, oldkeys) called from OnPlayerKeyStateChange;\n"
					"Test in game does that."));
				if(edited.moveTrigger == MOVE_ON_KEY){
					// KEY_CROUCH is left out: in a car it is the horn.
					static const struct { int value; const char *name; } keys[] = {
						{ 65536, "Y  KEY_YES" }, { 131072, "N  KEY_NO" }, { 262144, "H  KEY_CTRL_BACK" },
						{ 16, "F / Enter  KEY_SECONDARY_ATTACK" }, { 1, "Tab  KEY_ACTION" }, { 8, "Space  KEY_SPRINT" },
						{ 32, "Shift  KEY_JUMP" }, { 1024, "Alt  KEY_WALK" }, { 4, "LMB  KEY_FIRE" },
						{ 128, "RMB  KEY_HANDBRAKE" }, { 256, "Q  KEY_LOOK_LEFT" }, { 64, "E  KEY_LOOK_RIGHT" },
						{ 512, "Num +  KEY_SUBMISSION" },
					};
					const char *shown = keys[0].name;
					for(const auto &k : keys)
						if(k.value == edited.gateKey)
							shown = k.name;
					if(UiBeginCombo(_("Key"), shown)){
						for(const auto &k : keys)
							if(ImGui::Selectable(k.name, k.value == edited.gateKey)){
								edited.gateKey = k.value;
								changed = true;
							}
						ImGui::EndCombo();
					}
				}
				if(UiInputFloat(_("Range"), &edited.gateRange, 1.0f, 5.0f, "%.1f m")) changed = true;
				float closeAfter = edited.gateCloseDelay / 1000.0f;
				if(UiInputFloat(_("Closes after"), &closeAfter, 0.5f, 5.0f, "%.1f s")){
					edited.gateCloseDelay = (int)lroundf(std::max(closeAfter, 0.0f) * 1000.0f);
					changed = true;
				}
				ImGui::SetItemTooltip(_("Seconds it stands open."));
				bool sounds = !edited.gateSilent;
				if(UiCheckbox(_("Garage door sounds"), &sounds)){
					edited.gateSilent = !sounds;
					changed = true;
				}
			}
			if(UiDragFloat3(_("Move by"), &edited.moveOffset.x, 0.05f, -20000.0f, 20000.0f, "%.3f")) changed = true;
			ImGui::SetItemTooltip(_("How far it goes, in metres along the world axes. It follows the object when\n"
				"you move it."));
			if(UiInputFloat(_("Speed"), &edited.moveSpeed, 0.5f, 5.0f, "%.2f m/s")) changed = true;
			if(UiCheckbox(_("Turns on the way"), &edited.moveRotates)){
				if(edited.moveRotates)
					edited.moveRotation = GetInstanceRotationDegrees(inst);
				changed = true;
			}
			if(edited.moveRotates &&
			   UiDragFloat3(_("Turns to"), &edited.moveRotation.x, 0.5f, -360.0f, 360.0f, "%.1f")) changed = true;
			float length = sqrtf(edited.moveOffset.x*edited.moveOffset.x + edited.moveOffset.y*edited.moveOffset.y +
				edited.moveOffset.z*edited.moveOffset.z);
			if(edited.moveSpeed > 0.0f){
				char trip[64];
				snprintf(trip, sizeof(trip), _("%.2f m in %.2f s"), length, length / edited.moveSpeed);
				UiInfoRow(_("Trip"), trip);
			}
			UiCheckbox(_("Preview the movement"), &gPreviewObjectMoves);
		}
	}

	if(part != UI_PROPS_ATTACH || kind != SAMP_ELEMENT_OBJECT){
		if(changed)
			uiCommitProperties(inst, before, edited);
		ImGui::EndDisabled();
		return;
	}

	ObjectInst *parent = GetAttachParent(inst);
	ObjectInst *other = nil;
	int numSelected = 0;
	for(CPtrNode *p = selection.first; p; p = p->next){
		ObjectInst *selected = (ObjectInst*)p->item;
		if(selected->m_isDeleted)
			continue;
		numSelected++;
		if(selected != inst)
			other = selected;
	}
	if(parent || (IsPlayerAttachedObject(inst) && edited.attachParent == PAWN_ATTACH_PLAYER)){
		// What it hangs on, then what to do: select that, or let go.
		char target[160];
		if(edited.attachParent == PAWN_ATTACH_PLAYER)
			snprintf(target, sizeof(target), _("Player preview (skin %d)"), edited.attachSkin);
		else
			uiObjectLabel(parent, target, sizeof(target));
		UiInfoRow(_("Attached to"), target, _("Moving this object updates the offset; moving the parent carries it along."));
		float spacing = ImGui::GetStyle().ItemSpacing.x;
		bool player = edited.attachParent == PAWN_ATTACH_PLAYER;
		float width = player ? -FLT_MIN : floorf((ImGui::GetContentRegionAvail().x - spacing) * 0.5f);
		if(!player){
			if(ImGui::Button(_("Select parent"), ImVec2(width, 0))){
				ClearSelection();
				parent->Select();
			}
			ImGui::SameLine();
		}
		if(ImGui::Button(_("Detach"), ImVec2(width, 0))){
			DetachObjectInstance(inst);
			edited = *GetObjectPawnProperties(inst);
		}
		if(uiAttachmentFields(edited, IsPlayerAttachedObject(inst), true, parent && !parent->m_isVehicle))
			changed = true;
		if(ImGui::Button(_("Edit in attachment workspace"), ImVec2(-FLT_MIN, 0))){
			if(edited.attachParent == PAWN_ATTACH_PLAYER)
				OpenPlayerAttachmentWorkspace(edited.attachSkin, false);
			else
				OpenAttachmentWorkspace(parent, false);
		}
	}else if(edited.attachParent >= 0){
		uiStatusLine(false, _("The parent was deleted, so this attachment is not exported."));
		if(ImGui::Button(_("Detach"), ImVec2(-FLT_MIN, 0))){
			DetachObjectInstance(inst);
			edited = *GetObjectPawnProperties(inst);
		}
	}else if(numSelected == 2 && other){
		char otherLabel[128];
		uiObjectLabel(other, otherLabel, sizeof(otherLabel));
		char buttonLabel[192];
		bool canAttachToOther = other->m_isVehicle || IsPlayerAttachmentTarget(other) ||
			GetSampElementKind(other) == SAMP_ELEMENT_OBJECT;
		bool otherCanBeChild = !other->m_isVehicle && GetSampElementKind(other) == SAMP_ELEMENT_OBJECT;
		if(canAttachToOther){
			snprintf(buttonLabel, sizeof(buttonLabel), _("Attach this to %s"), otherLabel);
			if(ImGui::Button(buttonLabel, ImVec2(-FLT_MIN, 0)) && !AttachObjectInstance(inst, other))
				Toast(TOAST_SPAWN, _("Could not attach this object to that target."));
		}
		if(otherCanBeChild){
			snprintf(buttonLabel, sizeof(buttonLabel), _("Attach %s to this"), otherLabel);
			if(ImGui::Button(buttonLabel, ImVec2(-FLT_MIN, 0)) && !AttachObjectInstance(other, inst))
				Toast(TOAST_SPAWN, _("Could not attach this object to that target."));
		}
		if(!canAttachToOther && !otherCanBeChild)
			ImGui::TextDisabled(_("Select an object, player, NPC or vehicle as the target."));
		edited = *GetObjectPawnProperties(inst);
	}else if(numSelected > 1)
		ImGui::TextDisabled(_("Use Attach selected to target or select two objects to attach them."));

	if(changed)
		uiCommitProperties(inst, before, edited);

	if(numSelected > 1){
		// The whole selection: a group for all of it, and this one's streaming
		// copied to the rest.
		ImGui::Spacing();
		static char batchGroup[PAWN_OBJECT_GROUP_LEN];
		uiGroupPicker(_("Group"), batchGroup, sizeof(batchGroup));
		float spacing = ImGui::GetStyle().ItemSpacing.x;
		float width = floorf((ImGui::GetContentRegionAvail().x - spacing) * 0.5f);
		char buttonLabel[64];
		snprintf(buttonLabel, sizeof(buttonLabel), _("Group %d selected"), numSelected);
		if(ImGui::Button(buttonLabel, ImVec2(width, 0))){
			UndoBeginGroup();
			for(CPtrNode *p = selection.first; p; p = p->next){
				ObjectInst *selected = (ObjectInst*)p->item;
				if(selected->m_isDeleted)
					continue;
				ObjectPawnProperties properties = *GetObjectPawnProperties(selected);
				strncpy(properties.group, batchGroup, sizeof(properties.group)-1);
				SetObjectPawnProperties(selected, properties);
			}
			UndoEndGroup();
		}
		ImGui::SameLine();
		snprintf(buttonLabel, sizeof(buttonLabel), _("Copy streaming to %d selected"), numSelected);
		if(ImGui::Button(buttonLabel, ImVec2(width, 0))){
			const ObjectPawnProperties *source = GetObjectPawnProperties(inst);
			UndoBeginGroup();
			for(CPtrNode *p = selection.first; p; p = p->next){
				ObjectInst *selected = (ObjectInst*)p->item;
				if(selected == inst || selected->m_isDeleted || selected->m_isVehicle)
					continue;
				ObjectPawnProperties properties = *GetObjectPawnProperties(selected);
				properties.drawDistance = source->drawDistance;
				properties.streamDistance = source->streamDistance;
				properties.virtualWorld = source->virtualWorld;
				SetObjectPawnProperties(selected, properties);
			}
			UndoEndGroup();
		}
	}
	ImGui::EndDisabled();
}

// Spacing and quiet surfaces group inspector controls without extra outlines.
static bool
uiInspectorSection(const char *label, ImGuiTreeNodeFlags flags = 0, const char *icon = nil)
{
	ImGui::Spacing();
	ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(8.0f, 5.0f));
	// The icon before the title; the ID stays the title's own.
	char titled[256];
	if(icon){
		const char *hash = strstr(label, "###");
		snprintf(titled, sizeof(titled), "%s  %s%s", icon, label, hash ? "" : (std::string("###") + label).c_str());
		label = titled;
	}
	bool open = UiSection(label, flags);
	ImGui::PopStyleVar();
	if(open) ImGui::Spacing();
	return open;
}

static void
uiAttachmentWorkspaceWindow(void)
{
	if(!IsAttachmentWorkspaceActive())
		return;
	bool open = true;
	ImRect workArea = uiPanelWorkArea();
#ifdef IMGUI_HAS_DOCK
	// Over the 3D view, at its top-right corner: the target sits in the
	// middle of the view, and the left edge is where the tool windows open.
	// (Not before the dock space is laid out: a central node of no size would
	// put it at the screen's left edge, and that first place is kept.)
	ImGuiDockNode *central = ImGui::DockBuilderGetCentralNode(ImHashStr("HaumeaDockSpace"));
	if(central && central->Size.x > ImGui::GetFontSize() * 32.0f)
		workArea = ImRect(central->Pos, ImVec2(central->Pos.x + central->Size.x, central->Pos.y + central->Size.y));
#endif
	ImGui::SetNextWindowPos(ImVec2(workArea.Max.x - uiPanelGap(), workArea.Min.y + uiPanelGap()),
		ImGuiCond_FirstUseEver, ImVec2(1.0f, 0.0f));
	ImGui::SetNextWindowSize(ImVec2(ImGui::GetFontSize() * 30.0f, 0.0f), ImGuiCond_FirstUseEver);
	// A fixed width: its rows fill the window, so auto-resizing them to their
	// content would grow it a little every frame, to the screen's width.
	// With the Asset Browser docked along the bottom, it stops above it and
	// scrolls, so the browser's sources and search stay reachable.
	float maxHeight = ImGui::GetIO().DisplaySize.y - 48.0f;
	ImGuiWindow *browserWindow = ImGui::FindWindowByName(LI(ICON_FA_MAGNIFYING_GLASS, "Asset Browser"));
	bool browserAlongBottom = browserWindow && browserWindow->WasActive &&
		browserWindow->Pos.y > workArea.GetCenter().y && browserWindow->Size.x > workArea.GetWidth() * 0.5f;
	if(browserAlongBottom)
		maxHeight = std::max(ImGui::GetFontSize() * 10.0f, browserWindow->Pos.y - workArea.Min.y - uiPanelGap() * 2.0f);
	ImGui::SetNextWindowSizeConstraints(ImVec2(ImGui::GetFontSize() * 30.0f, 0.0f),
		ImVec2(ImGui::GetFontSize() * 30.0f, maxHeight));
	if(ImGui::Begin(LI(ICON_FA_LINK, "Attachment Workspace"), &open, ImGuiWindowFlags_AlwaysAutoResize)){
		ObjectInst *target = GetAttachmentWorkspaceTarget();
		ObjectInst *player = GetAttachmentWorkspacePlayerPreview();
		if(target && target->m_isDeleted)
			target = nil;
		if(player){
			int skin = GetAttachmentWorkspacePlayerSkin();
			if(UiInputInt(_("Player skin"), &skin)){
				SetAttachmentWorkspacePlayerSkin(skin);
				target = GetAttachmentWorkspaceTarget();
			}
			ImGui::SetItemTooltip(_("Preview skin used to position bone attachments."));
		}else if(target){
			char targetLabel[128];
			UiInfoRow(_("Target"), uiObjectLabel(target, targetLabel, sizeof(targetLabel)));
		}else
			ImGui::TextWrapped(_("Select a ped, NPC, or vehicle in the map."));

		ImGui::BeginDisabled(target == nil);
		bool voidView = AttachmentWorkspaceHidesWorld();
		// The view: isolate and focus as an even pair, then the five sides as
		// one even row.
		float spacing = ImGui::GetStyle().ItemSpacing.x;
		float half = floorf((ImGui::GetContentRegionAvail().x - spacing) * 0.5f);
		if(ImGui::Button(voidView ? _("Return to map") : _("Isolate view"), ImVec2(half, 0)))
			SetAttachmentWorkspaceVoid(!voidView);
		ImGui::SetItemTooltip(voidView ?
			_("Leave the isolated attachment view and restore the map camera.") :
			_("Show only the target and its attachments against an empty background."));
		ImGui::SameLine();
		if(ImGui::Button(_("Focus"), ImVec2(half, 0))) SetAttachmentWorkspaceCameraView(ATTACHMENT_VIEW_FOCUS);
		ImGui::SetItemTooltip(_("Center the target and fit it in view."));
		float fifth = floorf((ImGui::GetContentRegionAvail().x - spacing * 4.0f) / 5.0f);
		if(ImGui::Button(_("Front"), ImVec2(fifth, 0))) SetAttachmentWorkspaceCameraView(ATTACHMENT_VIEW_FRONT);
		ImGui::SameLine();
		if(ImGui::Button(_("Back"), ImVec2(fifth, 0))) SetAttachmentWorkspaceCameraView(ATTACHMENT_VIEW_BACK);
		ImGui::SameLine();
		if(ImGui::Button(_("Left"), ImVec2(fifth, 0))) SetAttachmentWorkspaceCameraView(ATTACHMENT_VIEW_LEFT);
		ImGui::SameLine();
		if(ImGui::Button(_("Right"), ImVec2(fifth, 0))) SetAttachmentWorkspaceCameraView(ATTACHMENT_VIEW_RIGHT);
		ImGui::SameLine();
		if(ImGui::Button(_("Top"), ImVec2(fifth, 0))) SetAttachmentWorkspaceCameraView(ATTACHMENT_VIEW_TOP);
		ImGui::EndDisabled();

		bool mapEditMode = InMapMode();
		ImGui::BeginDisabled(!mapEditMode || target == nil);
		static ObjectInst *placementTarget;
		static bool placementInitialized;
		static ObjectPawnProperties placement;
		static int editedAttachmentId = -1;
		if(!placementInitialized || placementTarget != target){
			InitObjectPawnProperties(&placement);
			placement.attachBone = 2;
			placementTarget = target;
			placementInitialized = true;
			editedAttachmentId = -1;
		}
		std::vector<ObjectInst*> attachments;
		for(CPtrNode *p = instances.first; target && p; p = p->next){
			ObjectInst *attached = (ObjectInst*)p->item;
			if(!attached->m_isDeleted && !attached->m_isVehicle &&
			   GetSampElementKind(attached) == SAMP_ELEMENT_OBJECT && GetAttachParent(attached) == target)
				attachments.push_back(attached);
		}
		std::vector<ObjectInst*> candidates;
		for(CPtrNode *p = selection.first; p; p = p->next){
			ObjectInst *selected = (ObjectInst*)p->item;
			if(selected && selected != target && !selected->m_isDeleted && !selected->m_isVehicle &&
			   GetSampElementKind(selected) == SAMP_ELEMENT_OBJECT && IsPawnObjectEditable(selected) &&
			   GetAttachParent(selected) != target)
				candidates.push_back(selected);
		}
		ObjectInst *child = nil;
		for(CPtrNode *p = selection.first; target && p; p = p->next){
			ObjectInst *selected = (ObjectInst*)p->item;
			if(selected && !selected->m_isDeleted && !selected->m_isVehicle &&
			   GetSampElementKind(selected) == SAMP_ELEMENT_OBJECT && GetAttachParent(selected) == target){
				child = selected;
				break;
			}
		}
		// Clicking the host keeps editing a real attachment. A selected loose
		// object instead exposes only the choices for attaching that object.
		if(child == nil && candidates.empty() && !attachments.empty()){
			child = attachments.front();
			for(ObjectInst *attached : attachments)
				if(attached->m_id == editedAttachmentId){
					child = attached;
					break;
				}
		}
		char childLabel[128];
		if(!attachments.empty()){
			if(UiBeginCombo(_("Attachment"), child ? uiObjectLabel(child, childLabel, sizeof(childLabel)) : _("Choose an attachment"))){
				for(ObjectInst *attached : attachments){
					ImGui::PushID(attached->m_id);
					if(ImGui::Selectable(uiObjectLabel(attached, childLabel, sizeof(childLabel)), child == attached)){
						ClearSelection();
						attached->Select();
						child = attached;
					}
					ImGui::PopID();
				}
				ImGui::EndCombo();
			}
		}else
			ImGui::TextDisabled(_("No attached objects"));
		if(child)
			editedAttachmentId = child->m_id;
		bool playerTarget = player || IsPlayerAttachmentTarget(target);
		if(!child && playerTarget)
			UiHeading(_("Placement settings"));
		ObjectPawnProperties settings = child ? *GetObjectPawnProperties(child) : placement;
		if(uiAttachmentFields(settings, playerTarget, child != nil, target && !target->m_isVehicle, child != nil)){
			if(child) SetObjectPawnProperties(child, settings);
			else placement = settings;
		}
		SetAttachmentTargetPickOptions(settings.attachBone, settings.attachScale);
		if(child && ImGui::Button(_("Detach"), ImVec2(-FLT_MIN, 0))){
			DetachObjectInstance(child);
			ClearSelection();
			if(target && !player) target->Select();
		}

		ImGui::Spacing();
		// Browse and add the model picked there: an even pair on one row.
		float pairW = floorf((ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) * 0.5f);
		if(ImGui::Button(_("Browse models"), ImVec2(pairW, 0))){
			showBrowserWindow = true;
			gBrowserDiscoveryFocusPending = true;
			// Docked browser panels stay below floating windows. Move this
			// window out of the browser's way before handing input to it.
			// A browser not open yet will dock in the right-hand column.
			ImGuiWindow *browser = ImGui::FindWindowByName(LI(ICON_FA_MAGNIFYING_GLASS, "Asset Browser"));
			bool browserShown = browser && browser->WasActive;
			ImRect area = uiPanelWorkArea();
			float browserLeft = browserShown ? browser->Pos.x : area.Max.x - area.GetWidth() * 0.3f;
			float browserRight = browserShown ? browser->Pos.x + browser->Size.x : area.Max.x;
			ImVec2 pos = ImGui::GetWindowPos(), size = ImGui::GetWindowSize();
			if(browserAlongBottom){
				// Along the bottom: up to the top, where its height stops above it.
				pos.y = workArea.Min.y + uiPanelGap();
				ImGui::SetWindowPos(pos);
			}else if(pos.x < browserRight && pos.x + size.x > browserLeft){
				pos.x = (browserLeft + browserRight)*0.5f < area.GetCenter().x ? area.Max.x - size.x - uiPanelGap() : area.Min.x + uiPanelGap();
				ImGui::SetWindowPos(pos);
			}
		}
		ImGui::SameLine();
		int model = GetSpawnObjectId();
		ObjectDef *modelDef = GetObjectDef(model);
		bool canAddModel = target && modelDef && !modelDef->m_isVehicle && !modelDef->m_isPed &&
			GetSpawnElementKind() == SAMP_ELEMENT_OBJECT;
		ImGui::BeginDisabled(!canAddModel);
		if(ImGui::Button(_("Add selected model"), ImVec2(-FLT_MIN, 0))){
			UndoBeginGroup();
			rw::Quat rotation = { 0.0f, 0.0f, 0.0f, 1.0f };
			ObjectInst *added = SpawnDocumentInstance(model, target->m_translation, rotation);
			if(added){
				bool attached = player ? AttachObjectToPlayer(added, GetAttachmentWorkspacePlayerSkin(), false) :
					AttachObjectInstance(added, target, settings.attachSyncRotation, settings.attachBone, &settings.attachScale, false);
				if(attached){
					ObjectPawnProperties properties = *GetObjectPawnProperties(added);
					properties.attachOffset = settings.attachOffset;
					properties.attachRotation = settings.attachRotation;
					if(playerTarget){
						properties.attachBone = settings.attachBone;
						properties.attachScale = settings.attachScale;
						properties.attachColor1 = settings.attachColor1;
						properties.attachColor2 = settings.attachColor2;
					}
					SetObjectPawnProperties(added, properties, false);
					UpdateObjectAttachments();
					ClearSelection();
					added->Select();
					UndoRecordPaste(&added, 1);
				}else{
					RestoreDocumentTransform(added, added->m_translation, added->m_rotation, true);
					Toast(TOAST_SPAWN, _("Could not attach to the selected target."));
				}
			}
			UndoEndGroup();
		}
		ImGui::EndDisabled();
		if(!canAddModel) ImGui::SetItemTooltip(_("Choose an object model in the browser first."));

		ImGui::BeginDisabled(candidates.empty());
		if(ImGui::Button(_("Attach selected objects"))){
			UndoBeginGroup();
			for(ObjectInst *selected : candidates){
				bool attached = player ? AttachObjectToPlayer(selected, GetAttachmentWorkspacePlayerSkin()) :
					AttachObjectInstance(selected, target, settings.attachSyncRotation, settings.attachBone, &settings.attachScale);
				if(attached && playerTarget){
					ObjectPawnProperties properties = *GetObjectPawnProperties(selected);
					properties.attachBone = settings.attachBone;
					properties.attachScale = settings.attachScale;
					properties.attachColor1 = settings.attachColor1;
					properties.attachColor2 = settings.attachColor2;
					SetObjectPawnProperties(selected, properties);
					if(player) RebaseObjectAttachment(selected);
				}else if(!attached)
					Toast(TOAST_SPAWN, _("Could not attach to the selected target."));
			}
			UndoEndGroup();
			UpdateObjectAttachments();
		}
		ImGui::SetItemTooltip(_("Select objects in the map, then attach them to this target without moving them."));
		ImGui::EndDisabled();
		ImGui::EndDisabled();
	}
	ImGui::End();
	if(!open) CloseAttachmentWorkspace();
}

static void
uiAttachmentTargetPickWindow(void)
{
	if(!AttachmentTargetPickActive())
		return;

	static const char *bones[] = {
		N_("Spine"), N_("Head"), N_("Left upper arm"), N_("Right upper arm"),
		N_("Left hand"), N_("Right hand"), N_("Left thigh"), N_("Right thigh"),
		N_("Left foot"), N_("Right foot"), N_("Right calf"), N_("Left calf"),
		N_("Left forearm"), N_("Right forearm"), N_("Left clavicle"),
		N_("Right clavicle"), N_("Neck"), N_("Jaw")
	};
	ImGui::SetNextWindowPos(ImVec2(24.0f, 96.0f), ImGuiCond_FirstUseEver);
	ImGui::SetNextWindowSize(ImVec2(300.0f, 0.0f), ImGuiCond_FirstUseEver);
	if(ImGui::Begin(LI(ICON_FA_LINK, "Attach to target###attachment_target_pick"), nil,
		ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings)){
		ImGui::TextWrapped(_("Click a ped, NPC, vehicle, or object in the viewport. Esc or right-click cancels."));
		int bone = 2;
		rw::V3d scale = { 1.0f, 1.0f, 1.0f };
		GetAttachmentTargetPickOptions(&bone, &scale);
		int boneIndex = bone - 1;
		bool changed = UiCombo(_("Bone"), &boneIndex, bones, 18);
		if(changed)
			bone = boneIndex + 1;
		ImGui::SetItemTooltip(_("Choose the ped bone. Its coloured axes are marked in the viewport."));
		if(UiDragFloat3(_("Scale"), &scale.x, 0.01f, 0.01f, 50.0f, "%.2f"))
			changed = true;
		ImGui::SetItemTooltip(_("Bone and scale apply to ped/NPC targets."));
		if(changed)
			SetAttachmentTargetPickOptions(bone, scale);
		if(ImGui::Button(_("Cancel target selection")))
			CancelAttachmentTargetPick();
	}
	ImGui::End();
}

static void
uiInstWindow(void)
{
	uiDefaultPanelLayout(PANEL_RIGHT_TOP);
	uiNextPanelSizeConstraints();
	ImGui::Begin(LI(ICON_FA_CIRCLE_INFO, "Object Info"), &showInstanceWindow);
	uiFitItemsToPanel();

	if(selection.first){
		int numSelected = 0;
		int numWorldChanged = 0;
		for(CPtrNode *sel = selection.first; sel; sel = sel->next){
			ObjectInst *selected = (ObjectInst*)sel->item;
			if(selected == nil || selected->m_isDeleted)
				continue;
			numSelected++;
			if(IsPawnWorldObject(selected) && PawnObjectNeedsExport(selected))
				numWorldChanged++;
		}

		ObjectInst *inst = (ObjectInst*)selection.first->item;
		ObjectDef *obj = GetObjectDef(inst->m_objectId);
		bool canEdit = IsPawnObjectEditable(inst);
		int kind = GetSampElementKind(inst);
		bool isObject = !inst->m_isVehicle && kind == SAMP_ELEMENT_OBJECT;
		const ObjectPawnProperties *properties = GetObjectPawnProperties(inst);
		// The header: its name, with its actions as icons at the right end;
		// what it is under it, in grey.
		bool kindSelectable = !isObject || inst->m_isVehicle;
		ImGui::SetWindowFontScale(1.12f);
		if(!isObject && !inst->m_isVehicle)
			ImGui::TextUnformatted(_(GetSampElementKindName(kind)));
		else if(properties->name[0])
			ImGui::Text("%s", properties->name);
		else
			ImGui::Text("%s", obj ? obj->m_name : "?");
		ImGui::SetWindowFontScale(1.0f);
		{
			float button = ImGui::GetFrameHeight();
			int buttons = kindSelectable ? 2 : 1;
			ImGui::SameLine(ImGui::GetWindowContentRegionMax().x - buttons*button - (buttons - 1)*ImGui::GetStyle().ItemSpacing.x);
			ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 0, 0, 0));
			if(kindSelectable){
				if(ImGui::Button(ICON_FA_ARROW_POINTER "##select_kind", ImVec2(button, 0))){
					ClearSelection();
					for(CPtrNode *p = instances.first; p; p = p->next){
						ObjectInst *other = (ObjectInst*)p->item;
						if(!other->m_isDeleted && uiSameElementKind(inst, other))
							other->Select();
					}
				}
				ImGui::SetItemTooltip(_("Select every %s in the map, to edit them together."),
					inst->m_isVehicle ? _("vehicle") : _(GetSampElementKindName(kind)));
				ImGui::SameLine();
			}
			ImGui::BeginDisabled(!canEdit);
			if(inst->m_isDeleted){
				if(ImGui::Button(ICON_FA_ROTATE_LEFT "##undelete", ImVec2(button, 0)))
					RestoreDeletedInstances({ inst });
				ImGui::SetItemTooltip("%s", _("Undelete"));
			}else{
				if(ImGui::Button(ICON_FA_TRASH "##delete", ImVec2(button, 0))){
					uiRunShortcut(SC_DELETE);	// the whole selection, undoably
					ImGui::EndDisabled();
					ImGui::PopStyleColor();
					ImGui::End();
					return;
				}
				ImGui::SetItemTooltip("%s (%s)", _("Delete"), ShortcutLabel(SC_DELETE));
			}
			ImGui::EndDisabled();
			ImGui::PopStyleColor();
		}
		// What it is, in grey, and how many more are selected.
		if(IsPawnWorldObject(inst)){
			ImGui::TextDisabled("%s %s", ICON_FA_GLOBE, properties->forceWorldReplacement ?
				_("Map object") : _("GTA world object"));
			ImGui::SetItemTooltip("%s", properties->forceWorldReplacement ?
				_("Keep the selected GTA objects in place. Saving removes the originals and recreates them as CreateObject or CreateDynamicObject, using the map's format.") :
				_("Unchanged world objects are not saved in the map. Once you move,\n"
				"rotate, retexture or delete one, the map removes the original with\n"
				"RemoveBuildingForPlayer and creates your version instead."));
			if(numSelected > 1) ImGui::SameLine();
		}
		if(numSelected > 1)
			ImGui::TextDisabled(_("(+%d more selected)"), numSelected - 1);
		if((isObject && numSelected > 1) || inst->m_isVehicle){
			if(IsPawnWorldObject(inst) || numSelected > 1) ImGui::SameLine();
			ImGui::TextDisabled(_("%s  model %d"), properties->name[0] && obj ? obj->m_name : "",
				inst->m_objectId);
		}
		// Converting is this object's one big step: beside what it is, or
		// under it when that line is full.
		ImGui::SameLine();
		float convertW = ImGui::CalcTextSize(_("Convert to Map Object")).x + ImGui::GetStyle().FramePadding.x*2.0f;
		bool wrapped = ImGui::GetContentRegionAvail().x < convertW;
		if(wrapped)
			ImGui::NewLine();
		if(!uiConvertWorldObjectAction(inst, false) && !wrapped)
			ImGui::NewLine();
		ImGui::Spacing();
		if(isObject && numSelected == 1){
			static int modelIdInstance = -1;
			static int modelIdInput;
			static int modelIdCurrent;
			static bool modelIdWasActive;
			static bool invalidModelId;
			if(modelIdInstance != inst->m_id){
				modelIdInstance = inst->m_id;
				modelIdInput = PawnModelId(inst->m_objectId);
				modelIdCurrent = inst->m_objectId;
				modelIdWasActive = false;
				invalidModelId = false;
			}else if(modelIdCurrent != inst->m_objectId && !modelIdWasActive){
				modelIdInput = PawnModelId(inst->m_objectId);
				modelIdCurrent = inst->m_objectId;
				invalidModelId = false;
			}
			bool canChangeModel = canEdit && CanChangeInstanceModelId(inst);
			if(!canChangeModel)
				ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - ImGui::GetFrameHeight() - ImGui::GetStyle().ItemSpacing.x);
			ImGui::BeginDisabled(!canChangeModel);
			bool submitted = UiInputInt(_("Model ID"), &modelIdInput, 0, 0,
				ImGuiInputTextFlags_EnterReturnsTrue);
			ImGui::EndDisabled();
			ImGui::SetItemTooltip("%s\n%s", _("Model ID"),
				_("Type a model ID and press Enter to swap the model. Custom models use their negative Pawn IDs."));
			if(submitted){
				if(canChangeModel && ChangeInstanceModelId(inst, EditorModelId(modelIdInput))){
					invalidModelId = false;
					modelIdInput = PawnModelId(inst->m_objectId);
					modelIdCurrent = inst->m_objectId;
				}else{
					invalidModelId = true;
					modelIdInput = PawnModelId(inst->m_objectId);
				}
			}
			modelIdWasActive = ImGui::IsItemActive() || ImGui::IsItemFocused();
			if(!canChangeModel){
				// A lock beside the field says why it is read-only, without a paragraph.
				ImGui::SameLine();
				ImGui::TextDisabled(ICON_FA_LOCK);
				ImGui::SetItemTooltip("%s", _("Model IDs can't be changed for objects linked to an LOD or outside the active map."));
			}
			else if(invalidModelId)
				ImGui::TextColored(UiSemanticColor(UI_COLOR_ERROR), _("Unknown model"));
		}
		uiReplayParticlesAction(inst, false);
		if(numWorldChanged > 0 && numSelected > 1)
			ImGui::TextDisabled(_("%d selected world object(s) will be replaced in the map."), numWorldChanged);
		ImGui::Spacing();

		// The same order for every kind: what it is called, what it is,
		// where it is, then the rarely used parts, closed unless in use.
		ImGui::BeginDisabled(!canEdit);
		uiBatchEditHeader(inst);
		ImGui::EndDisabled();
		uiObjectProperties(inst, UI_PROPS_VARIABLE);
		if(inst->m_isVehicle){
			if(uiInspectorSection(L("Vehicle"), ImGuiTreeNodeFlags_DefaultOpen, ICON_FA_GAMEPAD)){
				std::vector<ObjectInst*> selected;
				uiSelectedInstances(selected);
				uiVehicleSettings(inst, selected, gBatchEditSelection && selected.size() > 1, canEdit);
				ImGui::BeginDisabled(!canEdit);
				uiVehicleTowedBy(inst);
				ImGui::EndDisabled();
			}
		}else if(!isObject){
			// Its own ID: a field may have the kind's name (a sound's Sound).
			char header[64];
			snprintf(header, sizeof(header), "%s###element", _(GetSampElementKindName(kind)));
			if(uiInspectorSection(header, ImGuiTreeNodeFlags_DefaultOpen, ICON_FA_SLIDERS))
				uiObjectProperties(inst, UI_PROPS_ELEMENT);
		}
		if(uiInspectorSection(uiRotationMode(inst) == UI_ROTATION_FULL ? _("Position & Rotation###where") :
		   _("Position###where"), ImGuiTreeNodeFlags_DefaultOpen, ICON_FA_ARROWS_UP_DOWN_LEFT_RIGHT))
			uiInstInfo(inst);
		if(!inst->m_isVehicle && uiHasWorldSettings(kind) &&
		   uiInspectorSection(kind == SAMP_ELEMENT_NPC || kind == SAMP_ELEMENT_SOUND ? _("World###world") :
		   _("World & Streaming###world"), 0, ICON_FA_GLOBE))
			uiObjectProperties(inst, UI_PROPS_WORLD);
		// Asked for again from here on: an edit in a section above replaces them.
		// Open only for an object that is attached (or carried by a player).
		if(isObject && uiInspectorSection(L("Attachment"), GetObjectPawnProperties(inst)->attachParent != -1 || IsPlayerAttachedObject(inst) ?
		   ImGuiTreeNodeFlags_DefaultOpen : 0, ICON_FA_LINK))
			uiObjectProperties(inst, UI_PROPS_ATTACH);
		if(isObject && !IsPlayerAttachedObject(inst) && GetObjectPawnProperties(inst)->attachParent == -1 &&
		   uiInspectorSection(L("Movement"), GetObjectPawnProperties(inst)->moveEnabled ? ImGuiTreeNodeFlags_DefaultOpen : 0, ICON_FA_PLAY))
			uiObjectProperties(inst, UI_PROPS_MOVE);
		if(isObject && uiInspectorSection(L("Materials"),
		   HasObjectMaterialOverrides(inst) ? ImGuiTreeNodeFlags_DefaultOpen : 0, ICON_FA_PAINTBRUSH))
			uiMaterialInfo(inst);
		{
			char notesHeader[96];
			properties = GetObjectPawnProperties(inst);
			if(properties->group[0])
				snprintf(notesHeader, sizeof(notesHeader), _("Group: %s###notes"), properties->group);
			else
				snprintf(notesHeader, sizeof(notesHeader), _("Group & Note###notes"));
			if(uiInspectorSection(notesHeader, 0, ICON_FA_LAYER_GROUP))
				uiObjectProperties(inst, UI_PROPS_NOTES);
		}
		if((isObject || inst->m_isVehicle) && uiInspectorSection(L("Model Details"), 0, ICON_FA_CUBE)){
			uiObjInfo(obj);
			char exportDir[1024];
			bool haveExportDir = GetHaumeaDataPath(exportDir, sizeof(exportDir), "dff-txd-exports");
			float exportWidth = floorf((ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) * 0.5f);
			if(ImGui::Button(_("Export DFF"), ImVec2(exportWidth, 0))){
				int failed = 0;
				int exported = haveExportDir ? ExportSelectedDffs(exportDir, &failed) : 0;
				if(haveExportDir && (exported > 0 || failed == 0))
					Toast(TOAST_SAVE, failed > 0 ? _("Exported %d DFF(s) to %s (some skipped)") :
					      _("Exported %d DFF(s) to %s"), exported, exportDir);
				else
					Toast(TOAST_SAVE, _("Failed to export DFF(s)"));
			}
			ImGui::SameLine();
			if(ImGui::Button(_("Export TXD"), ImVec2(exportWidth, 0))){
				int failed = 0;
				int exported = haveExportDir ? ExportSelectedTxds(exportDir, &failed) : 0;
				if(haveExportDir && (exported > 0 || failed == 0))
					Toast(TOAST_SAVE, failed > 0 ? _("Exported %d TXD(s) to %s (some skipped)") :
					      _("Exported %d TXD(s) to %s"), exported, exportDir);
				else
					Toast(TOAST_SAVE, _("Failed to export TXD(s)"));
			}
			ImGui::SetItemTooltip(_("Copies the selected models' files to %s"), exportDir);
		}
	}else{
		// Nothing selected: say how to select, offer the next steps, and
		// use the space for the objects placed most recently.
		ImGui::TextUnformatted(_("Nothing selected"));
		ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
		ImGui::TextWrapped(_("Click an object in the world to edit it. Shift+drag selects several."));
		ImGui::PopStyleColor();
		ImGui::Spacing();
		if(ImGui::Button(TI(ICON_FA_MAGNIFYING_GLASS, "Browse")))
			showBrowserWindow = true;
		ImGui::SetItemTooltip(_("Asset Browser (%s): pick something to place."), uiKey(SC_WINDOW_BROWSER));
		ImGui::Spacing();

		if(SAPaths::selectedNode && SAPaths::HasInfoToShow()){
			if(gSaNodeJustSelected)
				ImGui::SetNextItemOpen(true);
			if(uiInspectorSection(_("NPC node (NODES*.DAT)###sanode")))
				SAPaths::DrawInfoPanel();
		}

	}
		ImGui::End();
}

// Helper: check if category index is or is a child of parent
static bool isCategoryOrChild(int cat, int parent);

// Which shelf a model belongs on: skins, vehicles and particles each have
// their own. Particles are still objects in the map (CreateObject).
static int
browserKindOf(const ObjectDef *obj)
{
	if(obj->m_isPed) return BROWSER_KIND_SKINS;
	if(obj->m_isVehicle) return BROWSER_KIND_VEHICLES;
	if(GetObjectCategory(obj->m_id) == CAT_SAMP_EFFECTS) return BROWSER_KIND_PARTICLES;
	return BROWSER_KIND_OBJECTS;
}

// The categories a shelf offers in its drop-down.
static bool
browserKindHasCategory(int kind, int cat)
{
	bool vehicle = isCategoryOrChild(cat, CAT_VEHICLES_ROOT);
	if(kind == BROWSER_KIND_VEHICLES) return vehicle && cat != CAT_VEHICLES_ROOT;
	if(kind == BROWSER_KIND_SKINS || kind == BROWSER_KIND_PARTICLES) return false;
	return !vehicle && cat != CAT_PEOPLE && cat != CAT_SAMP_EFFECTS;
}

static bool
isCategoryOrChild(int cat, int parent)
{
	if(cat == parent) return true;
	// Check if cat's parent chain leads to parent
	if(cat >= 0 && cat < NUM_OBJ_CATEGORIES){
		int p = objCategories[cat].parent;
		if(p == parent) return true;
		// Only 2 levels deep max
		if(p >= 0 && objCategories[p].parent == parent) return true;
	}
	return false;
}

// Helper: build indented category name for dropdown
static void
buildCategoryLabel(int idx, char *buf, int bufsize)
{
	int depth = 0;
	if(objCategories[idx].parent >= 0){
		depth = 1;
		if(objCategories[objCategories[idx].parent].parent >= 0)
			depth = 2;
	}
	char prefix[16] = "";
	for(int d = 0; d < depth; d++) strcat(prefix, "  ");
	snprintf(buf, bufsize, "%s%s", prefix, _(objCategories[idx].name));
}

static void
selectBrowserObject(int i)
{
	SetSpawnObjectId(i);
	RequestObject(i);
	int lodId = GetLodForObject(i);
	if(lodId >= 0) RequestObject(lodId);
}

static int
findObjectInFilteredList(int *filtered, int numFiltered, int objectId)
{
	for(int row = 0; row < numFiltered; row++)
		if(filtered[row] == objectId)
			return row;
	return -1;
}

static void
uiObjectFavouritePopup(int objectId)
{
	if(ImGui::BeginPopupContextItem()){
		ObjectDef *def = GetObjectDef(objectId);
		ImGui::TextDisabled("%s  %d", def ? def->m_name : "?", PawnModelId(objectId));
		ImGui::Separator();
		bool favourite = IsFavourite(objectId);
		if(uiMenuItem(ICON_FA_STAR, favourite ? L("Remove from Favourites") : L("Add to Favourites")))
			ToggleFavourite(objectId);
		if(uiMenuItem(ICON_FA_COPY, L("Copy Model ID"))){
			char id[16];
			snprintf(id, sizeof(id), "%d", PawnModelId(objectId));
			SetEditorClipboardText(id);
			Toast(TOAST_COPY_PASTE, _("Copied model ID %s"), id);
		}
		ImGui::Separator();
		if(uiMenuItem(ICON_FA_MAGNIFYING_GLASS, L("Find Instances"))) uiOpenObjectDiscovery(objectId, false);
		ImGui::SetItemTooltip("%s", _("Every place the game and this map use this model."));
		if(uiMenuItem(nil, L("Find Similar Models"))) uiOpenObjectDiscovery(objectId, true);
		ImGui::EndPopup();
	}
}

ImVec2
UiFillRest(float minHeight)
{
	return ImVec2(0, max(ImGui::GetContentRegionAvail().y, minHeight));
}

float
UiListMinHeight(void)
{
	return ImGui::GetFrameHeightWithSpacing() * 4.0f;
}

void
UiSameLineIfFits(float width)
{
	ImGui::SameLine();
	if(ImGui::GetContentRegionAvail().x < width)
		ImGui::NewLine();
}

void
UiElidedText(const char *text, float maxWidth)
{
	ImVec2 size = ImGui::CalcTextSize(text);
	maxWidth = max(maxWidth, ImGui::GetFontSize());
	if(size.x <= maxWidth){
		ImGui::TextUnformatted(text);
		return;
	}
	ImVec2 pos = ImGui::GetCursorScreenPos();
	ImVec2 end(pos.x + maxWidth, pos.y + size.y);
	ImGui::Dummy(ImVec2(maxWidth, size.y));
	ImGui::RenderTextEllipsis(ImGui::GetWindowDrawList(), pos, end, end.x, text, nil, &size);
	ImGui::SetItemTooltip("%s", text);
}

// Shared object list renderer with clipper
static void
uiObjectList(int *filtered, int numFiltered, int selId)
{
	ImGui::BeginChild("##ObjList", UiFillRest(UiListMinHeight()), true);

	int scrollToRow = -1;
	bool listFocused = ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows);
	bool textInputActive = ImGui::GetIO().WantTextInput;
	if(listFocused && !textInputActive && numFiltered > 0){
		int selectedRow = findObjectInFilteredList(filtered, numFiltered, selId);
		if(ImGui::IsKeyPressed(ImGuiKey_DownArrow, true)){
			int nextRow = selectedRow < 0 ? 0 : min(selectedRow + 1, numFiltered - 1);
			selectBrowserObject(filtered[nextRow]);
			selId = filtered[nextRow];
			scrollToRow = nextRow;
		}else if(ImGui::IsKeyPressed(ImGuiKey_UpArrow, true)){
			int nextRow = selectedRow < 0 ? numFiltered - 1 : max(selectedRow - 1, 0);
			selectBrowserObject(filtered[nextRow]);
			selId = filtered[nextRow];
			scrollToRow = nextRow;
		}
	}

	if(scrollToRow >= 0){
		float itemHeight = ImGui::GetTextLineHeightWithSpacing();
		float targetMin = scrollToRow * itemHeight;
		float targetMax = targetMin + itemHeight;
		float scrollY = ImGui::GetScrollY();
		float visibleMax = scrollY + ImGui::GetWindowHeight();
		if(targetMin < scrollY)
			ImGui::SetScrollY(targetMin);
		else if(targetMax > visibleMax)
			ImGui::SetScrollY(targetMax - ImGui::GetWindowHeight());
	}

	ImGuiListClipper clipper;
	clipper.Begin(numFiltered);
	static char buf[256];
	while(clipper.Step()){
		for(int row = clipper.DisplayStart; row < clipper.DisplayEnd; row++){
			int i = filtered[row];
			ObjectDef *obj = GetObjectDef(i);
			bool isSelected = (i == selId);
			sprintf(buf, "%5d  %s", PawnModelId(obj->m_id), obj->m_name);

			ImGui::PushID(i);
			if(ImGui::Selectable(buf, isSelected))
				selectBrowserObject(i);
			uiObjectFavouritePopup(i);
			ImGui::PopID();
		}
	}
	ImGui::EndChild();
}

// Tile grids size from the UI font so they follow the UI scale, and stretch
// to fill the panel width.
struct TileGridLayout
{
	int columns;
	float tileW, tileH, rowH;
	float pad, imageSide;
};

static TileGridLayout
uiTileGridLayout(void)
{
	TileGridLayout layout;
	float font = ImGui::GetFontSize();
	float spacing = ImGui::GetStyle().ItemSpacing.x;
	// Room for the scrollbar whether it shows or not: sizing the tiles to the
	// width without it made a full grid overflow, the scrollbar come, the tiles
	// shrink, the scrollbar go, and so on every frame (the browser flickered).
	float availW = ImGui::GetContentRegionAvail().x;
	if(!ImGui::GetCurrentWindow()->ScrollbarY)
		availW -= ImGui::GetStyle().ScrollbarSize;
	float minTile = font * gBrowserTileSize;
	layout.columns = max(availW >= font * 12.0f ? 2 : 1, (int)((availW + spacing) / (minTile + spacing)));
	layout.tileW = floorf((availW - spacing * (layout.columns - 1)) / layout.columns);
	layout.pad = floorf(font * 0.3f);
	layout.imageSide = layout.tileW - layout.pad * 2.0f;
	layout.tileH = layout.pad * 3.0f + layout.imageSide + ImGui::GetTextLineHeight();
	layout.rowH = layout.tileH + ImGui::GetStyle().ItemSpacing.y;
	return layout;
}

// One clickable tile: a thumbnail with an optional corner badge and a
// single-line title that ends in "..." when it does not fit.
static bool
uiAssetTile(const TileGridLayout &layout, rw::Texture *thumb, const char *badge,
	const char *title, bool selected)
{
	bool clicked = ImGui::InvisibleButton("##tile", ImVec2(layout.tileW, layout.tileH));
	bool hovered = ImGui::IsItemHovered();
	ImDrawList *drawList = ImGui::GetWindowDrawList();
	ImVec2 min = ImGui::GetItemRectMin();
	ImVec2 max = ImGui::GetItemRectMax();
	float rounding = ImGui::GetFontSize() * 0.3f;

	if(selected)
		drawList->AddRectFilled(min, max, ImGui::GetColorU32(ImGuiCol_Header), rounding);
	else
		drawList->AddRectFilled(min, max, ImGui::GetColorU32(hovered ? ImGuiCol_FrameBgHovered : ImGuiCol_FrameBg), rounding);

	ImVec2 imageMin(min.x + layout.pad, min.y + layout.pad);
	ImVec2 imageMax(imageMin.x + layout.imageSide, imageMin.y + layout.imageSide);
	if(thumb && thumb->raster)
		drawList->AddImageRounded((void*)(intptr_t)thumb, imageMin, imageMax,
			ImVec2(0, 1), ImVec2(1, 0), IM_COL32_WHITE, rounding);
	else{
		drawList->AddRectFilled(imageMin, imageMax, ImGui::GetColorU32(ImGuiCol_FrameBg), rounding);
		const char *loading = "...";
		ImVec2 size = ImGui::CalcTextSize(loading);
		drawList->AddText(ImVec2((imageMin.x + imageMax.x - size.x) * 0.5f,
			(imageMin.y + imageMax.y - size.y) * 0.5f),
			ImGui::GetColorU32(ImGuiCol_TextDisabled), loading);
	}

	if(badge && badge[0] && (hovered || selected)){
		ImVec2 size = ImGui::CalcTextSize(badge);
		float inset = layout.pad * 0.6f;
		ImVec2 badgeMin(imageMin.x + inset, imageMin.y + inset);
		ImVec2 badgeMax(badgeMin.x + size.x + layout.pad * 1.4f, badgeMin.y + size.y + layout.pad * 0.4f);
		drawList->AddRectFilled(badgeMin, badgeMax, IM_COL32(0, 0, 0, 150), rounding * 0.6f);
		drawList->AddText(ImVec2(badgeMin.x + layout.pad * 0.7f, badgeMin.y + layout.pad * 0.2f),
			IM_COL32(235, 235, 235, 255), badge);
	}

	ImVec2 titleMin(min.x + layout.pad, imageMax.y + layout.pad);
	ImVec2 titleMax(max.x - layout.pad, titleMin.y + ImGui::GetTextLineHeight());
	ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(
		selected || hovered ? ImGuiCol_Text : ImGuiCol_TextDisabled));
	ImGui::RenderTextEllipsis(drawList, titleMin, titleMax, titleMax.x, title, nil, nil);
	ImGui::PopStyleColor();

	if(selected)
		drawList->AddRect(min, max, ImGui::GetColorU32(ImGuiCol_CheckMark), rounding, 0, 2.0f);
	return clicked;
}

static void
uiObjectGrid(int *filtered, int numFiltered, int selId)
{
	ImGui::BeginChild("##ObjGrid", UiFillRest(uiTileGridLayout().tileH), false);
	TileGridLayout layout = uiTileGridLayout();
	int rows = (numFiltered + layout.columns - 1) / layout.columns;

	ImGuiListClipper clipper;
	clipper.Begin(rows, layout.rowH);
	while(clipper.Step()){
		for(int row = clipper.DisplayStart; row < clipper.DisplayEnd; row++){
			for(int col = 0; col < layout.columns; col++){
				int filteredRow = row * layout.columns + col;
				if(filteredRow >= numFiltered)
					break;
				int i = filtered[filteredRow];
				ObjectDef *obj = GetObjectDef(i);
				if(obj == nil)
					continue;
				if(col > 0)
					ImGui::SameLine();
				ImGui::PushID(i);
				char badge[16];
				snprintf(badge, sizeof(badge), "%d", obj->m_id);
				if(uiAssetTile(layout, GetObjectThumbnailTexture(i), badge, obj->m_name, i == selId))
					selectBrowserObject(i);
				if(ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)){
					// Double-click starts placing it.
					if(gBrushMode) ExitBrushMode();
					if(gPrefabPlaceMode) ExitPrefabPlaceMode();
					gPlaceMode = true;
				}
				uiObjectFavouritePopup(i);
				if(ImGui::IsItemHovered())
					ImGui::SetItemTooltip(_("%d  %s\nDouble-click to place"), PawnModelId(obj->m_id), obj->m_name);
				ImGui::PopID();
			}
		}
	}
	ImGui::EndChild();
}

static void
uiObjectResults(int *filtered, int numFiltered, int selId)
{
	if(gBrowserThumbnailView)
		uiObjectGrid(filtered, numFiltered, selId);
	else
		uiObjectList(filtered, numFiltered, selId);
}

static void
getPrefabDisplayName(const char *file, char *buf, size_t bufSize)
{
	snprintf(buf, bufSize, "%s", file ? file : "");
	size_t len = strlen(buf);
	if(len > 7 && strcmp(buf + len - 7, ".haumea") == 0)
		buf[len - 7] = '\0';
}

static void
uiCenteredSquarePreview(rw::Texture *texture, float maxFontHeights)
{
	if(texture == nil || texture->raster == nil)
		return;

	float availableWidth = ImGui::GetContentRegionAvail().x;
	float previewSize = min(availableWidth, ImGui::GetFontSize() * maxFontHeights);
	if(previewSize <= 0.0f)
		return;

	float cursorX = ImGui::GetCursorPosX();
	if(availableWidth > previewSize)
		ImGui::SetCursorPosX(cursorX + (availableWidth - previewSize) * 0.5f);
	ImGui::Image((void*)(intptr_t)texture, ImVec2(previewSize, previewSize),
		ImVec2(0, 1), ImVec2(1, 0));
}

// ---- The prefab library ----
// Prefabs from Haumea's config folder (Mine), the workspace server's
// prefabs/ (Workspace), the starter set shipped with the editor (Starter) and
// the old game-folder location, with their subfolders.


static bool
uiIsDirectory(const std::string &path)
{
	struct stat st;
	return stat(path.c_str(), &st) == 0 && (st.st_mode & S_IFMT) == S_IFDIR;
}

static void
uiScanPrefabFolder(const std::string &dir, const std::string &folder, int depth)
{
	std::vector<std::string> names;
#ifdef _WIN32
	WIN32_FIND_DATAA fd;
	HANDLE h = FindFirstFileA((dir + "\\*").c_str(), &fd);
	if(h != INVALID_HANDLE_VALUE){
		do names.push_back(fd.cFileName); while(FindNextFileA(h, &fd));
		FindClose(h);
	}
#else
	DIR *d = opendir(dir.c_str());
	if(d){
		while(struct dirent *e = readdir(d))
			names.push_back(e->d_name);
		closedir(d);
	}
#endif
	std::sort(names.begin(), names.end());
	for(const std::string &name : names){
		if(name.empty() || name[0] == '.')
			continue;
		std::string path = dir + "/" + name;
		if(uiIsDirectory(path)){
			if(depth < 4)
				uiScanPrefabFolder(path, folder + "/" + name, depth + 1);
		}else if(name.size() > 7 && name.compare(name.size() - 7, 7, ".haumea") == 0){
			PrefabListing prefab;
			prefab.path = path;
			prefab.name = name.substr(0, name.size() - 7);
			prefab.folder = folder;
			if(ReadPrefabInfo(path.c_str(), &prefab.info))
				gBrowserPrefabs.push_back(prefab);
		}
	}
}

// The starter prefabs: next to the editor in a release, in the source tree
// (tools/haumea/prefabs) when it runs from bin/<platform>/Release.
static std::string
uiStarterPrefabDir(void)
{
	char root[1024];
	if(!GetEditorRootDirectory(root, sizeof(root)))
		return "";
	std::string bundled = std::string(root) + "/prefabs";
	if(uiIsDirectory(bundled))
		return bundled;
	std::string source = std::string(root) + "/../../../tools/haumea/prefabs";
	return uiIsDirectory(source) ? source : "";
}

static void
refreshBrowserPrefabList(void)
{
	std::string selected = gBrowserSelectedPrefab >= 0 && gBrowserSelectedPrefab < (int)gBrowserPrefabs.size() ?
		gBrowserPrefabs[gBrowserSelectedPrefab].path : "";
	gBrowserPrefabs.clear();
	char prefabDir[512];
	if(GetHaumeaDataPath(prefabDir, sizeof(prefabDir), "prefabs"))
		uiScanPrefabFolder(prefabDir, "Mine", 0);
	if(GetWorkspaceDir()[0])
		uiScanPrefabFolder(WorkspacePath("prefabs"), "Workspace", 0);
	std::string starter = uiStarterPrefabDir();
	if(!starter.empty())
		uiScanPrefabFolder(starter, "Starter", 0);
	// Reviewed ones from other people, as last fetched (Get community prefabs).
	std::string community = CommunityPrefabsDir();
	if(!community.empty() && uiIsDirectory(community + "/files"))
		uiScanPrefabFolder(community + "/files", "Community", 0);
	// Where prefabs used to live, before the config folder.
	if(GetGameDir()[0] && uiIsDirectory(GamePath("prefabs")))
		uiScanPrefabFolder(GamePath("prefabs"), "Game folder", 0);
	gBrowserSelectedPrefab = -1;
	for(size_t i = 0; i < gBrowserPrefabs.size(); i++)
		if(gBrowserPrefabs[i].path == selected)
			gBrowserSelectedPrefab = (int)i;
	gBrowserPrefabListDirty = false;
}

void
ListPrefabs(std::vector<PrefabListing> &out)
{
	refreshBrowserPrefabList();
	out = gBrowserPrefabs;
}

std::string
PrefabSaveDir(bool workspace, const char *folder)
{
	std::string dir;
	char base[512];
	if(workspace)
		dir = GetWorkspaceDir()[0] ? WorkspacePath("prefabs") : "";
	else if(GetHaumeaDataPath(base, sizeof(base), "prefabs"))
		dir = base;
	if(!dir.empty() && folder && folder[0])
		dir += std::string("/") + folder;
	return dir;
}

static void
importBrowserPrefab(int prefabIndex)
{
	if(prefabIndex < 0 || prefabIndex >= (int)gBrowserPrefabs.size())
		return;
	if(gPlaceMode) SpawnExitPlaceMode();
	if(gBrushMode) ExitBrushMode();
	EnterPrefabPlaceMode(gBrowserPrefabs[prefabIndex].path.c_str());
	Toast(TOAST_SPAWN, _("Click to place. Q/E or the wheel turn it, Esc stops."));
}

static void
uiPrefabTooltip(const PrefabListing &prefab)
{
	if(prefab.info.tags.empty())
		ImGui::SetItemTooltip(_("%s\n%d instance(s), %d SA-MP element(s), %d vehicle(s)\n%s\nDouble-click to place"),
			prefab.name.c_str(), prefab.info.instances, prefab.info.elements, prefab.info.vehicles,
			prefab.path.c_str());
	else
		ImGui::SetItemTooltip(_("%s\n%d instance(s), %d SA-MP element(s), %d vehicle(s)\nTags: %s\n%s\nDouble-click to place"),
			prefab.name.c_str(), prefab.info.instances, prefab.info.elements, prefab.info.vehicles,
			prefab.info.tags.c_str(), prefab.path.c_str());
}

static void
uiPrefabList(int *filtered, int numFiltered)
{
	ImGui::BeginChild("##PrefabList", UiFillRest(UiListMinHeight()), true);
	// Wide (docked along the bottom): the names flow into columns, so a
	// short panel still shows most of them.
	float spacing = ImGui::GetStyle().ItemSpacing.x;
	int columns = std::max(1, (int)((ImGui::GetContentRegionAvail().x + spacing) / (ImGui::GetFontSize() * 18.0f)));
	float colW = floorf((ImGui::GetContentRegionAvail().x - spacing * (columns - 1)) / columns);
	int rows = (numFiltered + columns - 1) / columns;
	ImGuiListClipper clipper;
	clipper.Begin(rows);
	while(clipper.Step()){
		for(int row = clipper.DisplayStart; row < clipper.DisplayEnd; row++){
			for(int col = 0; col < columns; col++){
				int at = row * columns + col;
				if(at >= numFiltered)
					break;
				int i = filtered[at];
				const PrefabListing &prefab = gBrowserPrefabs[i];
				if(col > 0)
					ImGui::SameLine();
				ImGui::PushID(i);
				char label[320];
				snprintf(label, sizeof(label), "%s  (%d)", prefab.name.c_str(), prefab.info.instances);
				if(ImGui::Selectable(label, gBrowserSelectedPrefab == i, 0, ImVec2(columns > 1 ? colW : 0.0f, 0.0f)))
					gBrowserSelectedPrefab = i;
				if(ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
					importBrowserPrefab(i);
				uiPrefabTooltip(prefab);
				ImGui::PopID();
			}
		}
	}
	ImGui::EndChild();
}

static void
uiPrefabGrid(int *filtered, int numFiltered)
{
	ImGui::BeginChild("##PrefabGrid", UiFillRest(uiTileGridLayout().tileH), false);
	TileGridLayout layout = uiTileGridLayout();
	int rows = (numFiltered + layout.columns - 1) / layout.columns;

	ImGuiListClipper clipper;
	clipper.Begin(rows, layout.rowH);
	while(clipper.Step()){
		for(int row = clipper.DisplayStart; row < clipper.DisplayEnd; row++){
			for(int col = 0; col < layout.columns; col++){
				int filteredRow = row * layout.columns + col;
				if(filteredRow >= numFiltered)
					break;
				int i = filtered[filteredRow];
				const PrefabListing &prefab = gBrowserPrefabs[i];
				if(col > 0)
					ImGui::SameLine();
				ImGui::PushID(i);
				char badge[16];
				snprintf(badge, sizeof(badge), "%d", prefab.info.instances);
				if(uiAssetTile(layout, GetPrefabThumbnailTexture(prefab.path.c_str()), badge, prefab.name.c_str(),
					i == gBrowserSelectedPrefab))
					gBrowserSelectedPrefab = i;
				if(ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
					importBrowserPrefab(i);
				uiPrefabTooltip(prefab);
				ImGui::PopID();
			}
		}
	}
	ImGui::EndChild();
}

static void
uiPrefabResults(int *filtered, int numFiltered)
{
	if(gBrowserThumbnailView)
		uiPrefabGrid(filtered, numFiltered);
	else
		uiPrefabList(filtered, numFiltered);
}

// The folders as a small tree, each with how many prefabs it holds.
static void
uiPrefabFolders(void)
{
	std::map<std::string, int> counts;	// a folder counts its subfolders' prefabs too
	for(const PrefabListing &prefab : gBrowserPrefabs){
		std::string folder = prefab.folder;
		while(true){
			counts[folder]++;
			size_t slash = folder.rfind('/');
			if(slash == std::string::npos)
				break;
			folder.resize(slash);
		}
	}
	char label[320];
	snprintf(label, sizeof(label), _("All (%d)"), (int)gBrowserPrefabs.size());
	if(ImGui::Selectable(label, gBrowserPrefabFolder.empty()))
		gBrowserPrefabFolder.clear();
	for(auto &c : counts){
		int depth = (int)std::count(c.first.begin(), c.first.end(), '/');
		size_t slash = c.first.rfind('/');
		std::string name = slash == std::string::npos ? c.first : c.first.substr(slash + 1);
		ImGui::Indent(ImGui::GetFontSize() * (depth + 1));
		snprintf(label, sizeof(label), "%s %s (%d)##%s", ICON_FA_FOLDER_OPEN, name.c_str(), c.second, c.first.c_str());
		if(ImGui::Selectable(label, gBrowserPrefabFolder == c.first))
			gBrowserPrefabFolder = c.first;
		ImGui::Unindent(ImGui::GetFontSize() * (depth + 1));
	}
}

static void
uiBrowserPrefabsTab(void)
{
	if(gBrowserPrefabListDirty)
		refreshBrowserPrefabList();

	float refreshWidth = ImGui::CalcTextSize(ICON_FA_ROTATE).x + ImGui::GetStyle().FramePadding.x * 2.0f;
	ImGui::SetNextItemWidth(-(refreshWidth + ImGui::GetStyle().ItemSpacing.x));
	if(ImGui::InputTextWithHint("##search_prefabs", TI(ICON_FA_MAGNIFYING_GLASS, "Search names, tags and folders"),
	   gBrowserPrefabFilter.InputBuf, IM_ARRAYSIZE(gBrowserPrefabFilter.InputBuf)))
		gBrowserPrefabFilter.Build();
	ImGui::SameLine();
	if(ImGui::Button(ICON_FA_ROTATE "##refresh_prefabs"))
		refreshBrowserPrefabList();
	ImGui::SetItemTooltip(_("Read the prefab folders again."));

	// Other people's prefabs, reviewed before they are published.
	{
		if(CommunityPrefabsTakeChanged())
			refreshBrowserPrefabList();
		std::string message;
		int state = CommunityPrefabsState(&message);
		ImGui::BeginDisabled(state == COMMUNITY_RUNNING);
		if(ImGui::Button(state == COMMUNITY_RUNNING ? TI(ICON_FA_GLOBE, "Getting community prefabs...") :
		   TI(ICON_FA_GLOBE, "Get community prefabs"), ImVec2(-FLT_MIN, 0)))
			CommunityPrefabsRefresh();
		ImGui::EndDisabled();
		ImGui::SetItemTooltip("%s", _("Downloads the prefabs other mappers shared, after review, into the Community folder.\n"
			"Share yours from its details: Share with the community."));
		if(state == COMMUNITY_DONE)
			ImGui::TextDisabled(_("Community: %s"), message.c_str());
		else if(state == COMMUNITY_FAILED)
			ImGui::TextColored(UiSemanticColor(UI_COLOR_WARNING), _("Could not get community prefabs: %s"), message.c_str());
	}

	char foldersHeader[160];
	snprintf(foldersHeader, sizeof(foldersHeader), _("Folder: %s###prefabfolders"),
		gBrowserPrefabFolder.empty() ? _("all") : gBrowserPrefabFolder.c_str());
	if(UiSection(foldersHeader))
		uiPrefabFolders();

	// The picked prefab: a small picture with its name and what it holds,
	// then Place and how to place.
	auto details = [&](){
		if(!(gBrowserSelectedPrefab >= 0 && gBrowserSelectedPrefab < (int)gBrowserPrefabs.size()))
			return;
		{
			const PrefabListing &prefab = gBrowserPrefabs[gBrowserSelectedPrefab];
			// A small picture with its name and what it holds beside it; then
			// Place and how to place.
			rw::Texture *thumb = GetPrefabThumbnailTexture(prefab.path.c_str());
			float side = ImGui::GetFontSize() * 4.5f;
			if(thumb && thumb->raster)
				ImGui::Image((void*)(intptr_t)thumb, ImVec2(side, side), ImVec2(0, 1), ImVec2(1, 0));
			else
				ImGui::Dummy(ImVec2(side, side));
			ImGui::SameLine();
			ImGui::BeginGroup();
			UiElidedText(prefab.name.c_str(), ImGui::GetContentRegionAvail().x);
			ImGui::TextDisabled(_("%s, %d instance(s)"), prefab.folder.c_str(), prefab.info.instances);
			ImGui::SetItemTooltip(_("%d SA-MP element(s), %d vehicle(s)\n%s"), prefab.info.elements,
				prefab.info.vehicles, prefab.path.c_str());
			if(!prefab.info.tags.empty())
				ImGui::TextDisabled(_("Tags: %s"), prefab.info.tags.c_str());
			bool community = prefab.folder.compare(0, 9, "Community") == 0;
			if(community){
				std::string author = CommunityPrefabAuthor(prefab.path);
				if(!author.empty())
					ImGui::TextDisabled(_("By %s"), author.c_str());
			}
			ImGui::EndGroup();
			bool placing = gPrefabPlaceMode && prefab.path == GetPrefabPlacePath();
			ImVec4 fill = UiAccentFill();
			if(!placing){
				ImGui::PushStyleColor(ImGuiCol_Button, fill);
				ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(fill.x*1.12f, fill.y*1.12f, fill.z*1.12f, 1.0f));
				ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1, 1, 1, 1));
			}
			bool press = ImGui::Button(placing ? _("Stop placing") : TI(ICON_FA_PLUS, "Place"), ImVec2(-FLT_MIN, 0));
			if(!placing)
				ImGui::PopStyleColor(3);
			if(press){
				if(gPrefabPlaceMode)
					ExitPrefabPlaceMode();
				if(!placing)
					importBrowserPrefab(gBrowserSelectedPrefab);
			}
			ImGui::SetItemTooltip(_("Click in the world to place it. Q/E (or , and .) and the wheel turn it, Shift\n"
				"in smaller steps; Shift+click keeps placing; Esc stops."));
			char heading[24];
			snprintf(heading, sizeof(heading), "%.0f\xC2\xB0", fmodf(fmodf(gPrefabPlaceHeading, 360.0f) + 360.0f, 360.0f));
			UiInfoRow(_("Heading"), heading, _("The heading it is placed at."));
			UiCheckbox(_("Keep placing"), &gPrefabPlaceRepeat);
			ImGui::SetItemTooltip(_("Stay in placement after each click, as Shift+click does."));
			UiCheckbox(_("As a group"), &gPrefabPlaceAsGroup);
			ImGui::SetItemTooltip(_("Put what is placed in a group named after the prefab."));
			if(!community && prefab.folder.compare(0, 7, "Starter") != 0){
				if(ImGui::Button(TI(ICON_FA_GLOBE, "Share with the community..."), ImVec2(-FLT_MIN, 0))){
					std::string text, error;
					if(CommunityPrefabShareable(prefab.path, &text, &error)){
						gSharePrefabPath = prefab.path;
						gSharePrefabName = prefab.name;
						gSharePrefabTags = prefab.info.tags;
						gOpenSharePrefab = true;
					}else
						ToastFor(TOAST_SAVE, 6.0f, _("Can't share it: %s"), error.c_str());
				}
				ImGui::SetItemTooltip("%s", _("Sends it to the Haumea team for review; no account needed.\n"
					"Prefabs with custom models can't be shared: other people don't have them."));
			}
			ImGui::Spacing();
		}
	};
	bool hasPick = gBrowserSelectedPrefab >= 0 && gBrowserSelectedPrefab < (int)gBrowserPrefabs.size();
	// Wide (docked along the bottom): the list, with the pick beside it.
	bool side = hasPick && ImGui::GetContentRegionAvail().x > ImGui::GetFontSize() * 44.0f;
	float detailW = floorf(ImGui::GetFontSize() * 20.0f);
	if(side)
		ImGui::BeginChild("##prefab_list_col", ImVec2(ImGui::GetContentRegionAvail().x - detailW - ImGui::GetStyle().ItemSpacing.x, 0));
	else
		details();
	std::vector<int> filtered;
	for(int i = 0; i < (int)gBrowserPrefabs.size(); i++){
		const PrefabListing &prefab = gBrowserPrefabs[i];
		if(!gBrowserPrefabFolder.empty() && prefab.folder != gBrowserPrefabFolder &&
		   prefab.folder.compare(0, gBrowserPrefabFolder.size() + 1, gBrowserPrefabFolder + "/") != 0)
			continue;
		if(!gBrowserPrefabFilter.PassFilter(prefab.name.c_str()) && !gBrowserPrefabFilter.PassFilter(prefab.info.tags.c_str()) &&
		   !gBrowserPrefabFilter.PassFilter(prefab.folder.c_str()))
			continue;
		filtered.push_back(i);
	}
	ImGui::TextDisabled(_("Prefabs: %d"), (int)filtered.size());
	if(gBrowserPrefabs.empty())
		ImGui::TextDisabled(_("No prefabs yet: select objects and use File > Export > Selection as Prefab."));
	else if(!filtered.empty())
		uiPrefabResults(filtered.data(), (int)filtered.size());
	if(side){
		ImGui::EndChild();
		ImGui::SameLine();
		ImGui::BeginChild("##prefab_detail_col", ImVec2(0, 0));
		details();
		ImGui::EndChild();
	}
}

static void
uiOpenObjectDiscovery(int model, bool similar, const char *ids)
{
	showBrowserWindow = true;
	gBrowserDiscoveryFocusPending = true;
	selectBrowserObject(model);
	if(similar) BrowserFindSimilar(model);
	else if(ids) BrowserFindInstanceQuery(ids);
	else BrowserFindInstances(model);
}

// The picked model, along the panel's foot: its name and ID, the favourite
// star and more actions, then Keep placing and Place, the main action.
static float
uiBrowserFooterHeight(int selId)
{
	if(selId < 0 || GetObjectDef(selId) == nil)
		return 0.0f;
	bool twoRows = ImGui::GetContentRegionAvail().x < ImGui::GetFontSize() * 34.0f;
	return (ImGui::GetFrameHeight() + ImGui::GetStyle().ItemSpacing.y) * (twoRows ? 2.0f : 1.0f) + ImGui::GetStyle().ItemSpacing.y;
}

static void
uiBrowserSelectedObject(int selId)
{
	if(selId < 0)
		return;

	ObjectDef *sel = GetObjectDef(selId);
	if(sel == nil)
		return;

	// A hairline over it, the width of the panel.
	{
		ImVec2 p = ImGui::GetCursorScreenPos();
		ImGuiWindow *w = ImGui::GetCurrentWindow();
		ImGui::GetWindowDrawList()->AddLine(ImVec2(w->Pos.x, p.y), ImVec2(w->Pos.x + w->Size.x, p.y), ImGui::GetColorU32(ImGuiCol_Separator));
		ImGui::Dummy(ImVec2(0.0f, ImGui::GetStyle().ItemSpacing.y*0.5f));
	}
	float avail = ImGui::GetContentRegionAvail().x, fs = ImGui::GetFontSize();
	bool twoRows = avail < fs * 34.0f;
	float icon = ImGui::GetFrameHeight(), spacing = ImGui::GetStyle().ItemSpacing.x;
	float placeW = floorf(fs * 9.0f), keepW = floorf(fs * 9.5f);
	float right = twoRows ? icon*2.0f + spacing : icon*2.0f + spacing*3.0f + keepW + placeW;

	// The name in the bold face, the ID dim beside it.
	ImGui::AlignTextToFramePadding();
	char idText[32];
	snprintf(idText, sizeof(idText), _("ID %d"), PawnModelId(sel->m_id));
	float idW = ImGui::CalcTextSize(idText).x;
	if(gBoldFont) ImGui::PushFont(gBoldFont);
	UiElidedText(sel->m_name, std::max(fs, avail - right - idW - spacing*2.0f));
	if(gBoldFont) ImGui::PopFont();
	ImGui::SameLine();
	ImGui::TextDisabled("%s", idText);
	ImGui::SameLine(ImGui::GetWindowContentRegionMax().x - right + (twoRows ? 0.0f : 0.0f));
	bool favourite = IsFavourite(selId);
	ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 0, 0, 0));
	ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0, 0, 0, 0));
	if(favourite)
		ImGui::PushStyleColor(ImGuiCol_Text, UiSemanticColor(UI_COLOR_WARNING));
	if(ImGui::Button(ICON_FA_STAR "##favourite", ImVec2(icon, 0)))
		ToggleFavourite(selId);
	if(favourite)
		ImGui::PopStyleColor();
	ImGui::SetItemTooltip("%s", favourite ? _("Remove from Favourites") : _("Add to Favourites"));
	ImGui::SameLine();
	if(ImGui::Button(ICON_FA_GEAR "##object_actions", ImVec2(icon, 0)))
		ImGui::OpenPopup("##object_actions");
	ImGui::PopStyleColor(2);
	ImGui::SetItemTooltip(_("More actions"));
	if(ImGui::BeginPopup("##object_actions")){
		if(uiMenuItem(ICON_FA_PAINTBRUSH, gBrushMode ? L("Stop Brush") : L("Brush with This Object"), nil, gBrushMode)){
			if(gBrushMode) ExitBrushMode();
			else EnterBrushMode(selId);
		}
		ImGui::Separator();
		if(uiMenuItem(ICON_FA_MAGNIFYING_GLASS, L("Find Instances"))){
			const char *ids = !BrowserDiscoveryActive() && gBrowserActiveTab == BROWSER_TAB_CATEGORIES &&
				ParseModelIdQuery(gBrowserCategoryFilter.InputBuf, nil) ? gBrowserCategoryFilter.InputBuf : nil;
			uiOpenObjectDiscovery(selId, false, ids);
		}
		if(uiMenuItem(nil, L("Find Similar Models")))
			uiOpenObjectDiscovery(selId, true);
		ImGui::Separator();
		if(uiMenuItem(ICON_FA_COPY, L("Copy Model Name")))
			SetEditorClipboardText(sel->m_name);
		if(uiMenuItem(nil, L("Copy Model ID"))){
			char id[16];
			snprintf(id, sizeof(id), "%d", PawnModelId(selId));
			SetEditorClipboardText(id);
		}
		// The model's files, read-only.
		ImGui::Separator();
		TxdDef *txd = GetTxdDef(sel->m_txdSlot);
		ImGui::TextDisabled("TXD  %s", txd ? txd->name : "-");
		ImGui::TextDisabled("%s  %.0f m", _("Draw distance"), sel->GetLargestDrawDist());
		int lodId = GetLodForObject(selId);
		if(ObjectDef *lod = lodId >= 0 ? GetObjectDef(lodId) : nil)
			ImGui::TextDisabled("LOD  %s", lod->m_name);
		ImGui::EndPopup();
	}

	// Keep placing, then Place (Place and Brush are mutually exclusive):
	// beside the name, or on a row of their own at the right end.
	if(twoRows){
		ImGui::Dummy(ImVec2(0.0f, ImGui::GetFrameHeight()));
		ImGui::SameLine(ImGui::GetWindowContentRegionMax().x - keepW - placeW - spacing);
	}else
		ImGui::SameLine();
	UiCheckbox(_("Keep placing"), &gPlaceRepeat);	// after SameLine: the switch and its name
	ImGui::SetItemTooltip(_("Stay in placement after each click, as Shift+click does."));
	ImGui::SameLine(ImGui::GetWindowContentRegionMax().x - placeW);
	if(gPlaceMode){
		ImVec4 w = UiSemanticColor(UI_COLOR_WARNING);
		ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(w.x, w.y, w.z, 0.25f));
		if(ImGui::Button(_("Stop placing"), ImVec2(placeW, 0)))
			SpawnExitPlaceMode();
		ImGui::PopStyleColor();
	}else{
		ImVec4 fill = UiAccentFill();
		ImGui::PushStyleColor(ImGuiCol_Button, fill);
		ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(fill.x*1.12f, fill.y*1.12f, fill.z*1.12f, 1.0f));
		ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1, 1, 1, 1));
		bool place = ImGui::Button(TI(ICON_FA_PLUS, "Place"), ImVec2(placeW, 0));
		ImGui::PopStyleColor(3);
		if(place){
			if(gBrushMode) ExitBrushMode();
			if(gPrefabPlaceMode) ExitPrefabPlaceMode();
			gPlaceMode = true;
		}
	}
	ImGui::SetItemTooltip(_("Choose Place, then click the world. Double-click a tile also works."));
}

// Shown in place of the recent list until something has been placed:
// shortcuts into the categories mappers use most.
static void
uiBrowserStartSuggestions(void)
{
	static const char *suggestions[] = {
		N_("Trees"), N_("Bushes and plants"), N_("Rocks and cliffs"), N_("Fences, walls and barriers"),
		N_("Roads"), N_("Benches, bins and street furniture"), N_("Building blocks"),
		N_("Signs and statues"), N_("Houses"), N_("Furniture"), N_("Lights"), N_("Boxes and crates")
	};
	ImGui::Spacing();
	ImGui::TextDisabled(_("Start with a category."));
	ImGui::Spacing();
	// Cards like a content browser's folders, each showing one of its models.
	// The first model of each category, looked up again now and then: the
	// definitions change as the game loads, reloads or gains custom models.
	static std::vector<int> examples;
	static double examplesTime = -1.0;
	if((int)examples.size() != NUM_OBJ_CATEGORIES || ImGui::GetTime() - examplesTime > 2.0){
		examplesTime = ImGui::GetTime();
		examples.assign(NUM_OBJ_CATEGORIES, -1);
		for(int i = 0; i < NUMOBJECTDEFS; i++){
			if(GetObjectDef(i) == nil)
				continue;
			int cat = GetObjectCategory(i);
			for(int c = 0; c < NUM_OBJ_CATEGORIES && cat >= 0; c++)
				if(examples[c] < 0 && isCategoryOrChild(cat, c))
					examples[c] = i;
		}
	}
	ImGui::BeginChild("##category_cards", ImVec2(0, 0), ImGuiChildFlags_None);
	TileGridLayout layout = uiTileGridLayout();
	int shown = 0;
	for(int i = 0; i < IM_ARRAYSIZE(suggestions); i++){
		int cat = -1;
		for(int c = 0; c < NUM_OBJ_CATEGORIES; c++)
			if(strcmp(objCategories[c].name, suggestions[i]) == 0){
				cat = c;
				break;
			}
		if(cat < 0)
			continue;
		if(shown++ % layout.columns)
			ImGui::SameLine();
		ImGui::PushID(i);
		rw::Texture *thumb = examples[cat] >= 0 ? GetObjectThumbnailTexture(examples[cat]) : nil;
		if(uiAssetTile(layout, thumb, ICON_FA_FOLDER_OPEN, _(suggestions[i]), false))
			gBrowserSelectedCategory = cat;
		ImGui::SetItemTooltip("%s", _(suggestions[i]));
		ImGui::PopID();
	}
	ImGui::EndChild();
}

// Compact list / tile switch. Keep its sizing and context options in one place
// so it can sit beside search instead of occupying a separate toolbar row.
static void
uiBrowserViewToggle(void)
{
	if(ImGui::Button(gBrowserThumbnailView ? ICON_FA_TABLE_COLUMNS "##browser_view" : ICON_FA_LIST "##browser_view"))
		gBrowserThumbnailView = !gBrowserThumbnailView;
	ImGui::SetItemTooltip(_("Switch between tiles and list. Right-click for tile size."));
	if(ImGui::BeginPopupContextItem("##browser_view_options")){
		if(ImGui::RadioButton(_("List"), !gBrowserThumbnailView))
			gBrowserThumbnailView = false;
		ImGui::SameLine();
		if(ImGui::RadioButton(_("Tiles"), gBrowserThumbnailView))
			gBrowserThumbnailView = true;
		if(gBrowserThumbnailView){
			ImGui::SetNextItemWidth(ImGui::GetFontSize() * 10.0f);
			UiSliderFloat(_("Tile size"), &gBrowserTileSize, 4.0f, 14.0f, "%.0f");
		}
		ImGui::EndPopup();
	}
}

// Full-width search field. Ctrl+F focuses it. On model tabs, the view switch
// shares this row so it does not push the browser content down by itself.
static void
uiBrowserSearchBox(ImGuiTextFilter &filter, const char *id, const char *hint, bool showViewToggle = false, float reserve = 0.0f,
	int count = -1, const char *countFormat = nil)
{
	if(ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_F, ImGuiInputFlags_RouteFromRootWindow))
		ImGui::SetKeyboardFocusHere();
	float toggleWidth = showViewToggle ? ImGui::GetFrameHeight() + ImGui::GetStyle().ItemSpacing.x : 0.0f;
	// While it narrows the list, the field is tinted and has a clear button,
	// so it is plain why objects are missing.
	bool active = filter.InputBuf[0] != '\0';
	float clearWidth = active ? ImGui::GetFrameHeight() + ImGui::GetStyle().ItemSpacing.x : 0.0f;
	ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - toggleWidth - clearWidth - reserve);
	if(active) ImGui::PushStyleColor(ImGuiCol_Border, UiSemanticColor(UI_COLOR_WARNING));
	if(ImGui::InputTextWithHint(id, hint, filter.InputBuf, IM_ARRAYSIZE(filter.InputBuf)))
		filter.Build();
	// How many it shows, dim at the field's right end, instead of a line of
	// its own (one result needs no count: its tile says it).
	if(countFormat && count >= 0 && count != 1){
		char text[64];
		snprintf(text, sizeof(text), countFormat, count);
		ImVec2 mn = ImGui::GetItemRectMin(), mx = ImGui::GetItemRectMax();
		float tw = ImGui::CalcTextSize(text).x, pad = ImGui::GetStyle().FramePadding.x;
		float typed = ImGui::CalcTextSize(filter.InputBuf[0] ? filter.InputBuf : hint).x;
		if(mx.x - mn.x > typed + tw + pad*4.0f)
			ImGui::GetWindowDrawList()->AddText(ImVec2(mx.x - pad - tw, mn.y + ImGui::GetStyle().FramePadding.y),
				ImGui::GetColorU32(ImGuiCol_TextDisabled), text);
	}
	if(active){
		ImGui::PopStyleColor();
		ImGui::SameLine();
		char clearId[64];
		snprintf(clearId, sizeof(clearId), ICON_FA_XMARK "##clear%s", id);
		if(ImGui::Button(clearId, ImVec2(ImGui::GetFrameHeight(), 0))){
			filter.InputBuf[0] = '\0';
			filter.Build();
		}
		ImGui::SetItemTooltip("%s", _("Clear"));
	}
	if(showViewToggle){
		ImGui::SameLine();
		uiBrowserViewToggle();
	}
}

static bool
uiBrowserIsIdQuery(ImGuiTextFilter &filter)
{
	return ParseModelIdQuery(filter.InputBuf, nil);
}

// Name search; numbers, lists and ranges of numbers find models by ID.
static bool
uiBrowserMatches(ImGuiTextFilter &filter, ObjectDef *obj)
{
	static std::string lastQuery;
	static std::vector<std::pair<int,int>> ranges;
	static bool isIdQuery;
	if(lastQuery != filter.InputBuf){
		lastQuery = filter.InputBuf;
		ranges.clear();
		isIdQuery = ParseModelIdQuery(filter.InputBuf, &ranges);
	}
	if(isIdQuery){
		for(size_t i = 0; i < ranges.size(); i++)
			if(PawnModelId(obj->m_id) >= ranges[i].first && PawnModelId(obj->m_id) <= ranges[i].second)
				return true;
		return false;
	}
	return filter.PassFilter(obj->m_name);
}

static void
uiStartSampPlacement(int kind, int model)
{
	if(gBrushMode) ExitBrushMode();
	if(gPrefabPlaceMode) ExitPrefabPlaceMode();
	selectBrowserObject(model);
	SetSpawnElementKind(kind);
	gPlaceMode = true;
}

// Placement tools are grouped by what they add to the map.
static int
uiElementFeature(int kind)
{
	switch(kind){
	case SAMP_ELEMENT_ACTOR: case SAMP_ELEMENT_CLASS: case SAMP_ELEMENT_NPC: return BROWSER_CHARACTERS;
	case SAMP_ELEMENT_PATHPOINT: return BROWSER_PATHS;
	case SAMP_ELEMENT_PICKUP: case SAMP_ELEMENT_MAPICON: case SAMP_ELEMENT_CHECKPOINT: return BROWSER_MARKERS;
	case SAMP_ELEMENT_LABEL: case SAMP_ELEMENT_SOUND: return BROWSER_TEXT_AUDIO;
	default: return BROWSER_ZONES;
	}
}

static void
uiBrowserElementsTab(void)
{
	static int pickupModel = 1239;
	static int skins[] = { 7, 7, 7 }; // Independent choices for actor, class and NPC.
	struct Row { int kind; const char *icon; const char *help; const char *badge; };
	static const Row rows[] = {
		{ SAMP_ELEMENT_ACTOR, ICON_FA_USER, N_("Place a character with a skin and animation."), nil },
		{ SAMP_ELEMENT_CLASS, ICON_FA_LOCATION_DOT, N_("Add a player spawn point."), nil },
		{ SAMP_ELEMENT_NPC, ICON_FA_USER, N_("Place an NPC that can move and interact."), N_("open.mp only") },
		{ SAMP_ELEMENT_PATHPOINT, ICON_FA_LOCATION_CROSSHAIRS, N_("Build an NPC path, one point at a time."), N_("open.mp only") },
		{ SAMP_ELEMENT_PICKUP, ICON_FA_STAR, N_("Place an item players can collect."), nil },
		{ SAMP_ELEMENT_MAPICON, ICON_FA_MAP_PIN, N_("Add a marker to the radar."), nil },
		{ SAMP_ELEMENT_CHECKPOINT, ICON_FA_LOCATION_CROSSHAIRS, N_("Place a checkpoint or add it to a race."), N_("streamer only") },
		{ SAMP_ELEMENT_LABEL, ICON_FA_FONT, N_("Add text in the 3D world."), nil },
		{ SAMP_ELEMENT_SOUND, ICON_FA_VOLUME_HIGH, N_("Play a sound or audio stream near this point."), nil },
		{ SAMP_ELEMENT_EXPLOSION, ICON_FA_BOLT, N_("Place an explosion your gamemode sets off."), nil },
		{ SAMP_ELEMENT_GANGZONE, ICON_FA_SQUARE, N_("Mark a coloured area on the radar."), nil },
		{ SAMP_ELEMENT_AREA, ICON_FA_VECTOR_SQUARE, N_("Limit streamed elements to an area."), N_("streamer only") },
	};
	const Row *selected = nil;
	int choices = 0;
	for(const Row &r : rows){
		if(uiElementFeature(r.kind) != gBrowserElementFeature) continue;
		choices++;
		if(selected == nil || r.kind == gBrowserElementKind) selected = &r;
	}
	if(selected == nil) return;
	gBrowserElementKind = selected->kind;
	// Wide (docked along the bottom): the kinds a column on the left, the
	// chosen one's settings beside it, so both stay in the short panel.
	bool side = choices > 1 && ImGui::GetContentRegionAvail().x > ImGui::GetFontSize() * 40.0f;
	// In a padded child either way: a selectable row reaches half a spacing
	// past its column, past the edge of a panel with no padding.
	if(choices > 1)
		ImGui::BeginChild("##element_kinds", ImVec2(side ? floorf(ImGui::GetFontSize() * 15.0f) : 0.0f, 0),
			ImGuiChildFlags_AlwaysUseWindowPadding | (side ? 0 : ImGuiChildFlags_AutoResizeY));
	if(choices > 1){
		for(const Row &r : rows){
			if(uiElementFeature(r.kind) != gBrowserElementFeature) continue;
			char label[160];
			snprintf(label, sizeof(label), "%s  %s##place %s", r.icon,
				_(GetSampElementKindName(r.kind)), GetSampElementKindName(r.kind));
			ImGui::PushStyleVar(ImGuiStyleVar_SelectableTextAlign, ImVec2(0, 0.5f));
			bool clicked = ImGui::Selectable(label, gBrowserElementKind == r.kind, 0,
				ImVec2(0, ImGui::GetFontSize()*2.1f));
			ImGui::PopStyleVar();
			ImGui::SetItemTooltip("%s%s%s", _(r.help), r.badge ? "\n" : "", r.badge ? _(r.badge) : "");
			if(clicked && r.kind != gBrowserElementKind){
				if(gPlaceMode) SpawnExitPlaceMode();
				gBrowserElementKind = r.kind;
				selected = &r;
			}
			if(ImGui::BeginPopupContextItem()){
				int count = 0;
				for(CPtrNode *p = instances.first; p; p = p->next){
					ObjectInst *inst = (ObjectInst*)p->item;
					if(!inst->m_isDeleted && GetSampElementKind(inst) == r.kind) count++;
				}
				char countLabel[64];
				snprintf(countLabel, sizeof(countLabel), _("Select All in Map (%d)"), count);
				if(uiMenuItem(ICON_FA_ARROW_POINTER, countLabel, nil, false, count > 0)){
					ClearSelection();
					for(CPtrNode *p = instances.first; p; p = p->next){
						ObjectInst *inst = (ObjectInst*)p->item;
						if(!inst->m_isDeleted && GetSampElementKind(inst) == r.kind) inst->Select();
					}
					showInstanceWindow = true;
				}
				ImGui::EndPopup();
			}
		}
		ImGui::EndChild();
		if(side) ImGui::SameLine();
	}
	int kind = selected->kind;
	bool character = kind == SAMP_ELEMENT_ACTOR || kind == SAMP_ELEMENT_CLASS || kind == SAMP_ELEMENT_NPC;
	int skinIndex = kind == SAMP_ELEMENT_ACTOR ? 0 : kind == SAMP_ELEMENT_CLASS ? 1 : 2;
	int model = character ? GetSampElementDisplayModel(kind, skins[skinIndex]) :
		kind == SAMP_ELEMENT_PICKUP ? pickupModel : GetSampElementProxyModel(kind);
	// Wide: the settings scroll in their column, Keep placing and Place stay
	// along its foot.
	float footRow = ImGui::GetFrameHeight() + ImGui::GetStyle().ItemSpacing.y;
	if(side) ImGui::BeginGroup();
	ImGui::PushStyleColor(ImGuiCol_ChildBg, ImGui::GetStyleColorVec4(ImGuiCol_FrameBg));
	ImGui::BeginChild("##element_setup", ImVec2(0, side ? -footRow : 0.0f),
		(side ? 0 : ImGuiChildFlags_AutoResizeY) | ImGuiChildFlags_AlwaysUseWindowPadding);
	ImGui::TextUnformatted(_(GetSampElementKindName(kind)));
	ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
	ImGui::TextWrapped("%s", _(selected->help));
	ImGui::PopStyleColor();
	ImGui::Spacing();
	bool changed = false;
	if(character || kind == SAMP_ELEMENT_PICKUP){
		float side = min(ImGui::GetFontSize()*6.0f, ImGui::GetContentRegionAvail().x*0.4f);
		rw::Texture *thumb = GetObjectThumbnailTexture(model);
		if(thumb) ImGui::Image((ImTextureID)thumb, ImVec2(side, side), ImVec2(0, 1), ImVec2(1, 0));
		else ImGui::Dummy(ImVec2(side, side));
		ImGui::SameLine();
		ImGui::BeginGroup();
		ImGui::TextDisabled("%s", character ? _("Skin") : _("Model"));
		ImGui::SetNextItemWidth(-FLT_MIN);
		if(character) changed = uiSkinPicker("##place_skin", &skins[skinIndex]);
		else changed = uiNamedValueCombo("##place_pickup", &pickupModel, uiPickupModels, IM_ARRAYSIZE(uiPickupModels));
		ImGui::EndGroup();
	}else if(kind == SAMP_ELEMENT_PATHPOINT){
		char pathName[PAWN_OBJECT_NAME_LEN];
		snprintf(pathName, sizeof(pathName), "%s", GetSpawnPathName());
		ImGui::TextDisabled(_("Path"));
		ImGui::SetNextItemWidth(-FLT_MIN);
		if(uiNpcPathPicker("##place_path", pathName, sizeof(pathName), false)) SetSpawnPathName(pathName);
		std::vector<ObjectInst*> points;
		GetNpcPathPoints(GetSpawnPathName(), points);
		ImGui::TextDisabled(_("%d points"), (int)points.size());
	}else if(kind == SAMP_ELEMENT_CHECKPOINT){
		char race[PAWN_OBJECT_NAME_LEN];
		snprintf(race, sizeof(race), "%s", GetSpawnRaceName());
		ImGui::TextDisabled(_("Race"));
		ImGui::SetNextItemWidth(-FLT_MIN);
		if(ImGui::InputTextWithHint("##place_race", _("none: plain checkpoints"), race, sizeof(race)) &&
		   (race[0] == '\0' || IsValidPawnObjectName(race))) SetSpawnRaceName(race);
	}
	model = character ? GetSampElementDisplayModel(kind, skins[skinIndex]) :
		kind == SAMP_ELEMENT_PICKUP ? pickupModel : GetSampElementProxyModel(kind);
	bool placing = gPlaceMode && GetSpawnElementKind() == kind;
	if(changed && placing) uiStartSampPlacement(kind, model);
	float placeW = floorf(ImGui::GetFontSize() * 10.0f);
	if(side){
		ImGui::EndChild();
		ImGui::PopStyleColor();
		// One row: the switch with its name, Place at the right end.
		ImGui::Dummy(ImVec2(0.0f, ImGui::GetFrameHeight()));
		ImGui::SameLine(0.0f, 0.0f);
		footRow = ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x;	// the row's right edge
	}else
		ImGui::Spacing();
	UiCheckbox(_("Keep placing"), &gPlaceRepeat);
	ImGui::SetItemTooltip(_("Stay in placement after each click, as Shift+click does."));
	if(side){
		ImGui::SameLine();
		ImGui::SetCursorScreenPos(ImVec2(footRow - placeW, ImGui::GetCursorScreenPos().y));
	}else
		ImGui::Spacing();
	char action[96];
	snprintf(action, sizeof(action), "%s##element_place", placing ? _("Stop placing") : _("Place"));
	ImVec4 accent = ImGui::GetStyleColorVec4(ImGuiCol_CheckMark);
	ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(accent.x, accent.y, accent.z, 0.3f));
	ImGui::BeginDisabled(GetObjectDef(model) == nil);
	if(ImGui::Button(action, ImVec2(side ? placeW : -FLT_MIN, 0))){
		if(placing) SpawnExitPlaceMode();
		else uiStartSampPlacement(kind, model);
	}
	ImGui::EndDisabled();
	ImGui::PopStyleColor();
	if(side){
		if(placing) ImGui::SetItemTooltip("%s", _("Click in the world. Esc stops."));
		ImGui::EndGroup();
		return;
	}
	if(placing) ImGui::TextWrapped(_("Click in the world. Esc stops."));
	ImGui::EndChild();
	ImGui::PopStyleColor();
}

static void
uiDiscoveryModelResults(int *ids, int count, int selected)
{
	uiBrowserSelectedObject(selected);
	uiObjectResults(ids, count, selected);
}

static void
uiBrowserWindow(void)
{
	uiDefaultPanelLayout(PANEL_LEFT_TOP);
	uiNextPanelSizeConstraints(ImVec2(360, 360));
	if(gBrowserDiscoveryFocusPending){ ImGui::SetNextWindowFocus(); gBrowserDiscoveryFocusPending = false; }
	ImGui::Begin(LI(ICON_FA_MAGNIFYING_GLASS, "Asset Browser"), &showBrowserWindow);
	uiFitItemsToPanel();

	int selId = GetSpawnObjectId();
	static int filtered[NUMOBJECTDEFS];
	int numFiltered = 0;

	if(BrowserDiscoveryActive()){
		if(BrowserDiscoveryShowsModels())
			uiBrowserViewToggle();
		BrowserDiscoveryDraw(uiDiscoveryModelResults, selId);
		ImGui::End();
		return;
	}

	// RbxNative's Toolbox: the sources as chips, the search filling its row,
	// a count, the results filling the panel; the picked model along the foot.
	// group: the element feature for Elements, the shelf (objects, skins,
	// vehicles) for Categories.
	struct Feature { int tab, group; const char *name; };
	static const Feature features[] = {
		{ BROWSER_TAB_CATEGORIES, BROWSER_KIND_OBJECTS, N_("Objects") },
		{ BROWSER_TAB_CATEGORIES, BROWSER_KIND_SKINS, N_("Skins") },
		{ BROWSER_TAB_CATEGORIES, BROWSER_KIND_VEHICLES, N_("Vehicles") },
		{ BROWSER_TAB_CATEGORIES, BROWSER_KIND_PARTICLES, N_("Particles") },
		{ BROWSER_TAB_ELEMENTS, BROWSER_CHARACTERS, N_("Characters") },
		{ BROWSER_TAB_ELEMENTS, BROWSER_PATHS, N_("Paths") },
		{ BROWSER_TAB_ELEMENTS, BROWSER_MARKERS, N_("Markers") },
		{ BROWSER_TAB_ELEMENTS, BROWSER_TEXT_AUDIO, N_("Text & audio") },
		{ BROWSER_TAB_ELEMENTS, BROWSER_ZONES, N_("Zones") },
		{ BROWSER_TAB_PREFABS, -1, N_("Prefabs") },
		{ BROWSER_TAB_FAVOURITES, -1, N_("Favourites") },
		{ BROWSER_TAB_IDE, -1, N_("Model files") },
	};
	auto featureActive = [](const Feature &feature){
		if(gBrowserActiveTab != feature.tab) return false;
		if(feature.tab == BROWSER_TAB_CATEGORIES) return feature.group == gBrowserKind;
		return feature.group < 0 || feature.group == gBrowserElementFeature;
	};
	auto openFeature = [](const Feature &feature){
		if(gPlaceMode) SpawnExitPlaceMode();
		gBrowserActiveTab = feature.tab;
		if(feature.tab == BROWSER_TAB_CATEGORIES && feature.group != gBrowserKind){
			// Objects open on what was placed recently; skins and
			// vehicles, a short catalogue, on all of them.
			gBrowserKind = feature.group;
			gBrowserSelectedCategory = gBrowserKind == BROWSER_KIND_OBJECTS ? BROWSER_CATEGORY_RECENT : BROWSER_CATEGORY_ALL;
		}else if(feature.group >= 0)
			gBrowserElementFeature = feature.group;
	};
	float u = ImGui::GetFontSize() / 16.0f;
	// Docked wide and short (along the bottom): the sources, the search, the
	// category and Filters share one toolbar row so the results keep the height.
	bool wide = ImGui::GetContentRegionAvail().x > ImGui::GetFontSize() * 52.0f;
	static int lastCount = -1;	// last frame's result count, shown in the search field
	auto countFormat = [](){
		return gBrowserActiveTab == BROWSER_TAB_FAVOURITES ? _("%d favourites") :
			gBrowserKind == BROWSER_KIND_SKINS ? _("%d skins") :
			gBrowserKind == BROWSER_KIND_VEHICLES ? _("%d vehicles") :
			gBrowserKind == BROWSER_KIND_PARTICLES ? _("%d particles") : _("%d objects");
	};

	// A row of chips in a segmented well (field grey, 2px inset): the one
	// showing wears the accent's wash. Returns the chip clicked, or -1.
	auto chips = [&](const char *const *labels, const bool *on, int n, const char *trailingId) -> int {
		float pad = floorf(2.0f*u), chipH = floorf(26.0f*u), gap = floorf(2.0f*u);
		float avail = ImGui::GetContentRegionAvail().x;
		float trail = trailingId ? chipH + gap : 0.0f;
		float natural = 0.0f;
		for(int i = 0; i < n; i++)
			natural += ImGui::CalcTextSize(labels[i]).x + floorf(20.0f*u);
		float room = avail - pad*2.0f - gap*(n - 1) - trail;
		// As wide as its chips; squeezed only when the panel is narrower.
		float wellW = std::min(avail, natural + pad*2.0f + gap*(n - 1) + trail);
		ImVec2 at = ImGui::GetCursorScreenPos();
		ImDrawList *dl = ImGui::GetWindowDrawList();
		dl->AddRectFilled(at, ImVec2(at.x + wellW, at.y + chipH + pad*2.0f), ImGui::GetColorU32(ImGuiCol_FrameBg), floorf(3.0f*u));
		float x = at.x + pad;
		int clicked = -1;
		for(int i = 0; i < n; i++){
			float w = ImGui::CalcTextSize(labels[i]).x + floorf(20.0f*u);
			if(natural > room) w = floorf(w * room / natural);
			ImGui::SetCursorScreenPos(ImVec2(x, at.y + pad));
			ImGui::PushID(i);
			if(ImGui::InvisibleButton(labels[i], ImVec2(w, chipH)))
				clicked = i;
			bool hovered = ImGui::IsItemHovered();
			ImGui::PopID();
			ImVec2 p0(x, at.y + pad), p1(x + w, at.y + pad + chipH);
			if(on[i])
				dl->AddRectFilled(p0, p1, ImGui::GetColorU32(ImVec4(0x6C/255.0f, 0x7F/255.0f, 0xDB/255.0f, 0x1F/255.0f)), floorf(1.0f*u));
			else if(hovered)
				dl->AddRectFilled(p0, p1, IM_COL32(255, 255, 255, 0x0D), floorf(1.0f*u));
			ImVec2 ts = ImGui::CalcTextSize(labels[i]);
			dl->PushClipRect(p0, p1, true);
			dl->AddText(ImVec2(floorf(x + (w - ts.x)*0.5f), floorf(at.y + pad + (chipH - ts.y)*0.5f)),
				on[i] || hovered ? ImGui::GetColorU32(ImGuiCol_Text) : ImGui::GetColorU32(ImGuiCol_TextDisabled), labels[i]);
			dl->PopClipRect();
			x += w + gap;
		}
		if(trailingId){
			ImGui::SetCursorScreenPos(ImVec2(at.x + wellW - pad - chipH, at.y + pad));
			ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 0, 0, 0));
			ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0, 0, 0, 0));
			ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0.0f, floorf((chipH - ImGui::GetFontSize())*0.5f)));
			if(ImGui::Button(ICON_FA_CARET_DOWN "##browser_source", ImVec2(chipH, chipH)))
				ImGui::OpenPopup("##browser_sources");
			ImGui::PopStyleVar();
			ImGui::PopStyleColor(2);
			ImGui::SetItemTooltip("%s", _("Everything the browser can show"));
		}
		ImGui::SetCursorScreenPos(at);
		ImGui::Dummy(ImVec2(wellW, chipH + pad*2.0f));
		return clicked;
	};

	// The shelves.
	{
		static const int shelves[] = { 0, 2, 1, 3, 4, 9, 10 };	// Objects, Vehicles, Skins, Particles, Elements, Prefabs, Favourites
		const char *labels[IM_ARRAYSIZE(shelves)];
		bool on[IM_ARRAYSIZE(shelves)];
		for(int i = 0; i < IM_ARRAYSIZE(shelves); i++){
			const Feature &f = features[shelves[i]];
			labels[i] = f.tab == BROWSER_TAB_ELEMENTS ? _("Elements") : _(f.name);
			on[i] = f.tab == BROWSER_TAB_ELEMENTS ? gBrowserActiveTab == BROWSER_TAB_ELEMENTS : featureActive(f);
		}
		int pick = chips(labels, on, IM_ARRAYSIZE(shelves), "##browser_source");
		if(pick >= 0 && !on[pick]){
			const Feature &f = features[shelves[pick]];
			if(f.tab == BROWSER_TAB_ELEMENTS){
				if(gPlaceMode) SpawnExitPlaceMode();
				gBrowserActiveTab = BROWSER_TAB_ELEMENTS;
			}else
				openFeature(f);
		}
		if(ImGui::BeginPopup("##browser_sources")){
			for(const Feature &feature : features){
				bool active = featureActive(feature);
				if(ImGui::Selectable(_(feature.name), active) && !active)
					openFeature(feature);
				// Objects, skins, vehicles and particles first, then the map's other elements.
				if(feature.tab == BROWSER_TAB_CATEGORIES && feature.group == BROWSER_KIND_PARTICLES)
					ImGui::Separator();
			}
			ImGui::EndPopup();
		}
	}
	// Elements: what kind of element, a second row of chips.
	if(gBrowserActiveTab == BROWSER_TAB_ELEMENTS){
		const char *labels[5];
		bool on[5];
		const int first = 4;	// features[]: Characters
		for(int i = 0; i < 5; i++){
			labels[i] = _(features[first + i].name);
			on[i] = featureActive(features[first + i]);
		}
		if(wide) ImGui::SameLine();
		int pick = chips(labels, on, 5, nil);
		if(pick >= 0 && !on[pick])
			openFeature(features[first + pick]);
	}

	// The search, filling its row, with the shelf's category and Filters at
	// its right end (on a row of their own when the panel is narrow).
	float comboW = floorf(ImGui::GetFontSize() * 13.0f);
	float spacingX = ImGui::GetStyle().ItemSpacing.x;
	bool comboBeside = ImGui::GetContentRegionAvail().x > ImGui::GetFontSize() * 30.0f;
	// Beside the chips only with room for a real search field after them.
	bool searchBeside = wide && gBrowserActiveTab != BROWSER_TAB_ELEMENTS && gBrowserActiveTab != BROWSER_TAB_PREFABS &&
		ImGui::GetWindowContentRegionMax().x - (ImGui::GetItemRectMax().x - ImGui::GetWindowPos().x) >
			ImGui::GetFontSize() * 40.0f;
	if(searchBeside){
		ImGui::SameLine();
		// The frame-high search centred on the chips' taller well.
		float well = floorf(30.0f*u);
		ImGui::SetCursorPosY(ImGui::GetCursorPosY() + floorf((well - ImGui::GetFrameHeight())*0.5f));
	}
	if(gBrowserActiveTab == BROWSER_TAB_CATEGORIES){
		if(gBrowserSelectedCategory >= 0 && !browserKindHasCategory(gBrowserKind, gBrowserSelectedCategory))
			gBrowserSelectedCategory = gBrowserKind == BROWSER_KIND_OBJECTS ? BROWSER_CATEGORY_RECENT : BROWSER_CATEGORY_ALL;
		float filtersW = floorf(ObjectFiltersButtonWidth());
		uiBrowserSearchBox(gBrowserCategoryFilter, "##search_objects", TI(ICON_FA_MAGNIFYING_GLASS, "Search"), true,
			comboBeside ? comboW + filtersW + spacingX*2.0f : 0.0f, lastCount, countFormat());
		// Category dropdown: the shelf's own categories only.
		const char *allLabel = gBrowserKind == BROWSER_KIND_SKINS ? _("People (skins)") :
			gBrowserKind == BROWSER_KIND_VEHICLES ? _("Vehicles") :
			gBrowserKind == BROWSER_KIND_PARTICLES ? _("Particles") : _("All objects");
		char catLabel[128];
		if(gBrowserSelectedCategory >= 0 && gBrowserSelectedCategory < NUM_OBJ_CATEGORIES)
			snprintf(catLabel, sizeof(catLabel), "%s", _(objCategories[gBrowserSelectedCategory].name));
		else if(gBrowserSelectedCategory == BROWSER_CATEGORY_RECENT)
			snprintf(catLabel, sizeof(catLabel), TI(ICON_FA_CLOCK_ROTATE_LEFT, "Recently placed"));
		else
			snprintf(catLabel, sizeof(catLabel), "%s", allLabel);
		if(comboBeside){
			ImGui::SameLine();
			ImGui::SetNextItemWidth(comboW);
		}else
			ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - filtersW - spacingX);
		if(ImGui::BeginCombo("##CatCombo", catLabel, ImGuiComboFlags_HeightLarge)){
			if(ImGui::Selectable(TI(ICON_FA_CLOCK_ROTATE_LEFT, "Recently placed"), gBrowserSelectedCategory == BROWSER_CATEGORY_RECENT))
				gBrowserSelectedCategory = BROWSER_CATEGORY_RECENT;
			if(ImGui::Selectable(allLabel, gBrowserSelectedCategory == BROWSER_CATEGORY_ALL))
				gBrowserSelectedCategory = BROWSER_CATEGORY_ALL;
			bool separated = false;
			static char lb[128];
			for(int c = 0; c < NUM_OBJ_CATEGORIES; c++){
				if(!browserKindHasCategory(gBrowserKind, c))
					continue;
				if(!separated){ ImGui::Separator(); separated = true; }
				buildCategoryLabel(c, lb, sizeof(lb));
				if(gBrowserKind == BROWSER_KIND_VEHICLES)	// one level, under Vehicles
					snprintf(lb, sizeof(lb), "%s", _(objCategories[c].name));
				if(ImGui::Selectable(lb, c == gBrowserSelectedCategory))
					gBrowserSelectedCategory = c;
			}
			ImGui::EndCombo();
		}
		ImGui::SameLine();
		uiObjectFiltersButton(filtersW);
		// Wide: the open filters are a column beside the results (below).
		if(!(wide && ObjectFiltersOpen()))
			uiObjectFiltersPanel();
	}else if(gBrowserActiveTab == BROWSER_TAB_FAVOURITES)
		uiBrowserSearchBox(gBrowserFavFilter, "##search_fav", TI(ICON_FA_MAGNIFYING_GLASS, "Search"), true,
			0.0f, lastCount, countFormat());
	else if(gBrowserActiveTab == BROWSER_TAB_IDE){
		// Collect unique IDE file names
		static const char *ideFiles[512];
		static int numIdeFiles = 0;
		if(gBrowserIdeListDirty){
			numIdeFiles = 0;
			for(int i = 0; i < NUMOBJECTDEFS; i++){
				ObjectDef *obj = GetObjectDef(i);
				if(obj == nil || obj->m_file == nil) continue;
				bool found = false;
				for(int j = 0; j < numIdeFiles; j++)
					if(strcmp(ideFiles[j], obj->m_file->name) == 0){
						found = true; break;
					}
				if(!found && numIdeFiles < 512)
					ideFiles[numIdeFiles++] = obj->m_file->name;
			}
			gBrowserIdeListDirty = false;
		}
		uiBrowserSearchBox(gBrowserIdeFilter, "##search_ide", TI(ICON_FA_MAGNIFYING_GLASS, "Search"), true,
			comboBeside ? comboW + ImGui::GetStyle().ItemSpacing.x : 0.0f, lastCount, _("%d objects"));
		const char *ideLabel = gBrowserSelectedIde[0] ? gBrowserSelectedIde : _("All IDE files");
		if(comboBeside){
			ImGui::SameLine();
			ImGui::SetNextItemWidth(comboW);
		}else
			ImGui::SetNextItemWidth(-FLT_MIN);
		if(ImGui::BeginCombo("##IdeCombo", ideLabel)){
			if(ImGui::Selectable(_("All IDE files"), gBrowserSelectedIde[0] == '\0'))
				gBrowserSelectedIde[0] = '\0';
			for(int j = 0; j < numIdeFiles; j++){
				bool isSel = strcmp(gBrowserSelectedIde, ideFiles[j]) == 0;
				if(ImGui::Selectable(ideFiles[j], isSel))
					snprintf(gBrowserSelectedIde, sizeof(gBrowserSelectedIde), "%s", ideFiles[j]);
			}
			ImGui::EndCombo();
		}
	}

	// The results fill what is left, above the picked model's bar.
	bool modelTab = gBrowserActiveTab == BROWSER_TAB_CATEGORIES || gBrowserActiveTab == BROWSER_TAB_FAVOURITES ||
		gBrowserActiveTab == BROWSER_TAB_IDE;
	float footer = modelTab ? uiBrowserFooterHeight(selId) : 0.0f;
	ImGui::PushStyleVar(ImGuiStyleVar_ChildBorderSize, 0.0f);
	if(wide && ObjectFiltersOpen() && gBrowserActiveTab == BROWSER_TAB_CATEGORIES){
		ImGui::BeginChild("##browser_filters", ImVec2(floorf(ImGui::GetFontSize() * 24.0f), -footer), ImGuiChildFlags_None);
		uiObjectFiltersPanel();
		ImGui::EndChild();
		ImGui::SameLine();
	}
	ImGui::BeginChild("##browser_results", ImVec2(0, -footer), ImGuiChildFlags_None);
	ImGui::PopStyleVar();
	{
		if(gBrowserActiveTab == BROWSER_TAB_CATEGORIES){
			// Searching from the recent list searches everything.
			bool showRecent = gBrowserSelectedCategory == BROWSER_CATEGORY_RECENT &&
				!gBrowserCategoryFilter.IsActive();
			// An ID search finds the model on whichever shelf it is.
			bool idQuery = uiBrowserIsIdQuery(gBrowserCategoryFilter);
			numFiltered = 0;
			if(showRecent){
				const int *recent;
				int numRecent = GetRecentObjects(&recent);
				for(int i = 0; i < numRecent; i++){
					ObjectDef *obj = GetObjectDef(recent[i]);
					if(obj && browserKindOf(obj) == gBrowserKind && ObjectPassesFilters(recent[i]))
						filtered[numFiltered++] = recent[i];
				}
				// Skins and vehicles have no starter cards: show them all.
				if(numFiltered == 0 && gBrowserKind != BROWSER_KIND_OBJECTS)
					showRecent = false;
			}
			if(!showRecent) for(int i = 0; i < NUMOBJECTDEFS; i++){
				ObjectDef *obj = GetObjectDef(i);
				if(obj == nil) continue;
				if(!idQuery && browserKindOf(obj) != gBrowserKind) continue;
				if(gBrowserSelectedCategory >= 0 && !idQuery){
					int cat = GetObjectCategory(i);
					if(cat < 0 || !isCategoryOrChild(cat, gBrowserSelectedCategory))
						continue;
				}
				if(!uiBrowserMatches(gBrowserCategoryFilter, obj)) continue;
				if(!ObjectPassesFilters(i)) continue;
				filtered[numFiltered++] = i;
			}
			if(!showRecent)
				SortObjectResults(filtered, numFiltered);
			// A useful first shelf, followed by the full catalogue. Explicit
			// categories and searches retain their normal result ordering.
			if(gBrowserKind == BROWSER_KIND_OBJECTS && gBrowserSelectedCategory == BROWSER_CATEGORY_ALL && !gBrowserCategoryFilter.IsActive()){
				const int starters[] = { 3555, 728, 1280, 1226, 1337, 1211, 1271, 2232, 3594, 1411, 1238 };
				int insertAt = 0;
				for(int id : starters)
					for(int i = insertAt; i < numFiltered; i++)
						if(filtered[i] == id){
							memmove(filtered + insertAt + 1, filtered + insertAt, (i - insertAt) * sizeof(int));
							filtered[insertAt++] = id;
							break;
						}
			}
			if(showRecent && numFiltered == 0 && !ObjectFiltersActive())
				uiBrowserStartSuggestions();
			else
				uiObjectResults(filtered, numFiltered, selId);
			// The starter suggestions are not results: no count over them.
			lastCount = showRecent && numFiltered == 0 && !ObjectFiltersActive() ? -1 : numFiltered;
		}

		if(gBrowserActiveTab == BROWSER_TAB_FAVOURITES){
			numFiltered = 0;
			for(int i = 0; i < NUMOBJECTDEFS; i++){
				if(!IsFavourite(i)) continue;
				ObjectDef *obj = GetObjectDef(i);
				if(obj == nil) continue;
				if(!uiBrowserMatches(gBrowserFavFilter, obj)) continue;
				filtered[numFiltered++] = i;
			}
			if(numFiltered == 0 && !gBrowserFavFilter.IsActive())
				ImGui::TextDisabled(_("No favourites yet. Pick an object and click %s to keep it here."), ICON_FA_STAR);
			uiObjectResults(filtered, numFiltered, selId);
			lastCount = numFiltered;
		}

		if(gBrowserActiveTab == BROWSER_TAB_ELEMENTS)
			uiBrowserElementsTab();

		if(gBrowserActiveTab == BROWSER_TAB_PREFABS)
			uiBrowserPrefabsTab();

		if(gBrowserActiveTab == BROWSER_TAB_IDE){
			numFiltered = 0;
			for(int i = 0; i < NUMOBJECTDEFS; i++){
				ObjectDef *obj = GetObjectDef(i);
				if(obj == nil) continue;
				if(gBrowserSelectedIde[0] != '\0' &&
				   (obj->m_file == nil || strcmp(obj->m_file->name, gBrowserSelectedIde) != 0))
					continue;
				if(!uiBrowserMatches(gBrowserIdeFilter, obj)) continue;
				filtered[numFiltered++] = i;
			}
			uiObjectResults(filtered, numFiltered, selId);
			lastCount = numFiltered;
		}

		gBrowserTabRestorePending = false;
	}
	ImGui::EndChild();
	if(footer > 0.0f)
		uiBrowserSelectedObject(selId);
	ImGui::End();
}

// Marks an object in the 3D view, e.g. while its list row is hovered.
// ---- SA-MP element overlays ----

static ImU32
uiPawnColorToImU32(uint32 color)
{
	return IM_COL32((color >> 24) & 0xFF, (color >> 16) & 0xFF, (color >> 8) & 0xFF, color & 0xFF);
}

static ImDrawList*
uiWorldOverlayDrawList(void)
{
#ifdef IMGUI_HAS_VIEWPORT
	return ImGui::GetBackgroundDrawList(ImGui::GetMainViewport());
#else
	return ImGui::GetBackgroundDrawList();
#endif
}

// SA-MP draws 3D labels centred on their position with a black outline, and
// {RRGGBB} switches the colour (alpha stays the label's).
static void
uiDrawPawnLabelText(ImDrawList *drawList, ImVec2 center, const char *text, uint32 color)
{
	struct Segment { std::string text; ImU32 color; };
	std::vector<std::vector<Segment>> lines(1);
	ImU32 current = uiPawnColorToImU32(color);
	std::string run;
	for(const char *p = text; ; p++){
		bool embed = p[0] == '{' && strspn(p + 1, "0123456789abcdefABCDEF") >= 6 && p[7] == '}';
		if(*p == '\0' || *p == '\n' || embed){
			if(!run.empty())
				lines.back().push_back({ run, current });
			run.clear();
			if(*p == '\0')
				break;
			if(*p == '\n')
				lines.push_back(std::vector<Segment>());
			else{
				uint32 rgb = (uint32)strtoul(std::string(p + 1, 6).c_str(), nil, 16);
				current = uiPawnColorToImU32((rgb << 8) | (color & 0xFF));
				p += 7;
			}
			continue;
		}
		run.push_back(*p);
	}
	float lineHeight = ImGui::GetTextLineHeight();
	float y = center.y - lineHeight * lines.size() * 0.5f;
	ImU32 outline = IM_COL32(0, 0, 0, (color & 0xFF));
	for(size_t l = 0; l < lines.size(); l++, y += lineHeight){
		float width = 0.0f;
		for(size_t i = 0; i < lines[l].size(); i++)
			width += ImGui::CalcTextSize(lines[l][i].text.c_str()).x;
		float x = center.x - width * 0.5f;
		for(size_t i = 0; i < lines[l].size(); i++){
			const char *segment = lines[l][i].text.c_str();
			static const ImVec2 offsets[] = { {-1, 0}, {1, 0}, {0, -1}, {0, 1} };
			for(int o = 0; o < 4; o++)
				drawList->AddText(ImVec2(x + offsets[o].x, y + offsets[o].y), outline, segment);
			drawList->AddText(ImVec2(x, y), lines[l][i].color, segment);
			x += ImGui::CalcTextSize(segment).x;
		}
	}
}

static void
uiDrawWorldTag(ImDrawList *drawList, ImVec2 at, const char *text, ImU32 color)
{
	ImVec2 size = ImGui::CalcTextSize(text);
	ImVec2 pad = ImVec2(4.0f, 2.0f);
	ImVec2 p0 = ImVec2(at.x - size.x * 0.5f - pad.x, at.y - size.y - pad.y * 2.0f);
	ImVec2 p1 = ImVec2(at.x + size.x * 0.5f + pad.x, at.y);
	drawList->AddRectFilled(p0, p1, IM_COL32(0, 0, 0, 150), 3.0f);
	drawList->AddText(ImVec2(p0.x + pad.x, p0.y + pad.y), color, text);
}

static bool
uiWorldToScreen(rw::V3d pos, ImVec2 *out)
{
	rw::V3d screen;
	float sw, sh;
	if(!Sprite::CalcScreenCoors(pos, &screen, &sw, &sh, false))
		return false;
	*out = EditorUiPoint(screen.x, screen.y);
	return true;
}

// Labels, tags and gang zone outlines for the SA-MP elements in view.
static void
uiDrawSampElementOverlays(void)
{
	if(!gRenderSampElements)
		return;
	if(GetMapSettings().set & MAP_SET_WORLD_BOUNDS){
		// Two levels and posts, so it reads from above and from the ground.
		const MapSettings &b = GetMapSettings();
		rw::RGBA red = { 230, 70, 70, 255 };
		const float xs[] = { b.minX, b.maxX, b.maxX, b.minX }, ys[] = { b.minY, b.minY, b.maxY, b.maxY };
		float z = TheCamera.m_target.z;
		for(int i = 0; i < 4; i++){
			int n = (i + 1) % 4;
			for(float up : { 0.0f, 20.0f })
				RenderLine({ xs[i], ys[i], z + up }, { xs[n], ys[n], z + up }, red, red);
			RenderLine({ xs[i], ys[i], z - 50.0f }, { xs[i], ys[i], z + 50.0f }, red, red);
		}
	}
	ImDrawList *drawList = uiWorldOverlayDrawList();
	rw::V3d cam = TheCamera.m_position;
	int classIndex = 0;
	// Classes are numbered in creation order, as AddPlayerClass returns them.
	static std::vector<ObjectInst*> elements;
	elements.clear();
	for(ObjectInst *inst : GetSampElementInsts())
		if(!inst->m_isDeleted)
			elements.push_back(inst);
	// Radar art makes hundreds of zones: then only selected ones get a tag.
	int numZones = 0;
	for(size_t i = 0; i < elements.size(); i++)
		if(GetObjectPawnProperties(elements[i])->elementKind == SAMP_ELEMENT_GANGZONE)
			numZones++;
	for(size_t i = 0; i < elements.size(); i++){
		ObjectInst *inst = elements[i];
		const ObjectPawnProperties *properties = GetObjectPawnProperties(inst);
		int kind = properties->elementKind;
		int thisClass = kind == SAMP_ELEMENT_CLASS ? classIndex++ : -1;
		if(inst->m_editorHidden || PlayerViewHides(inst))
			continue;
		float dist = length(sub(inst->m_translation, cam));
		if(dist >= gStreamDistance) continue;
		bool selected = inst->m_selected != 0;
		ImU32 tagColor = selected ? IM_COL32(255, 220, 90, 255) : IM_COL32(220, 220, 220, 230);
		char tag[160];
		ImVec2 screen;
		// Text and tags go just above an editor icon, not over it.
		auto toScreen = [&](rw::V3d p, ImVec2 *out){
			if(!uiWorldToScreen(p, out))
				return false;
			if(ElementKindUsesIcon(kind))
				out->y -= 20.0f*GetUiScale();
			return true;
		};
		switch(kind){
		case SAMP_ELEMENT_LABEL: {
			float drawDistance = gStreamDistance;
			// As in game, unless it is selected.
			if((dist > drawDistance && !selected) || !toScreen(inst->m_translation, &screen))
				break;
			if(properties->labelTestLOS && PlayerViewLabelBlocked(inst))
				break;
			uiDrawPawnLabelText(drawList, screen, properties->labelText, properties->labelColor);
			break;
		}
		case SAMP_ELEMENT_GANGZONE: {
			float minX, minY, maxX, maxY;
			minX = inst->m_translation.x - properties->zoneSizeX * 0.5f;
			minY = inst->m_translation.y - properties->zoneSizeY * 0.5f;
			maxX = inst->m_translation.x + properties->zoneSizeX * 0.5f;
			maxY = inst->m_translation.y + properties->zoneSizeY * 0.5f;
			float z = inst->m_translation.z + 0.3f;
			uint32 c = properties->zoneColor;
			if(properties->zoneFlashColor && !selected && fmod(ImGui::GetTime(), 1.0) >= 0.5)
				c = properties->zoneFlashColor;
			rw::RGBA line = { (uint8)(c >> 24), (uint8)(c >> 16), (uint8)(c >> 8), 255 };
			if(selected)
				line = { 255, 220, 90, 255 };
			RenderLine({ minX, minY, z }, { maxX, minY, z }, line, line);
			RenderLine({ maxX, minY, z }, { maxX, maxY, z }, line, line);
			RenderLine({ maxX, maxY, z }, { minX, maxY, z }, line, line);
			RenderLine({ minX, maxY, z }, { minX, minY, z }, line, line);
			// Hatching in the zone colour so the area reads at a glance.
			rw::RGBA hatch = { line.red, line.green, line.blue, (uint8)max(60, (int)(c & 0xFF)) };
			float span = (maxX - minX) + (maxY - minY);
			float step = max(4.0f, span / 24.0f);
			for(float d = step; d < span; d += step){
				rw::V3d a = { minX + min(d, maxX - minX), minY + max(0.0f, d - (maxX - minX)), z };
				rw::V3d b = { minX + max(0.0f, d - (maxY - minY)), minY + min(d, maxY - minY), z };
				RenderLine(a, b, hatch, hatch);
			}
			if((selected || numZones <= 64) && dist < gStreamDistance && toScreen(inst->m_translation, &screen)){
				snprintf(tag, sizeof(tag), _("Gang zone %.0f x %.0f"), properties->zoneSizeX, properties->zoneSizeY);
				uiDrawWorldTag(drawList, screen, tag, tagColor);
			}
			break;
		}
		case SAMP_ELEMENT_AREA: {
			DrawDynamicAreaOverlay(inst, selected);
			if((selected || dist < gStreamDistance) && uiWorldToScreen(inst->m_translation, &screen)){
				static const char *shapes[] = { N_("circle"), N_("cylinder"), N_("sphere"), N_("rectangle"), N_("cuboid"), N_("cube"), N_("polygon") };
				snprintf(tag, sizeof(tag), _("Area %s (%s, %d item(s))"), properties->name,
					_(shapes[clamp(properties->areaShape, 0, 6)]), CountItemsInArea(properties->name));
				uiDrawWorldTag(drawList, screen, tag, tagColor);
			}
			break;
		}
		case SAMP_ELEMENT_CHECKPOINT: {
			// The marker itself is a mesh (checkpoints.cpp); this is its tag.
			if(dist > gStreamDistance && !selected)
				break;
			bool race = properties->cpKind == SAMP_CHECKPOINT_RACE;
			const rw::V3d &c = inst->m_translation;
			float h = max(1.0f, properties->cpSize * 0.75f);
			rw::V3d above = c;
			above.z += race ? 3.5f : h + 0.5f;
			if((dist > gStreamDistance && !selected) || !(ElementKindUsesIcon(kind) ? toScreen(inst->m_translation, &screen) : uiWorldToScreen(above, &screen)))
				break;
			if(race){
				std::vector<ObjectInst*> points;
				GetRaceCheckpoints(properties->cpRace, points);
				int position = 0;
				for(size_t j = 0; j < points.size(); j++)
					if(points[j] == inst)
						position = (int)j + 1;
				// The type without its leading number ("1  Finish").
				const char *type = _(uiRaceCheckpointTypes[GetRaceCheckpointShownType(inst)]);
				type += strspn(type, "0123456789 ");
				snprintf(tag, sizeof(tag), "%s %d/%d  %s", properties->cpRace, position, (int)points.size(), type);
			}else
				snprintf(tag, sizeof(tag), _("Checkpoint  size %.1f"), properties->cpSize);
			uiDrawWorldTag(drawList, screen, tag, tagColor);
			break;
		}
		case SAMP_ELEMENT_EXPLOSION: {
			if((dist > gStreamDistance && !selected) || !toScreen(inst->m_translation, &screen))
				break;
			rw::RGBA ring = selected ? rw::RGBA{ 255, 220, 90, 255 } : rw::RGBA{ 255, 130, 40, 220 };
			const rw::V3d &c = inst->m_translation;
			float r = properties->explosionRadius;
			for(int k = 0; k < 48; k++){
				float a0 = k / 48.0f * 2.0f * (float)M_PI, a1 = (k + 1) / 48.0f * 2.0f * (float)M_PI;
				RenderLine({ c.x + r * cosf(a0), c.y + r * sinf(a0), c.z + 0.3f },
					{ c.x + r * cosf(a1), c.y + r * sinf(a1), c.z + 0.3f }, ring, ring);
			}
			snprintf(tag, sizeof(tag), _("Explosion %d"), properties->explosionType);
			uiDrawWorldTag(drawList, screen, tag, tagColor);
			break;
		}
		case SAMP_ELEMENT_SOUND: {
			// The distance it is heard at; a stream without a position has none.
			bool stream = properties->soundKind == SAMP_SOUND_STREAM;
			if(dist > gStreamDistance && !selected)
				break;
			if((!stream || properties->soundUsePos) && properties->soundRadius > 0.0f){
				rw::RGBA ring = selected ? rw::RGBA{ 255, 220, 90, 255 } : rw::RGBA{ 90, 200, 255, 220 };
				const rw::V3d &c = inst->m_translation;
				float r = properties->soundRadius;
				const int segments = 64;
				for(int k = 0; k < segments; k++){
					float a0 = (float)k / segments * 2.0f * (float)M_PI;
					float a1 = (float)(k + 1) / segments * 2.0f * (float)M_PI;
					RenderLine({ c.x + r * cosf(a0), c.y + r * sinf(a0), c.z + 0.3f },
						{ c.x + r * cosf(a1), c.y + r * sinf(a1), c.z + 0.3f }, ring, ring);
				}
			}
			rw::V3d above = inst->m_translation;
			above.z += 0.8f;
			if((dist > gStreamDistance && !selected) || !(ElementKindUsesIcon(kind) ? toScreen(inst->m_translation, &screen) : uiWorldToScreen(above, &screen)))
				break;
			if(stream)
				snprintf(tag, sizeof(tag), _("Audio stream  %s"), properties->soundUrl[0] ? properties->soundUrl : _("(no URL)"));
			else{
				const char *soundName = uiSoundIdName(properties->soundId);
				snprintf(tag, sizeof(tag), _("Sound %d  %s"), properties->soundId, soundName ? soundName : "");
			}
			uiDrawWorldTag(drawList, screen, tag, tagColor);
			break;
		}
		default: {
			if(dist > gStreamDistance && !selected)
				break;
			rw::V3d above = inst->m_translation;
			above.z += kind == SAMP_ELEMENT_ACTOR || kind == SAMP_ELEMENT_CLASS ||
				kind == SAMP_ELEMENT_NPC ? 1.2f : 0.8f;
			if(!(ElementKindUsesIcon(kind) ? toScreen(inst->m_translation, &screen) : uiWorldToScreen(above, &screen)))
				break;
			switch(kind){
			case SAMP_ELEMENT_PICKUP:
				snprintf(tag, sizeof(tag), _("Pickup  type %d"), properties->pickupType);
				break;
			case SAMP_ELEMENT_ACTOR:
				snprintf(tag, sizeof(tag), _("Actor  skin %d"), properties->elementModel);
				break;
			case SAMP_ELEMENT_PATHPOINT: {
				std::vector<ObjectInst*> points;
				GetNpcPathPoints(properties->pathName, points);
				int position = 0;
				for(size_t j = 0; j < points.size(); j++)
					if(points[j] == inst)
						position = (int)j + 1;
				snprintf(tag, sizeof(tag), "%s %d", properties->pathName, position);
				break;
			}
			case SAMP_ELEMENT_NPC:
				// Drawn like the name tag over a player's head.
				snprintf(tag, sizeof(tag), _("NPC %s  skin %d"), properties->npcName,
					properties->elementModel);
				break;
			case SAMP_ELEMENT_CLASS:
				if(properties->classTeam >= 0)
					snprintf(tag, sizeof(tag), _("Class %d  skin %d  team %d"), thisClass,
						properties->elementModel, properties->classTeam);
				else
					snprintf(tag, sizeof(tag), _("Class %d  skin %d"), thisClass, properties->elementModel);
				break;
			case SAMP_ELEMENT_MAPICON:
				snprintf(tag, sizeof(tag), _("Map icon %d  %s"), properties->mapIconType,
					properties->mapIconType >= 0 && properties->mapIconType < 64 ?
					_(uiMapIconNames[properties->mapIconType]) : "");
				break;
			default:
				tag[0] = '\0';
				break;
			}
			if(properties->name[0] && strlen(tag) + strlen(properties->name) + 4 < sizeof(tag)){
				strcat(tag, "  ");
				strcat(tag, properties->name);
			}
			uiDrawWorldTag(drawList, screen, tag, tagColor);
			break;
		}
		}
	}
}

// NPC paths as lines from point to point, and a line from each NPC that
// follows a path to the point it starts at.
static void
uiDrawNpcPaths(void)
{
	if(!gRenderSampElements)
		return;
	std::vector<std::string> names;
	GetNpcPathNames(names);
	for(size_t i = 0; i < names.size(); i++){
		std::vector<ObjectInst*> points;
		GetNpcPathPoints(names[i].c_str(), points);
		bool selected = false;
		for(size_t j = 0; j < points.size(); j++)
			selected |= points[j]->m_selected != 0;
		rw::RGBA color = selected ? rw::RGBA{ 255, 220, 90, 255 } : rw::RGBA{ 90, 200, 255, 255 };
		for(size_t j = 0; j + 1 < points.size(); j++){
			rw::V3d a = points[j]->m_translation, b = points[j+1]->m_translation;
			a.z += 0.2f;
			b.z += 0.2f;
			RenderLine(a, b, color, color);
			// An arrowhead halfway, pointing the way NPCs walk.
			rw::V3d d = sub(b, a);
			float len = length(d);
			if(len < 0.5f)
				continue;
			d = scale(d, 1.0f / len);
			rw::V3d mid = add(a, scale(d, len * 0.5f));
			rw::V3d side = { -d.y * 0.4f, d.x * 0.4f, 0.0f };
			rw::V3d back = sub(mid, scale(d, 0.8f));
			RenderLine(mid, add(back, side), color, color);
			RenderLine(mid, sub(back, side), color, color);
		}
	}
	for(ObjectInst *inst : GetSampElementInsts()){
		const ObjectPawnProperties *properties = GetObjectPawnProperties(inst);
		if(inst->m_isDeleted || properties->elementKind != SAMP_ELEMENT_NPC || !properties->pathName[0])
			continue;
		std::vector<ObjectInst*> points;
		GetNpcPathPoints(properties->pathName, points);
		if(points.empty())
			continue;
		ObjectInst *start = properties->npcPathReversed ? points.back() : points.front();
		rw::RGBA color = { 90, 200, 255, 140 };
		RenderLine(inst->m_translation, start->m_translation, color, color);
	}
}

static void
uiMarkObjectInWorld(ObjectInst *inst)
{
	rw::V3d screen;
	float sw, sh;
	if(inst == nil || !Sprite::CalcScreenCoors(inst->m_translation, &screen, &sw, &sh, false))
		return;
	// Behind the panels, so a marker under a window does not cover its text.
#ifdef IMGUI_HAS_VIEWPORT
	ImDrawList *drawList = ImGui::GetBackgroundDrawList(ImGui::GetMainViewport());
#else
	ImDrawList *drawList = ImGui::GetBackgroundDrawList();
#endif
	ImVec2 center = EditorUiPoint(screen.x, screen.y);
	ImU32 color = IM_COL32(255, 210, 60, 255);
	float radius = ImGui::GetFontSize() * 1.2f;
	drawList->AddCircle(center, radius, color, 32, 2.5f);
	drawList->AddLine(ImVec2(center.x - radius * 1.6f, center.y), ImVec2(center.x - radius * 0.6f, center.y), color, 2.0f);
	drawList->AddLine(ImVec2(center.x + radius * 0.6f, center.y), ImVec2(center.x + radius * 1.6f, center.y), color, 2.0f);
	drawList->AddLine(ImVec2(center.x, center.y - radius * 1.6f), ImVec2(center.x, center.y - radius * 0.6f), color, 2.0f);
	drawList->AddLine(ImVec2(center.x, center.y + radius * 0.6f), ImVec2(center.x, center.y + radius * 1.6f), color, 2.0f);
}

// Everything that ends up in the Pawn map, organised by group: click selects,
// the crosshair button flies the camera there, hovering marks it in the world.
// ---- Map Objects: an outliner ----
// Rows are rebuilt only when the map, the search, the filters or what is
// open change, and drawn through a clipper, so 20000 objects stay smooth.

struct UiOutlinerRow
{
	enum { HEADER, OBJECT, NOTE, TEXTDRAW } type;
	int depth;
	ObjectInst *inst;	// OBJECT; NOTE: the NPC it describes
	std::string key;	// HEADER: what keeps it open or closed
	std::string label;
	int count;	// HEADER
	bool dropTarget;	// HEADER of a group in the group view
	std::string group;	// ... and its group
	std::vector<ObjectInst*> members;	// HEADER: everything under it, open or not
	std::vector<ObjectInst*> refs;	// NOTE: what clicking it selects
	int textDraw;	// TEXTDRAW
	bool mapTextDraw;	// an old map's read-only one: textDraw indexes GetMapTextDraws()
	const char *problem;	// OBJECT: the first Map check problem, or nil
};

enum { UI_OUTLINER_BY_GROUP, UI_OUTLINER_BY_KIND };
// Kind filter: -1 all; SAMP element kinds; then these.
enum { UI_OUTLINER_VEHICLES = NUM_SAMP_ELEMENT_KINDS, UI_OUTLINER_TEXTDRAWS };

static struct {
	int mode = UI_OUTLINER_BY_GROUP;
	char search[64];
	int kind = -1;
	bool hiddenOnly, problemsOnly;
	std::set<std::string> closed;
	int closedVersion;
	std::vector<UiOutlinerRow> rows;
	int removedWorld, numObjects;
	// What the rows were built from.
	uint32 builtSeq = 0xFFFFFFFF;
	double builtTime;
	std::string builtKey;
	int anchor = -1;	// row of the last plain click, for Shift ranges
	int32 renaming = -1;	// instance whose variable is being typed
	char renameBuffer[PAWN_OBJECT_NAME_LEN];
	bool renameFocus;
	uint64 selectionSeen;	// to scroll to a selection made in the viewport
	bool selectionFromHere;
	bool openGroupPopup;
	bool hovered;	// the mouse is over the list, for the rename shortcut
	bool scrollToRenaming;
} gOutliner;

static void uiRequestGroupSelection(void) { showMapObjectsWindow = true; gOutliner.openGroupPopup = true; }

static void
uiOutlinerStartRename(ObjectInst *inst)
{
	showMapObjectsWindow = true;	// from the 3D view's menu it may be closed
	gOutliner.renaming = inst->m_id;
	snprintf(gOutliner.renameBuffer, sizeof(gOutliner.renameBuffer), "%s", GetObjectPawnProperties(inst)->name);
	gOutliner.renameFocus = true;
	gOutliner.scrollToRenaming = true;
}

static uint64
uiSelectionSignature(void)
{
	uint64 h = 1469598103934665603ull;
	for(CPtrNode *p = selection.first; p; p = p->next)
		h = (h ^ (uint64)((ObjectInst*)p->item)->m_id) * 1099511628211ull;
	return h;
}

static int
uiOutlinerKindOf(const ObjectInst *inst)
{
	return inst->m_isVehicle ? UI_OUTLINER_VEHICLES : GetSampElementKind(inst);
}

static bool
uiOutlinerMatches(ObjectInst *inst, const std::vector<std::pair<int,int>> &idRanges, bool idQuery,
	const std::unordered_map<int32, const char*> &problems)
{
	const ObjectPawnProperties *properties = GetObjectPawnProperties(inst);
	int kind = uiOutlinerKindOf(inst);
	if(gOutliner.kind >= 0 && gOutliner.kind != kind)
		return false;
	if(gOutliner.hiddenOnly && !IsInstanceHidden(inst))
		return false;
	if(gOutliner.problemsOnly && !problems.count(inst->m_id))
		return false;
	const char *search = gOutliner.search;
	if(!search[0])
		return true;
	if(idQuery){
		for(size_t i = 0; i < idRanges.size(); i++)
			if(inst->m_objectId >= idRanges[i].first && inst->m_objectId <= idRanges[i].second)
				return true;
		return false;
	}
	ObjectDef *obj = GetObjectDef(inst->m_objectId);
	return ImStristr(properties->name, nil, search, nil) || ImStristr(properties->labelText, nil, search, nil) ||
		ImStristr(inst->m_isVehicle ? "Vehicle" : GetSampElementKindName(properties->elementKind), nil, search, nil) ||
		ImStristr(inst->m_isVehicle ? _("Vehicle") : _(GetSampElementKindName(properties->elementKind)), nil, search, nil) ||
		ImStristr(properties->group, nil, search, nil) || ImStristr(properties->comment, nil, search, nil) ||
		ImStristr(properties->npcName, nil, search, nil) || ImStristr(properties->pathName, nil, search, nil) ||
		(obj && ImStristr(obj->m_name, nil, search, nil));
}

// A header and, when it is open, its rows.
static void
uiOutlinerAddHeader(const std::string &key, const std::string &label, int depth,
	const std::vector<ObjectInst*> &members, bool dropTarget = false, const std::string &group = "")
{
	UiOutlinerRow row = {};
	row.type = UiOutlinerRow::HEADER;
	row.depth = depth;
	row.key = key;
	row.label = label;
	row.count = (int)members.size();
	row.members = members;
	row.dropTarget = dropTarget;
	row.group = group;
	row.textDraw = -1;
	gOutliner.rows.push_back(row);
}

static bool uiOutlinerOpen(const std::string &key) { return !gOutliner.closed.count(key); }

// notes: the lines under it (an area's items, an NPC's path...); left out
// where the rows around it say the same.
static void
uiOutlinerAddObject(ObjectInst *inst, int depth, const std::unordered_map<int32, const char*> &problems,
	bool notes = true)
{
	UiOutlinerRow row = {};
	row.type = UiOutlinerRow::OBJECT;
	row.depth = depth;
	row.inst = inst;
	row.textDraw = -1;
	char label[160];
	const ObjectPawnProperties *own = GetObjectPawnProperties(inst);
	if(!inst->m_isVehicle && own->elementKind == SAMP_ELEMENT_NPC && !own->name[0])
		snprintf(label, sizeof(label), _("NPC %s"), own->npcName);	// its player name, not an ID
	else
		uiObjectLabel(inst, label, sizeof(label));
	row.label = label;
	if(GetAttachParent(inst))
		row.label += "  " ICON_FA_LINK;
	std::unordered_map<int32, const char*>::const_iterator problem = problems.find(inst->m_id);
	row.problem = problem != problems.end() ? problem->second : nil;
	gOutliner.rows.push_back(row);
	if(!notes)
		return;
	const ObjectPawnProperties *p = GetObjectPawnProperties(inst);
	auto note = [&](const std::string &text, const std::vector<ObjectInst*> &refs){
		UiOutlinerRow n = {};
		n.type = UiOutlinerRow::NOTE;
		n.depth = depth + 1;
		n.inst = inst;
		n.label = text;
		n.refs = refs;
		n.textDraw = -1;
		gOutliner.rows.push_back(n);
	};
	// Dynamic areas: an area lists what is shown only inside it, an item its area.
	if(!inst->m_isVehicle && p->elementKind == SAMP_ELEMENT_AREA && p->name[0]){
		std::vector<ObjectInst*> items;
		for(CPtrNode *q = instances.first; q; q = q->next){
			ObjectInst *item = (ObjectInst*)q->item;
			if(!item->m_isDeleted && !item->m_isVehicle && strcmp(GetObjectPawnProperties(item)->areaName, p->name) == 0)
				items.push_back(item);
		}
		if(!items.empty()){
			char text[64];
			snprintf(text, sizeof(text), _("%d item(s) only inside it"), (int)items.size());
			note(text, items);
		}
	}else if(!inst->m_isVehicle && p->areaName[0]){
		ObjectInst *area = FindAreaByName(p->areaName);
		char text[96];
		snprintf(text, sizeof(text), area ? _("only inside %s") : _("only inside %s (missing)"), p->areaName);
		note(text, area ? std::vector<ObjectInst*>{ area } : std::vector<ObjectInst*>{});
	}
	// An NPC's vehicle, path, nodes or recording, one line each.
	if(inst->m_isVehicle || p->elementKind != SAMP_ELEMENT_NPC)
		return;
	if(ObjectInst *vehicle = GetNpcVehicle(inst)){
		char name[160];
		uiObjectLabel(vehicle, name, sizeof(name));
		static const char *seats[] = { N_("driver"), N_("front passenger"), N_("back left"), N_("back right") };
		char text[224];
		snprintf(text, sizeof(text), _("in %s (%s)"), name, _(seats[clamp(p->npcSeat, 0, 3)]));
		note(text, { vehicle });
	}
	if(p->npcRecording[0]){
		char text[96];
		snprintf(text, sizeof(text), _("plays %s.rec"), p->npcRecording);
		note(text, {});
	}else if(p->npcPlaysNode){
		char text[64];
		snprintf(text, sizeof(text), _("walks NODES%d.DAT from point %d"), p->npcNode, p->npcNodePoint);
		note(text, {});
	}else if(p->pathName[0]){
		std::vector<ObjectInst*> points;
		GetNpcPathPoints(p->pathName, points);
		char text[96];
		snprintf(text, sizeof(text), _("follows %s (%d points)"), p->pathName, (int)points.size());
		note(text, points);
	}
}

static void
uiOutlinerRebuild(void)
{
	gOutliner.rows.clear();
	gOutliner.removedWorld = 0;
	std::vector<std::pair<int,int>> idRanges;
	bool idQuery = gOutliner.search[0] && ParseModelIdQuery(gOutliner.search, &idRanges);
	// Map check problems (errors and warnings) by instance, from the last check.
	std::unordered_map<int32, const char*> problems;
	if(gMapCheckDone)
		for(size_t i = 0; i < gMapCheck.items.size(); i++)
			if(gMapCheck.items[i].severity != MAPCHECK_INFO)
				for(int id : gMapCheck.items[i].instances)
					problems.emplace(id, gMapCheck.items[i].text.c_str());

	std::vector<ObjectInst*> objects;
	for(CPtrNode *p = instances.first; p; p = p->next){
		ObjectInst *inst = (ObjectInst*)p->item;
		if(!PawnObjectNeedsExport(inst))
			continue;
		if(inst->m_isDeleted){
			gOutliner.removedWorld++;
			continue;
		}
		if(uiOutlinerMatches(inst, idRanges, idQuery, problems))
			objects.push_back(inst);
	}
	// Oldest first, matching the saved file.
	std::sort(objects.begin(), objects.end(), [](const ObjectInst *a, const ObjectInst *b){
		return a->m_id < b->m_id;
	});
	gOutliner.numObjects = (int)objects.size();

	if(gOutliner.mode == UI_OUTLINER_BY_GROUP){
		std::map<std::string, std::vector<ObjectInst*>> groups;	// sorted; "" (ungrouped) first
		for(ObjectInst *inst : objects)
			groups[GetObjectPawnProperties(inst)->group].push_back(inst);
		for(auto &g : groups){
			std::string key = "g:" + g.first;
			uiOutlinerAddHeader(key, g.first.empty() ? std::string(_("Ungrouped")) : g.first, 0, g.second, true, g.first);
			if(uiOutlinerOpen(key))
				for(ObjectInst *inst : g.second)
					uiOutlinerAddObject(inst, 1, problems);
		}
	}else{
		// Kinds, with paths and races as their own headers in point order.
		struct Category { int kind; const char *name; };
		static const Category categories[] = {
			{ SAMP_ELEMENT_OBJECT, N_("Objects") }, { UI_OUTLINER_VEHICLES, N_("Vehicles") },
			{ SAMP_ELEMENT_ACTOR, N_("Actors") }, { SAMP_ELEMENT_CLASS, N_("Player classes") },
			{ SAMP_ELEMENT_NPC, N_("NPCs") }, { SAMP_ELEMENT_PATHPOINT, N_("NPC paths") },
			{ SAMP_ELEMENT_CHECKPOINT, N_("Checkpoints and races") }, { SAMP_ELEMENT_PICKUP, N_("Pickups") },
			{ SAMP_ELEMENT_LABEL, N_("3D text labels") }, { SAMP_ELEMENT_GANGZONE, N_("Gang zones") },
			{ SAMP_ELEMENT_MAPICON, N_("Map icons") }, { SAMP_ELEMENT_SOUND, N_("Sounds") },
			{ SAMP_ELEMENT_AREA, N_("Dynamic areas") }, { SAMP_ELEMENT_EXPLOSION, N_("Explosions") },
		};
		std::unordered_set<ObjectInst*> shown(objects.begin(), objects.end());
		for(const Category &c : categories){
			std::vector<ObjectInst*> members;
			for(ObjectInst *inst : objects)
				if(uiOutlinerKindOf(inst) == c.kind)
					members.push_back(inst);
			if(members.empty())
				continue;
			std::string key = std::string("k:") + c.name;
			uiOutlinerAddHeader(key, _(c.name), 0, members);
			if(!uiOutlinerOpen(key))
				continue;
			if(c.kind == SAMP_ELEMENT_PATHPOINT || c.kind == SAMP_ELEMENT_CHECKPOINT){
				// Plain checkpoints first, then each path or race by name.
				std::map<std::string, bool> names;
				for(ObjectInst *inst : members){
					const ObjectPawnProperties *p = GetObjectPawnProperties(inst);
					if(c.kind == SAMP_ELEMENT_PATHPOINT)
						names[p->pathName] = true;
					else if(p->cpKind == SAMP_CHECKPOINT_RACE)
						names[p->cpRace] = true;
					else
						uiOutlinerAddObject(inst, 1, problems);
				}
				for(auto &n : names){
					std::vector<ObjectInst*> ordered, inOrder;
					if(c.kind == SAMP_ELEMENT_PATHPOINT)
						GetNpcPathPoints(n.first.c_str(), ordered);
					else
						GetRaceCheckpoints(n.first.c_str(), ordered);
					for(ObjectInst *inst : ordered)
						if(shown.count(inst))
							inOrder.push_back(inst);
					std::string sub = key + "/" + n.first;
					char subLabel[96];
					snprintf(subLabel, sizeof(subLabel), c.kind == SAMP_ELEMENT_PATHPOINT ? _("Path %s") : _("Race %s"),
						n.first.empty() ? _("(no name)") : n.first.c_str());
					uiOutlinerAddHeader(sub, subLabel, 1, inOrder);
					if(uiOutlinerOpen(sub))
						for(ObjectInst *inst : inOrder)
							uiOutlinerAddObject(inst, 2, problems);
				}
				continue;
			}
			if(c.kind == SAMP_ELEMENT_AREA){
				// Each area with the items shown only inside it.
				for(ObjectInst *area : members){
					const char *name = GetObjectPawnProperties(area)->name;
					std::vector<ObjectInst*> group = { area };
					for(ObjectInst *inst : objects)
						if(inst != area && !inst->m_isVehicle && name[0] &&
						   strcmp(GetObjectPawnProperties(inst)->areaName, name) == 0)
							group.push_back(inst);
					std::string sub = key + "/" + std::to_string(area->m_id);
					char label[160];
					uiObjectLabel(area, label, sizeof(label));
					uiOutlinerAddHeader(sub, label, 1, group);
					if(uiOutlinerOpen(sub))
						for(ObjectInst *inst : group)
							uiOutlinerAddObject(inst, 2, problems, false);
				}
				continue;
			}
			for(ObjectInst *inst : members)
				uiOutlinerAddObject(inst, 1, problems);
		}
	}
	// TextDraws are not in the world; they list by name and open TextDraw
	// mode. The file's come first, then an old map's read-only ones.
	bool textDraws = (gOutliner.kind < 0 || gOutliner.kind == UI_OUTLINER_TEXTDRAWS) &&
		!gOutliner.hiddenOnly && !gOutliner.problemsOnly;
	struct TdShown { int index; bool map; };
	std::vector<TdShown> tdShown;
	for(int list = 0; list < 2 && textDraws; list++){
		const std::vector<TextDraw> &tds = list ? GetMapTextDraws() : GetTextDraws();
		for(size_t i = 0; i < tds.size(); i++)
			if(!gOutliner.search[0] || idQuery || ImStristr(tds[i].name, nil, gOutliner.search, nil) ||
			   ImStristr(tds[i].text.c_str(), nil, gOutliner.search, nil))
				tdShown.push_back({ (int)i, list == 1 });
	}
	if(!tdShown.empty()){
		uiOutlinerAddHeader("t:", _("TextDraws"), 0, {});
		gOutliner.rows.back().count = (int)tdShown.size();
		if(uiOutlinerOpen("t:"))
			for(const TdShown &shown : tdShown){
				const TextDraw &td = (shown.map ? GetMapTextDraws() : GetTextDraws())[shown.index];
				UiOutlinerRow row = {};
				row.type = UiOutlinerRow::TEXTDRAW;
				row.depth = 1;
				row.textDraw = shown.index;
				row.mapTextDraw = shown.map;
				std::string text = td.text.substr(0, 32);
				std::replace(text.begin(), text.end(), '\n', ' ');
				row.label = std::string(ICON_FA_FONT " ") + (td.name[0] ? td.name : _("textdraw")) + "  " + text +
					(shown.map ? _("  (in the map, read-only)") : "");
				gOutliner.rows.push_back(row);
			}
	}
}

// Selects inst from a click on its row: Ctrl toggles, Shift adds the range.
static void
uiOutlinerClick(int rowIndex)
{
	ObjectInst *inst = gOutliner.rows[rowIndex].inst;
	ImGuiIO &io = ImGui::GetIO();
	gOutliner.selectionFromHere = true;
	if(io.KeyShift && gOutliner.anchor >= 0 && gOutliner.anchor < (int)gOutliner.rows.size()){
		if(!io.KeyCtrl)
			ClearSelection();
		int a = min(gOutliner.anchor, rowIndex), b = max(gOutliner.anchor, rowIndex);
		for(int i = a; i <= b; i++)
			if(gOutliner.rows[i].type == UiOutlinerRow::OBJECT)
				gOutliner.rows[i].inst->Select();
		return;
	}
	if(io.KeyCtrl){
		if(inst->m_selected) inst->Deselect(); else inst->Select();
	}else{
		ClearSelection();
		inst->Select();
	}
	gOutliner.anchor = rowIndex;
}

static void
uiOutlinerSetGroup(const std::vector<ObjectInst*> &insts, const char *group)
{
	UndoBeginGroup();
	for(ObjectInst *inst : insts){
		ObjectPawnProperties properties = *GetObjectPawnProperties(inst);
		if(strcmp(properties.group, group) == 0)
			continue;
		snprintf(properties.group, sizeof(properties.group), "%s", group);
		SetObjectPawnProperties(inst, properties);
	}
	UndoEndGroup();
}

static void
uiSelectedOrThis(ObjectInst *inst, std::vector<ObjectInst*> &out)
{
	out.clear();
	if(inst->m_selected)
		uiSelectedInstances(out);
	else
		out.push_back(inst);
}

// Copy materials / Paste materials: every slot of one object, textures,
// colours and material text, onto others, so the same look needs no hunting
// for the texture again.

static bool
uiMaterialSlotUsed(const ObjectMaterialOverride *m)
{
	return m && (m->active || m->textEnabled);
}

static void
uiCopyMaterials(ObjectInst *inst)
{
	if(inst == nil || !HasObjectMaterialOverrides(inst))
		return;
	for(int slot = 0; slot < MAX_PAWN_MATERIALS; slot++){
		const ObjectMaterialOverride *m = GetObjectMaterialOverride((const ObjectInst*)inst, slot);
		if(m)
			gMaterialClipboard[slot] = *m;
		else
			InitObjectMaterialOverride(&gMaterialClipboard[slot]);
	}
	gMaterialClipboardFull = true;
	ObjectDef *obj = GetObjectDef(inst->m_objectId);
	snprintf(gMaterialClipboardFrom, sizeof(gMaterialClipboardFrom), "%s", obj ? obj->m_name : "?");
	Toast(TOAST_SELECTION, _("Materials copied from %s"), gMaterialClipboardFrom);
}

static bool
uiCanTakeMaterials(ObjectInst *inst)
{
	return inst && !inst->m_isDeleted && !inst->m_isVehicle &&
		GetSampElementKind(inst) == SAMP_ELEMENT_OBJECT && IsPawnObjectEditable(inst);
}

// Onto every selected object (or inst when it isn't selected): the copied
// slots replace theirs and the slots left empty there are cleared. One undo step.
static int
uiPasteMaterials(ObjectInst *inst)
{
	if(!gMaterialClipboardFull)
		return 0;
	std::vector<ObjectInst*> targets;
	if(inst == nil || inst->m_selected){
		for(CPtrNode *p = selection.first; p; p = p->next)
			targets.push_back((ObjectInst*)p->item);
	}else
		targets.push_back(inst);
	int pasted = 0;
	UndoBeginGroup();
	for(ObjectInst *target : targets){
		if(!uiCanTakeMaterials(target))
			continue;
		for(int slot = 0; slot < MAX_PAWN_MATERIALS; slot++){
			if(uiMaterialSlotUsed(&gMaterialClipboard[slot]))
				SetObjectMaterialOverride(target, slot, gMaterialClipboard[slot], true);
			else if(uiMaterialSlotUsed(GetObjectMaterialOverride((const ObjectInst*)target, slot)))
				ClearObjectMaterialOverride(target, slot, true);
		}
		pasted++;
	}
	UndoEndGroup();
	if(pasted)
		Toast(TOAST_SELECTION, _("Materials pasted on %d object(s)"), pasted);
	return pasted;
}

static void
uiMaterialClipboardItems(ObjectInst *inst)
{
	if(uiMenuItem(ICON_FA_COPY, L("Copy Materials"), nil, false, HasObjectMaterialOverrides(inst)))
		uiCopyMaterials(inst);
	if(!HasObjectMaterialOverrides(inst))
		ImGui::SetItemTooltip("%s", _("This object has no textures, colours or material text of its own."));
	if(uiMenuItem(ICON_FA_PASTE, L("Paste Materials"), nil, false, gMaterialClipboardFull))
		uiPasteMaterials(inst);
	if(gMaterialClipboardFull)
		ImGui::SetItemTooltip(_("The textures, colours and material text of %s, on the selected objects."),
			gMaterialClipboardFrom);
	else
		ImGui::SetItemTooltip("%s", _("Copy an object's materials first (right-click it > Materials > Copy Materials)."));
}

// Right-click on a row: the selection, or this one when it isn't selected.
// The everyday commands first, in the order of Edit; this object's own
// actions next; finding and selections last, folded.
static void
uiOutlinerObjectMenu(ObjectInst *inst)
{
	bool inMap = IsInstInIplMapDocument(inst);
	bool editableObject = !inst->m_isVehicle && GetSampElementKind(inst) == SAMP_ELEMENT_OBJECT && IsPawnObjectEditable(inst);
	if((inMap || editableObject) && !inst->m_selected){
		gOutliner.selectionFromHere = true;
		ClearSelection();
		inst->Select();
	}
	// What was clicked, as a title.
	ObjectDef *def = GetObjectDef(inst->m_objectId);
	const char *name = GetObjectPawnProperties(inst)->name;
	int count = uiSelectionCount();
	if(count > 1)
		ImGui::TextDisabled(_("%d selected"), count);
	else
		ImGui::TextDisabled("%s", name[0] ? name : def ? def->m_name : "?");
	ImGui::Separator();
	uiConvertWorldObjectAction(inst, true);
	uiReplayParticlesAction(inst, true);
	auto findMenu = [&](){
		if(ImGui::BeginMenuEx(L("Find"), ICON_FA_MAGNIFYING_GLASS)){
			if(uiMenuItem(nil, L("Instances of This Model"))) uiOpenObjectDiscovery(inst->m_objectId, false);
			ImGui::SetItemTooltip("%s", _("Every place the game and this map use this model."));
			if(uiMenuItem(nil, L("Similar Models"))) uiOpenObjectDiscovery(inst->m_objectId, true);
			ImGui::EndMenu();
		}
	};
	if(!inMap){
		if(uiMenuItem(ICON_FA_CROSSHAIRS, L("Focus"))) inst->JumpTo();
		ImGui::Separator();
		findMenu();
		return;
	}
	if(uiMenuItem(ICON_FA_SCISSORS, L("Cut"), ShortcutLabel(SC_CUT))) uiRunShortcut(SC_CUT);
	if(uiMenuItem(ICON_FA_COPY, L("Copy"), ShortcutLabel(SC_COPY))) uiRunShortcut(SC_COPY);
	if(uiMenuItem(ICON_FA_CLONE, L("Duplicate"), ShortcutLabel(SC_DUPLICATE))) uiRunShortcut(SC_DUPLICATE);
	if(uiMenuItem(ICON_FA_TRASH, L("Delete"), ShortcutLabel(SC_DELETE))) uiRunShortcut(SC_DELETE);
	ImGui::Separator();
	if(uiMenuItem(ICON_FA_CROSSHAIRS, L("Focus"), ShortcutLabel(SC_FOCUS_SELECTION))) uiRunShortcut(SC_FOCUS_SELECTION);
	if(uiMenuItem(ICON_FA_EYE_SLASH, L("Hide"), ShortcutLabel(SC_HIDE_SELECTION))) uiRunShortcut(SC_HIDE_SELECTION);
	if(uiMenuItem(nil, L("Isolate"), ShortcutLabel(SC_ISOLATE_SELECTION))) uiRunShortcut(SC_ISOLATE_SELECTION);
	ImGui::Separator();
	if(uiMenuItem(ICON_FA_PEN, L("Rename Variable"), ShortcutLabel(SC_RENAME)))
		uiOutlinerStartRename(inst);
	if(uiMenuItem(ICON_FA_LAYER_GROUP, L("Group Selection..."), ShortcutLabel(SC_GROUP_SELECTION))) uiRequestGroupSelection();
	if(editableObject){
		int attachable = 0;
		for(CPtrNode *p = selection.first; p; p = p->next){
			ObjectInst *selected = (ObjectInst*)p->item;
			if(selected && !selected->m_isDeleted && !selected->m_isVehicle &&
			   GetSampElementKind(selected) == SAMP_ELEMENT_OBJECT && IsPawnObjectEditable(selected))
				attachable++;
		}
		if(uiMenuItem(ICON_FA_LINK, attachable > 1 ? L("Attach Selected to...") : L("Attach to...")))
			BeginAttachmentTargetPick();
		ImGui::SetItemTooltip("%s", _("Then click the object, vehicle or player to attach to."));
		if(ImGui::BeginMenuEx(L("Materials"), ICON_FA_PAINTBRUSH)){
			uiMaterialClipboardItems(inst);
			ImGui::EndMenu();
		}
	}
	ImGui::Separator();
	findMenu();
	if(ImGui::BeginMenuEx(L("Selections"), ICON_FA_STAR)){
		if(uiMenuItem(nil, L("Save Selection..."))) gOpenSaveSelection = true;
		if(!gSavedSelections.empty())
			ImGui::Separator();
		std::unordered_set<ObjectInst*> live = uiLiveInstances();
		for(size_t i = 0; i < gSavedSelections.size(); i++){
			ImGui::PushID((int)i);
			char number[16];
			snprintf(number, sizeof(number), "%d", uiSavedSelectionCount(gSavedSelections[i], live));
			if(ImGui::MenuItem(gSavedSelections[i].name.c_str(), number))
				uiSelectSavedSelection(gSavedSelections[i], ImGui::GetIO().KeyCtrl);
			ImGui::PopID();
		}
		ImGui::EndMenu();
	}
}

// The same menu on a right-click in the 3D view (handleTool opens it).
static int gViewportMenuInstance = -1;
static bool gOpenViewportMenu;

bool
OpenViewportObjectMenu(ObjectInst *inst)
{
	if(inst == nil || inst->m_isDeleted)
		return false;
	if(!inst->m_selected && IsInstInIplMapDocument(inst)){
		ClearSelection();
		inst->Select();
	}
	gViewportMenuInstance = inst->m_id;
	gOpenViewportMenu = true;
	return true;
}

static void
uiViewportObjectMenu(void)
{
	if(gOpenViewportMenu){
		ImGui::OpenPopup("##viewport_object");
		gOpenViewportMenu = false;
	}
	if(!ImGui::BeginPopup("##viewport_object"))
		return;
	ObjectInst *inst = GetInstanceByID(gViewportMenuInstance);
	if(inst && !inst->m_isDeleted)
		uiOutlinerObjectMenu(inst);
	else
		ImGui::CloseCurrentPopup();
	ImGui::EndPopup();
}

static void
uiOutlinerHeaderMenu(const UiOutlinerRow &row, bool *openRename, char *renameFrom, char *renameTo, size_t size)
{
	if(uiMenuItem(ICON_FA_ARROW_POINTER, L("Select All in Group"))){
		gOutliner.selectionFromHere = true;
		ClearSelection();
		for(ObjectInst *inst : row.members)
			inst->Select();
	}
	ImGui::Separator();
	if(uiMenuItem(ICON_FA_EYE_SLASH, L("Hide All")))
		for(ObjectInst *inst : row.members)
			SetInstanceHidden(inst, true);
	if(uiMenuItem(ICON_FA_EYE, L("Show All")))
		for(ObjectInst *inst : row.members)
			SetInstanceHidden(inst, false);
	if(row.dropTarget && !row.group.empty()){
		ImGui::Separator();
		if(uiMenuItem(ICON_FA_PEN, L("Rename Group..."))){
			snprintf(renameFrom, size, "%s", row.group.c_str());
			snprintf(renameTo, size, "%s", row.group.c_str());
			*openRename = true;
		}
	}
}

static void
uiMapObjectsList(void)
{
	// Toolbar, as an explorer's: search with its filters at the right end,
	// then how the list is sorted and which kinds it shows.
	auto toggle = [](const char *label, bool *on, const char *tip){
		// Flat; on, it hides rows: tinted with the warning colour.
		ImVec4 w = UiSemanticColor(UI_COLOR_WARNING);
		ImGui::PushStyleColor(ImGuiCol_Button, *on ? ImVec4(w.x, w.y, w.z, 0.25f) : ImVec4(0, 0, 0, 0));
		if(*on) ImGui::PushStyleColor(ImGuiCol_Text, w);
		if(ImGui::Button(label, ImVec2(ImGui::GetFrameHeight(), 0)))
			*on = !*on;
		ImGui::PopStyleColor(*on ? 2 : 1);
		ImGui::SetItemTooltip("%s", tip);
	};
	float spacing = ImGui::GetStyle().ItemSpacing.x;
	float toggles = (ImGui::GetFrameHeight() + 2.0f) * 2.0f;
	ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - toggles - spacing);
	// The long hint when it fits, else just "Search".
	const char *searchHint = _("Search name, model, ID, kind, variable");
	if(ImGui::CalcTextSize(searchHint).x + ImGui::GetStyle().FramePadding.x*2.0f > ImGui::GetContentRegionAvail().x - toggles)
		searchHint = _("Search");
	bool searching = gOutliner.search[0] != '\0';
	if(searching) ImGui::PushStyleColor(ImGuiCol_Border, UiSemanticColor(UI_COLOR_WARNING));
	ImGui::InputTextWithHint("##map_objects_search", searchHint,
		gOutliner.search, sizeof(gOutliner.search));
	if(searching) ImGui::PopStyleColor();
	ImGui::SetItemTooltip(_("Names, models, kinds, groups and comments; or IDs like 1337, 19000-19100."));
	ImGui::SameLine(0.0f, spacing);
	toggle(ICON_FA_EYE_SLASH "##hiddenonly", &gOutliner.hiddenOnly, _("Only hidden objects."));
	ImGui::SameLine(0.0f, 2.0f);
	toggle(ICON_FA_TRIANGLE_EXCLAMATION "##problemsonly", &gOutliner.problemsOnly, gMapCheckDone ?
		_("Only objects with a Map check problem.") : _("Only objects with a Map check problem. Runs Map check first."));

	// Groups | Kinds as one switch, the kind filter filling the rest.
	int mode = gOutliner.mode;
	ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(1.0f, ImGui::GetStyle().ItemSpacing.y));
	if(uiSegment(_("Groups"), mode == UI_OUTLINER_BY_GROUP)) gOutliner.mode = UI_OUTLINER_BY_GROUP;
	ImGui::SameLine();
	if(uiSegment(_("Kinds"), mode == UI_OUTLINER_BY_KIND)) gOutliner.mode = UI_OUTLINER_BY_KIND;
	ImGui::PopStyleVar();
	ImGui::SameLine(0.0f, spacing);
	const char *kindName = gOutliner.kind < 0 ? _("All kinds") : gOutliner.kind == UI_OUTLINER_VEHICLES ? _("Vehicles") :
		gOutliner.kind == UI_OUTLINER_TEXTDRAWS ? _("TextDraws") : _(GetSampElementKindName(gOutliner.kind));
	ImGui::SetNextItemWidth(-FLT_MIN);
	if(ImGui::BeginCombo("##kind", kindName)){
		if(ImGui::Selectable(_("All kinds"), gOutliner.kind < 0)) gOutliner.kind = -1;
		for(int k = 0; k <= UI_OUTLINER_TEXTDRAWS; k++){
			const char *name = k == UI_OUTLINER_VEHICLES ? _("Vehicles") : k == UI_OUTLINER_TEXTDRAWS ? _("TextDraws") :
				k == SAMP_ELEMENT_OBJECT ? _("Objects") : _(GetSampElementKindName(k));
			if(ImGui::Selectable(name, gOutliner.kind == k)) gOutliner.kind = k;
		}
		ImGui::EndCombo();
	}
	if(gOutliner.problemsOnly && !gMapCheckDone){
		RunMapCheck(gPawnSaveFormat, &gMapCheck, true);
		gMapCheckDone = true;
		gOutliner.builtKey.clear();
	}

	// Rebuild when what the rows show may have changed. Gizmo and brush drags
	// change the sequence every frame, so while a button is held they wait.
	char key[256];
	snprintf(key, sizeof(key), "%d|%s|%d|%d|%d|%d|%d|%d|%u|%d|%zu", gOutliner.mode, gOutliner.search, gOutliner.kind,
		gOutliner.hiddenOnly, gOutliner.problemsOnly, gOutliner.closedVersion, CountHiddenInstances(),
		gMapCheckDone ? (int)gMapCheck.items.size() : -1, TextDrawsChangeSeq(), (int)GetMapTextDraws().size(),
		(size_t)instances.first);
	uint32 seq = GetLatestChangeSeq();
	double now = ImGui::GetTime();
	bool dragging = ImGui::IsMouseDown(ImGuiMouseButton_Left) || ImGui::IsMouseDown(ImGuiMouseButton_Right);
	if(gOutliner.builtKey != key || (seq != gOutliner.builtSeq && (!dragging || now - gOutliner.builtTime > 0.25))){
		uiOutlinerRebuild();
		gOutliner.builtKey = key;
		gOutliner.builtSeq = seq;
		gOutliner.builtTime = now;
		if(gOutliner.anchor >= (int)gOutliner.rows.size())
			gOutliner.anchor = -1;
	}
	if(gOutliner.removedWorld)
		ImGui::TextDisabled(_("%d shown, GTA buildings removed: %d"), gOutliner.numObjects, gOutliner.removedWorld);
	else
		ImGui::TextDisabled(_("%d shown"), gOutliner.numObjects);

	// A selection made in the viewport: open its header and scroll to it.
	uint64 signature = uiSelectionSignature();
	int scrollTo = -1;
	if(signature != gOutliner.selectionSeen){
		gOutliner.selectionSeen = signature;
		if(!gOutliner.selectionFromHere && selection.first){
			ObjectInst *first = (ObjectInst*)selection.first->item;
			for(size_t i = 0; i < gOutliner.rows.size() && scrollTo < 0; i++){
				const UiOutlinerRow &row = gOutliner.rows[i];
				if(row.type == UiOutlinerRow::OBJECT && row.inst == first)
					scrollTo = (int)i;
				else if(row.type == UiOutlinerRow::HEADER && !uiOutlinerOpen(row.key) &&
				        std::find(row.members.begin(), row.members.end(), first) != row.members.end()){
					gOutliner.closed.erase(row.key);
					gOutliner.closedVersion++;
					gOutliner.selectionSeen = 0;	// look again once it is open
				}
			}
		}
		gOutliner.selectionFromHere = false;
	}

	static char renameFrom[PAWN_OBJECT_GROUP_LEN];
	static char renameTo[PAWN_OBJECT_GROUP_LEN];
	bool openRename = false;
	// Room at the sides for half a spacing: a selectable row reaches that far
	// past its column, past the edge of a child with no padding.
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(floorf(ImGui::GetStyle().ItemSpacing.x * 0.5f), 0.0f));
	ImGui::BeginChild("##map_objects_tree", UiFillRest(UiListMinHeight()), ImGuiChildFlags_AlwaysUseWindowPadding);
	ImGui::PopStyleVar();
	gOutliner.hovered = ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows);
	if(gOutliner.scrollToRenaming){
		gOutliner.scrollToRenaming = false;
		for(size_t i = 0; i < gOutliner.rows.size(); i++)
			if(gOutliner.rows[i].type == UiOutlinerRow::OBJECT && gOutliner.rows[i].inst->m_id == gOutliner.renaming)
				scrollTo = (int)i;
	}
	float rowHeight = ImGui::GetTextLineHeightWithSpacing();
	if(scrollTo >= 0){
		float y = scrollTo * rowHeight;
		if(y < ImGui::GetScrollY() || y > ImGui::GetScrollY() + ImGui::GetWindowHeight() - rowHeight * 2.0f)
			ImGui::SetScrollY(max(0.0f, y - ImGui::GetWindowHeight() / 3.0f));
	}
	float indent = ImGui::GetFontSize() * 1.1f;
	float startX = ImGui::GetCursorPosX();
	ImGuiListClipper clipper;
	clipper.Begin((int)gOutliner.rows.size(), rowHeight);
	if(scrollTo >= 0)
		clipper.IncludeItemByIndex(scrollTo);
	while(clipper.Step())
		for(int i = clipper.DisplayStart; i < clipper.DisplayEnd; i++){
			UiOutlinerRow &row = gOutliner.rows[i];
			ImGui::PushID(i);
			ImGui::SetCursorPosX(startX + row.depth * indent);
			if(row.type == UiOutlinerRow::HEADER){
				bool open = uiOutlinerOpen(row.key);
				char label[PAWN_OBJECT_GROUP_LEN + 48];
				snprintf(label, sizeof(label), "%s (%d)###%s", row.label.c_str(), row.count, row.key.c_str());
				ImGui::SetNextItemOpen(open);
				bool nowOpen = ImGui::TreeNodeEx(label, ImGuiTreeNodeFlags_NoTreePushOnOpen |
					ImGuiTreeNodeFlags_SpanAvailWidth);
				if(nowOpen != open){
					if(nowOpen) gOutliner.closed.erase(row.key); else gOutliner.closed.insert(row.key);
					gOutliner.closedVersion++;
				}
				if(row.dropTarget){
					ImGui::SetItemTooltip(_("Drop objects here to move them into this group."));
					if(ImGui::BeginDragDropTarget()){
						if(const ImGuiPayload *payload = ImGui::AcceptDragDropPayload("HAUMEA_OUTLINER")){
							ObjectInst *dragged = GetInstanceByID(*(const int32*)payload->Data);
							if(dragged){
								std::vector<ObjectInst*> moved;
								uiSelectedOrThis(dragged, moved);
								uiOutlinerSetGroup(moved, row.group.c_str());
							}
						}
						ImGui::EndDragDropTarget();
					}
				}
				if(ImGui::BeginPopupContextItem("##header")){
					uiOutlinerHeaderMenu(row, &openRename, renameFrom, renameTo, sizeof(renameFrom));
					ImGui::EndPopup();
				}
			}else if(row.type == UiOutlinerRow::OBJECT){
				ObjectInst *inst = row.inst;
				// Hide in the viewport (editor-only, never saved).
				bool hidden = IsInstanceHidden(inst);
				if(ImGui::SmallButton(hidden ? ICON_FA_EYE_SLASH "##hide" : ICON_FA_EYE "##hide"))
					SetInstanceHidden(inst, !hidden);
				ImGui::SetItemTooltip("%s", hidden ? _("Hidden in the viewport. Click to show it.") :
					_("Hide in the viewport. Only the editor hides it; the map keeps it."));
				ImGui::SameLine();
				if(row.problem){
					ImGui::TextColored(UiSemanticColor(UI_COLOR_WARNING), ICON_FA_TRIANGLE_EXCLAMATION);
					ImGui::SetItemTooltip("%s", row.problem);
					ImGui::SameLine();
				}
				if(gOutliner.renaming == inst->m_id){
					if(gOutliner.renameFocus){
						ImGui::SetKeyboardFocusHere();
						gOutliner.renameFocus = false;
					}
					ImGui::SetNextItemWidth(-1.0f);
					bool enter = ImGui::InputTextWithHint("##rename", _("variable (empty: automatic)"),
						gOutliner.renameBuffer, sizeof(gOutliner.renameBuffer), ImGuiInputTextFlags_EnterReturnsTrue);
					if(enter){
						const char *name = gOutliner.renameBuffer;
						if(name[0] && !IsValidPawnObjectName(name))
							Toast(TOAST_SELECTION, _("\"%s\" isn't a Pawn variable name"), name);
						else if(name[0] && FindObjectByPawnName(name, inst))
							Toast(TOAST_SELECTION, _("Another object is already called %s"), name);
						else{
							ObjectPawnProperties properties = *GetObjectPawnProperties(inst);
							snprintf(properties.name, sizeof(properties.name), "%s", name);
							SetObjectPawnProperties(inst, properties);
						}
						gOutliner.renaming = -1;
					}else if(ImGui::IsItemDeactivated())
						gOutliner.renaming = -1;	// Esc or a click elsewhere
				}else{
					if(hidden)
						ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
					bool clicked = ImGui::Selectable(row.label.c_str(), inst->m_selected,
						ImGuiSelectableFlags_AllowDoubleClick | ImGuiSelectableFlags_SpanAvailWidth);
					if(hidden)
						ImGui::PopStyleColor();
					if(clicked){
						uiOutlinerClick(i);
						if(ImGui::IsMouseDoubleClicked(0))
							FocusSelection();
					}
					if(ImGui::IsItemHovered())
						uiMarkObjectInWorld(inst);
					const ObjectPawnProperties *properties = GetObjectPawnProperties(inst);
					if(properties->comment[0])
						ImGui::SetItemTooltip("%s", properties->comment);
					if(ImGui::BeginDragDropSource()){
						int32 id = inst->m_id;
						ImGui::SetDragDropPayload("HAUMEA_OUTLINER", &id, sizeof(id));
						int count = inst->m_selected ? uiSelectionCount() : 1;
						if(count > 1)
							ImGui::Text(_("%d objects"), count);
						else
							ImGui::TextUnformatted(row.label.c_str());
						ImGui::EndDragDropSource();
					}
					if(ImGui::BeginPopupContextItem("##object")){
						uiOutlinerObjectMenu(inst);
						ImGui::EndPopup();
					}
				}
			}else if(row.type == UiOutlinerRow::NOTE){
				ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
				std::string label = "\xc2\xb7 " + row.label;	// a middle dot, in every font
				if(ImGui::Selectable(label.c_str(), false) && !row.refs.empty()){
					gOutliner.selectionFromHere = true;
					ClearSelection();
					for(ObjectInst *ref : row.refs)
						ref->Select();
				}
				ImGui::PopStyleColor();
				if(!row.refs.empty())
					ImGui::SetItemTooltip(_("Click to select it."));
			}else if(row.mapTextDraw){
				ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
				if(ImGui::Selectable(row.label.c_str(), false))
					EnterTextDrawMode();
				ImGui::PopStyleColor();
				ImGui::SetItemTooltip(_("Saved with the map as it is. Move it to a textdraw file to edit it:\n"
					"TextDraws > Move to a separate file."));
			}else{
				if(ImGui::Selectable(row.label.c_str(), false))
					SelectTextDraw(row.textDraw);
				ImGui::SetItemTooltip(_("Opens it in TextDraw mode."));
			}
			ImGui::PopID();
		}
	clipper.End();
	if(gOutliner.rows.empty())
		ImGui::TextDisabled("%s", gOutliner.search[0] || gOutliner.kind >= 0 || gOutliner.hiddenOnly || gOutliner.problemsOnly ?
			_("Nothing matches.") : _("Nothing placed yet. Pick an object in the Asset Browser and click Place."));
	ImGui::EndChild();

	if(openRename)
		ImGui::OpenPopup(L("Rename group"));
	if(ImGui::BeginPopupModal(L("Rename group"), nil, ImGuiWindowFlags_AlwaysAutoResize)){
		UiInputText(_("Name"), renameTo, sizeof(renameTo));
		if((uiDialogButtonsStart(2), uiDialogPrimary(_("Rename")))){
			std::vector<ObjectInst*> members;
			for(CPtrNode *p = instances.first; p; p = p->next){
				ObjectInst *inst = (ObjectInst*)p->item;
				if(inst->m_pawnProperties && strcmp(inst->m_pawnProperties->group, renameFrom) == 0)
					members.push_back(inst);
			}
			uiOutlinerSetGroup(members, renameTo);
			ImGui::CloseCurrentPopup();
		}
		ImGui::SameLine();
		if(uiDialogSecondary(_("Cancel")))
			ImGui::CloseCurrentPopup();
		ImGui::EndPopup();
	}

	// "Group selected": a new or existing group for the whole selection.
	static char groupName[PAWN_OBJECT_GROUP_LEN];
	if(gOutliner.openGroupPopup){
		gOutliner.openGroupPopup = false;
		if(selection.first){
			snprintf(groupName, sizeof(groupName), "%s",
				GetObjectPawnProperties((ObjectInst*)selection.first->item)->group);
			ImGui::OpenPopup(L("Group selected"));
		}else
			Toast(TOAST_SELECTION, _("Select what to group first"));
	}
	if(ImGui::BeginPopupModal(L("Group selected"), nil, ImGuiWindowFlags_AlwaysAutoResize)){
		if(ImGui::IsWindowAppearing())
			ImGui::SetKeyboardFocusHere();
		uiGroupPicker(_("Group"), groupName, sizeof(groupName));
		ImGui::SetItemTooltip(_("Pick a group or type a new name. Empty: ungrouped."));
		bool enter = ImGui::IsKeyPressed(ImGuiKey_Enter) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter);
		if((uiDialogButtonsStart(2), uiDialogPrimary(_("Group"))) || enter){
			std::vector<ObjectInst*> selected;
			uiSelectedInstances(selected);
			uiOutlinerSetGroup(selected, groupName);
			ImGui::CloseCurrentPopup();
		}
		ImGui::SameLine();
		if(uiDialogSecondary(_("Cancel")))
			ImGui::CloseCurrentPopup();
		ImGui::EndPopup();
	}
}

static void
uiMapObjectsWindow(void)
{
	uiDefaultPanelLayout(PANEL_RIGHT_BOTTOM);
	uiNextPanelSizeConstraints();
	if(ImGui::Begin(LI(ICON_FA_LAYER_GROUP, "Map Objects"), &showMapObjectsWindow)){
		uiFitItemsToPanel();
		RadarArtLayersOutliner();
		uiMapObjectsList();
	}
	ImGui::End();
}

static void
uiDiffWindow(void)
{
	ImGuiWindowFlags flags = UiPlaceToolWindow(LI(ICON_FA_CODE_COMPARE, "Changes for Pawn Export"), 32.0f, false);
	ImGui::Begin(LI(ICON_FA_CODE_COMPARE, "Changes for Pawn Export"), &showDiffWindow, flags);
	uiFitItemsToPanel();

	// Count changes by category
	int numAdded = 0, numDeleted = 0, numMoved = 0, numRotated = 0, numModel = 0, numMaterial = 0, numRestored = 0;
	for(CPtrNode *p = instances.first; p; p = p->next){
		ObjectInst *inst = (ObjectInst*)p->item;
		if(!IsPawnObjectSelectable(inst))
			continue;
		int flags = GetInstanceDiffFlags(inst);
		if(flags & DIFF_ADDED)    numAdded++;
		if(flags & DIFF_DELETED)  numDeleted++;
		if(flags & DIFF_MOVED)    numMoved++;
		if(flags & DIFF_ROTATED)  numRotated++;
		if(flags & DIFF_MODEL)    numModel++;
		if(flags & DIFF_MATERIAL) numMaterial++;
		if(flags & DIFF_RESTORED) numRestored++;
	}

	int total = numAdded + numDeleted + numMoved + numRotated + numModel + numMaterial + numRestored;
	const std::vector<PawnAreaRemoval> &areas = GetPawnAreaRemovals();
	numDeleted += (int)areas.size();
	total += (int)areas.size();
	if(total == 0){
		ImGui::Spacing();
		ImGui::TextDisabled(_("No changes requiring Pawn export."));
		ImGui::End();
		return;
	}

	// Which changes to list, each kind with its count; only the kinds there are.
	struct DiffChoice { int filter; const char *name; int count; };
	const DiffChoice choices[] = {
		{ 0, _("All"), total }, { DIFF_ADDED, _("Added"), numAdded }, { DIFF_DELETED, _("Deleted"), numDeleted },
		{ DIFF_MOVED, _("Moved"), numMoved }, { DIFF_ROTATED, _("Rotated"), numRotated },
		{ DIFF_MODEL, _("Model ID"), numModel }, { DIFF_MATERIAL, _("Material"), numMaterial },
		{ DIFF_RESTORED, _("Restored"), numRestored },
	};
	{
		static char labels[IM_ARRAYSIZE(choices)][64];
		const char *shown[IM_ARRAYSIZE(choices)];
		int filters[IM_ARRAYSIZE(choices)], n = 0, current = 0;
		for(const DiffChoice &c : choices){
			if(c.filter != 0 && c.count == 0)
				continue;
			snprintf(labels[n], sizeof(labels[n]), "%s %d###diff%d", c.name, c.count, c.filter);
			shown[n] = labels[n];
			filters[n] = c.filter;
			if(c.filter == gDiffFilter)
				current = n;
			n++;
		}
		if(UiSegmented("##diff_filter", shown, n, &current, false) || filters[current] != gDiffFilter)
			gDiffFilter = filters[current];
	}
	ImGui::Spacing();

	// Collect changed instances into temp array for sorting
	std::vector<ObjectInst*> changed, deleted;
	for(CPtrNode *p = instances.first; p; p = p->next){
		ObjectInst *inst = (ObjectInst*)p->item;
		if(!IsPawnObjectSelectable(inst))
			continue;
		int flags = GetInstanceDiffFlags(inst);
		if(flags & DIFF_DELETED)
			deleted.push_back(inst);
		if(flags != 0 && (gDiffFilter == 0 || (flags & gDiffFilter)))
			changed.push_back(inst);
	}

	// Most recent first
	std::stable_sort(changed.begin(), changed.end(), [](const ObjectInst *a, const ObjectInst *b){
		return a->m_changeSeq > b->m_changeSeq;
	});

	// What to bring back, after the list is drawn.
	std::vector<ObjectInst*> restore;
	PawnAreaRemoval restoreArea = {};
	bool restoreAll = false, restoreTheArea = false;
	if((gDiffFilter == 0 || gDiffFilter == DIFF_DELETED) && numDeleted > 0){
		restoreAll = ImGui::Button(LI(ICON_FA_ROTATE_LEFT, "Restore all deleted"));
		ImGui::SetItemTooltip("%s", _("Brings back everything deleted or removed. Undo takes it back."));
	}
	// At the right end of a deleted row.
	auto restoreButton = []{
		const char *label = _("Restore");
		ImGui::SameLine(ImGui::GetWindowContentRegionMax().x - ImGui::CalcTextSize(label).x -
			ImGui::GetStyle().FramePadding.x*2.0f);
		bool pressed = ImGui::SmallButton(label);
		ImGui::SetItemTooltip("%s", _("Brings it back: the saved map no longer removes it."));
		return pressed;
	};

	ImGui::BeginChild("DiffList", UiFillRest(UiListMinHeight()), true);
	if(gDiffFilter == 0 || gDiffFilter == DIFF_DELETED)
		for(size_t i = 0; i < areas.size(); i++){
			ImGui::PushID((int)i);
			ImGui::PushStyleColor(ImGuiCol_Text, UiSemanticColor(UI_COLOR_ERROR));
			ImGui::AlignTextToFramePadding();
			ImGui::Text(_("-   Every building within %.1f m of %.1f, %.1f, %.1f"), areas[i].radius,
				areas[i].x, areas[i].y, areas[i].z);
			ImGui::PopStyleColor();
			if(restoreButton()){
				restoreArea = areas[i];
				restoreTheArea = true;
			}
			ImGui::PopID();
		}
	ImGuiListClipper clipper;
	clipper.Begin((int)changed.size());
	while(clipper.Step())
	for(int i = clipper.DisplayStart; i < clipper.DisplayEnd; i++){
		ObjectInst *inst = changed[i];
		int flags = GetInstanceDiffFlags(inst);
		ObjectDef *obj = GetObjectDef(inst->m_objectId);
		const char *name = obj ? obj->m_name : "???";

		// Build prefix string from flags
		char prefix[8] = "";
		ImVec4 color = ImVec4(1,1,1,1);
		if(flags & DIFF_ADDED){
			strcat(prefix, "+");
			if(flags & DIFF_MATERIAL) strcat(prefix, "T");
			if(flags & DIFF_PROPERTIES) strcat(prefix, "P");
			color = ImVec4(0.3f, 1.0f, 0.3f, 1.0f);
		}else if(flags & DIFF_DELETED){
			strcat(prefix, "-");
			color = UiSemanticColor(UI_COLOR_ERROR);
		}else if(flags & DIFF_RESTORED){
			strcat(prefix, "U");
			color = ImVec4(0.5f, 1.0f, 0.5f, 1.0f);
		}else{
			if(flags & DIFF_MOVED)  strcat(prefix, "M");
			if(flags & DIFF_ROTATED) strcat(prefix, "R");
			if(flags & DIFF_MODEL)   strcat(prefix, "I");
			if(flags & DIFF_MATERIAL) strcat(prefix, "T");
			if(flags & DIFF_PROPERTIES) strcat(prefix, "P");
			color = ImVec4(1.0f, 1.0f, 0.3f, 1.0f);
			if(flags == DIFF_ROTATED)
				color = ImVec4(0.3f, 0.7f, 1.0f, 1.0f);
		}

		char buf[256];
		if(flags & DIFF_MODEL){
			snprintf(buf, sizeof(buf), _("%-3s %-20s  Model ID %d -> %d"), prefix, name,
				PawnModelId(inst->m_savedObjectId), PawnModelId(inst->m_objectId));
		}else if(flags & DIFF_MOVED){
			float dist = length(sub(inst->m_translation, inst->m_savedTranslation));
			snprintf(buf, sizeof(buf), "%-3s %-20s  %.1f, %.1f, %.1f  (%.1fm)",
				prefix, name,
				inst->m_translation.x, inst->m_translation.y, inst->m_translation.z,
				dist);
		}else if(flags & DIFF_ROTATED){
			float dot = GetQuaternionSimilarity(inst->m_rotation, inst->m_savedRotation);
			float angleDeg = 2.0f * acosf(dot) * (180.0f / 3.14159265f);
			snprintf(buf, sizeof(buf), _("%-3s %-20s  %.1f, %.1f, %.1f  (%.1f deg)"),
				prefix, name,
				inst->m_translation.x, inst->m_translation.y, inst->m_translation.z,
				angleDeg);
		}else if(flags & DIFF_MATERIAL){
			snprintf(buf, sizeof(buf), _("%-3s %-20s  material override(s)"), prefix, name);
		}else{
			snprintf(buf, sizeof(buf), "%-3s %-20s  %.1f, %.1f, %.1f",
				prefix, name,
				inst->m_translation.x, inst->m_translation.y, inst->m_translation.z);
		}

		ImGui::PushStyleColor(ImGuiCol_Text, color);
		ImGui::PushID(inst);
		ImGui::SetNextItemAllowOverlap();
		if(ImGui::Selectable(buf)){
			inst->Select();
		}
		bool hovered = ImGui::IsItemHovered();
		ImGui::PopStyleColor();
		if((flags & DIFF_DELETED) && restoreButton())
			restore.push_back(inst);
		ImGui::PopID();

		if(hovered){
			inst->m_highlight = HIGHLIGHT_HOVER;
			MarkInstTouched(inst);
			if(ImGui::IsMouseDoubleClicked(0))
				inst->JumpTo();
		}
	}
	ImGui::EndChild();

	ImGui::End();

	if(restoreAll || restoreTheArea || !restore.empty()){
		UndoBeginGroup();
		int restored = restoreTheArea ? RestorePawnAreaRemoval(restoreArea) :
			RestoreDeletedInstances(restoreAll ? deleted : restore);
		if(restoreAll)	// the areas with nothing in them
			while(!GetPawnAreaRemovals().empty())
				restored += RestorePawnAreaRemoval(GetPawnAreaRemovals()[0]);
		UndoEndGroup();
		Toast(TOAST_DELETE, _("Restored %d object(s)"), restored);
	}
}

bool
InPawnIdeMode(void)
{
 return showPawnCodeWindow && !InTextDrawMode();
}

bool
InClientScreensMode(void)
{
	return gClientScreensMode && !showPawnCodeWindow && !InTextDrawMode();
}

// The 3D view and its panels are the editor in use.
bool
InMapMode(void)
{
	return GetEditorWorkspaceMode() == 0;
}

// The editor in use, like the menu bar's tile: 0 the map, 1 TextDraws, 2 the
// Pawn IDE, 3 Client Screens.
void
SetEditorWorkspaceMode(int mode)
{
	gClientScreensMode = mode == 3;
	showPawnCodeWindow = mode == 2;
	if(mode == 1)
		EnterTextDrawMode();
	else
		ExitTextDrawMode();
}

int
GetEditorWorkspaceMode(void)
{
	return InTextDrawMode() ? 1 : InPawnIdeMode() ? 2 : InClientScreensMode() ? 3 : 0;
}

// Workspace navigation shares the menu bar; panel tabs keep their own docks.
static void
uiWorkspaceNavigation(void)
{
	bool hintChanged = false;
	if(InTextDrawMode()){
		showPawnCodeWindow = false;
		if(gShowTextDrawsHint){ gShowTextDrawsHint = false; hintChanged = true; }
	}
	if(InPawnIdeMode() && gShowCodeHint){ gShowCodeHint = false; hintChanged = true; }
	if(InTextDrawMode() || InPawnIdeMode()) gClientScreensMode = false;	// opened some other way
	// One tile, the editor in use; a click lists the editors to switch to.
	static const char *ids[] = { "Map", "TextDraws", "Code", "Client Screens" };
	static const char *names[] = { N_("Map"), N_("TextDraws"), N_("Code"), N_("Client Screens") };
	static const char *shortNames[] = { N_("Map"), N_("TextDraws"), N_("Code"), N_("Screens") };
	static const char *icons[] = { ICON_FA_GLOBE, ICON_FA_FONT, ICON_FA_CODE, ICON_FA_LIST };	// in the list's text
	static const char *tileIcons[] = { LU_GLOBE, LU_TYPE, LU_CODE_XML, LU_PRESENTATION };	// on the tile
	static const int order[] = { 0, 1, 3, 2 };
	int mode = GetEditorWorkspaceMode();
	char label[64];
	snprintf(label, sizeof(label), "%s " ICON_FA_CARET_DOWN, _(shortNames[mode]));
	ImVec2 tileAt = ImGui::GetCursorScreenPos();
	// One width whichever editor it names, so nothing after it moves on a switch.
	gRibbonTileMinWidth = 0.0f;
	for(int i = 0; i < 4; i++){
		char other[64];
		snprintf(other, sizeof(other), "%s " ICON_FA_CARET_DOWN, _(shortNames[i]));
		gRibbonTileMinWidth = std::max(gRibbonTileMinWidth, uiRibbonTileWidth(other));
	}
	bool editorClicked = uiRibbonTile("editor", tileIcons[mode], label, _("Switch between the map, TextDraws, Client Screens and Code editors."));
	gRibbonTileMinWidth = 0.0f;
	if(editorClicked)
		ImGui::OpenPopup("##editors");
	// The "new" dots sit on the tile until the list shows them by their editor.
	ImVec2 corner(ImGui::GetItemRectMax().x, ImGui::GetItemRectMin().y);
	gTextDrawsHintAnchor = gCodeHintAnchor = corner;
	ImGui::SetNextWindowPos(ImVec2(tileAt.x, ImGui::GetItemRectMax().y + 2.0f));
	if(ImGui::BeginPopup("##editors")){
		for(int i : order){
			char item[96];
			snprintf(item, sizeof(item), "%s  %s###%s", icons[i], _(names[i]), ids[i]);
			bool clicked = ImGui::Selectable(item, mode == i, 0, ImVec2(ImGui::GetFontSize()*10.0f, 0.0f));
			if(clicked){
				SetEditorWorkspaceMode(i);
				if(i == 1 && gShowTextDrawsHint){ gShowTextDrawsHint = false; hintChanged = true; }
				if(i == 2 && gShowCodeHint){ gShowCodeHint = false; hintChanged = true; }
			}
			if(i == 3)
				ImGui::SetItemTooltip("%s", _("Dialogs, menus, game text and chat messages: designed as the player sees them, saved as Pawn."));
			if(i == 1 || i == 2){
				ImVec2 anchor(ImGui::GetItemRectMax().x, ImGui::GetItemRectMin().y);
				// Right-click hides the "new" dot without opening the editor.
				bool &dot = i == 1 ? gShowTextDrawsHint : gShowCodeHint;
				if(dot && ImGui::IsItemClicked(ImGuiMouseButton_Right)){
					dot = false;
					hintChanged = true;
				}
				const char *dotTip = dot ? _("Right-click to hide the new dot.") : "";
				if(i == 1){
					gTextDrawsHintAnchor = anchor;
					ImGui::SetItemTooltip("%s%s%s", _("TextDraw mode: edit the textdraw file on a canvas instead of the world."),
						dot ? "\n" : "", dotTip);
				}else{
					gCodeHintAnchor = anchor;
					ImGui::SetItemTooltip("%s%s%s", ShortcutLabel(SC_WINDOW_PAWN_CODE), dot ? "\n" : "", dotTip);
				}
			}
		}
		ImGui::EndPopup();
	}
	if(hintChanged) saveSaveSettings();
}


// For UI scripts: whether TextDraws (0) or Code (1) still shows its dot.
bool
WorkspaceNewDotShown(int which)
{
	return which == 0 ? gShowTextDrawsHint : gShowCodeHint;
}

// A new editor (TextDraws, Code) gets a small yellow dot on its button's
// corner until it is first opened: a badge, so it never covers the bars.
static void
uiNewWorkspaceDot(ImVec2 corner)
{
	static double appeared = -1.0;
	if(appeared < 0.0) appeared = ImGui::GetTime();
	double age = ImGui::GetTime() - appeared;
	// A few pulses, then it stays still.
	float pulse = age < 6.0 ? 0.5f + 0.5f*(float)std::sin(age * 3.141592653589793 * 1.5) : 1.0f;
	float r = ImGui::GetFontSize() * 0.22f;
	ImVec2 c(corner.x - r - 1.0f, corner.y + r + 1.0f);
	ImDrawList *draw = ImGui::GetForegroundDrawList();
	draw->AddCircleFilled(c, r + 1.5f, ImGui::GetColorU32(ImGuiCol_MenuBarBg));
	draw->AddCircleFilled(c, r, IM_COL32(255, 213, 79, (int)(155 + 100*pulse)));
}

static void
uiWorkspaceNewHints(void)
{
	if((!gShowTextDrawsHint && !gShowCodeHint) || !isSA() || !InMapMode() || StartScreenOpen())
		return;
	if(gShowTextDrawsHint) uiNewWorkspaceDot(gTextDrawsHintAnchor);
	if(gShowCodeHint) uiNewWorkspaceDot(gCodeHintAnchor);
}


// Objects and removed buildings in the map, recounted when the scene changes.
static void
countMapContents(int *objects, int *removed)
{
	static uint32 countedSeq = 0xFFFFFFFFu;
	static int cachedObjects, cachedRemoved;
	uint32 seq = GetLatestChangeSeq();
	if(seq != countedSeq){
		cachedObjects = cachedRemoved = 0;
		for(CPtrNode *p = instances.first; p; p = p->next){
			ObjectInst *inst = (ObjectInst*)p->item;
			if(!PawnObjectNeedsExport(inst))
				continue;
			if(inst->m_isDeleted)
				cachedRemoved++;
			else
				cachedObjects++;
		}
		countedSeq = seq;
	}
	*objects = cachedObjects;
	*removed = cachedRemoved;
}

// Bottom bar: the frame rate on the left; the map's state on the right.
static void
uiStatusBar(void)
{
	ImGuiIO &io = ImGui::GetIO();
	// A side bar, so panels and the dock space stop above it.
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10.0f, 5.0f));
	ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
	ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(6.0f, 0.0f));
	ImGui::PushStyleColor(ImGuiCol_WindowBg, ImGui::GetStyleColorVec4(ImGuiCol_MenuBarBg));
	ImGui::BeginViewportSideBar("##StatusBar", ImGui::GetMainViewport(), ImGuiDir_Down, uiStatusBarHeight(),
		ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoDecoration |
		ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoBringToFrontOnFocus);
	ImGui::PopStyleColor();
	ImGui::PopStyleVar(3);
	{
		ImVec2 lo = ImGui::GetWindowPos();
		ImGui::GetWindowDrawList()->AddLine(lo, ImVec2(lo.x + ImGui::GetWindowWidth(), lo.y), ImGui::GetColorU32(ImGuiCol_Separator));
	}

	int objects, removed;
	countMapContents(&objects, &removed);
	char removedText[32] = "";
	if(removed > 0)
		snprintf(removedText, sizeof(removedText), _(", %d removed"), removed);
	char objectsText[64], countText[32];
	snprintf(countText, sizeof(countText), _("%d objects"), objects);
	snprintf(objectsText, sizeof(objectsText), "%s%s", countText, removedText);
	bool unsaved = mapHasUnsavedChanges();
	const char *savedText = unsaved ? _("Unsaved changes") : _("Saved");
	char fps[32];
	snprintf(fps, sizeof(fps), _("%.0f FPS"), io.Framerate);
	ImGui::TextDisabled("%s", fps);
	// Haumea's RAM, amber when the computer is running out.
	const MemoryUse &memory = GetMemoryUse();
	if(memory.used > 0){
		const double MB = 1024.0*1024.0, GB = MB*1024.0;
		bool low = memory.total > 0 && memory.available > 0 && memory.available < memory.total/16;
		char text[64];
		snprintf(text, sizeof(text), _("RAM %.0f MB"), memory.used/MB);
		ImGui::SameLine(0.0f, ImGui::GetFontSize());
		ImGui::TextColored(low ? UiSemanticColor(UI_COLOR_WARNING) : ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled), "%s", text);
		if(ImGui::BeginItemTooltip()){
			ImGui::Text(_("Haumea uses %.0f MB of RAM, at most %.0f MB since it started."), memory.used/MB, memory.peak/MB);
			if(memory.total > 0)
				ImGui::Text(_("The computer has %.1f GB, %.1f GB of it free."), memory.total/GB, memory.available/GB);
			if(low)
				ImGui::TextColored(UiSemanticColor(UI_COLOR_WARNING), "%s", _("Almost full: save your map, and close what you don't need."));
			ImGui::EndTooltip();
		}
	}

	// Hidden objects (H / Shift+H), with a way back.
	int hidden = CountHiddenInstances();
	char hiddenText[48];
	snprintf(hiddenText, sizeof(hiddenText), TI(ICON_FA_EYE_SLASH, "%d hidden"), hidden);
	// Errors the user hasn't seen in the Log yet.
	int newErrors;
	{
		std::lock_guard<std::mutex> lock(gLogMutex);
		newErrors = showLogWindow ? 0 : gLogErrors - gLogSeenErrors;
	}
	char errorsText[48];
	snprintf(errorsText, sizeof(errorsText), TI(ICON_FA_TRIANGLE_EXCLAMATION, "%d errors"), newErrors);

	// Right: segments split by thin lines.
	float gap = ImGui::GetFontSize() * 1.2f;
	float right = ImGui::CalcTextSize(currentMapName()).x + ImGui::GetFontSize()*0.5f + ImGui::CalcTextSize(savedText).x +
		gap + ImGui::CalcTextSize(objectsText).x;
	if(newErrors > 0)
		right += ImGui::CalcTextSize(errorsText).x + gap;
	if(hidden > 0)
		right += ImGui::CalcTextSize(hiddenText).x + ImGui::CalcTextSize(_("Show all")).x +
			ImGui::GetStyle().FramePadding.x*2.0f + ImGui::GetStyle().ItemSpacing.x + gap;
	float rightX = ImGui::GetWindowContentRegionMax().x - right;

	auto divider = [&](void){
		ImGui::SameLine(0.0f, gap*0.5f);
		ImVec2 p = ImGui::GetCursorScreenPos();
		float h = ImGui::GetTextLineHeight();
		ImGui::GetWindowDrawList()->AddLine(ImVec2(p.x, p.y + h*0.15f), ImVec2(p.x, p.y + h*0.85f), ImGui::GetColorU32(ImGuiCol_TextDisabled, 0.5f));
		ImGui::Dummy(ImVec2(1.0f, h));
		ImGui::SameLine(0.0f, gap*0.5f);
	};
	ImGui::SameLine(max(ImGui::GetCursorPosX() + gap, rightX));
	bool first = true;
	if(newErrors > 0){
		ImGui::TextColored(UiSemanticColor(UI_COLOR_ERROR), "%s", errorsText);
		if(ImGui::IsItemHovered())
			ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
		ImGui::SetItemTooltip("%s", _("Something went wrong: click for the Log"));
		if(ImGui::IsItemClicked())
			showLogWindow = true;
		first = false;
	}
	if(hidden > 0){
		if(!first) divider();
		ImGui::TextColored(UiSemanticColor(UI_COLOR_WARNING), "%s", hiddenText);
		ImGui::SameLine();
		if(ImGui::SmallButton(_("Show all")))
			ShowAllInstances();
		ImGui::SetItemTooltip(_("Show every hidden object (%s)"), uiKey(SC_SHOW_ALL));
		first = false;
	}
	if(!first) divider();
	ImGui::TextUnformatted(currentMapName());
	ImGui::SameLine(0.0f, ImGui::GetFontSize()*0.5f);
	ImGui::TextColored(unsaved ? UiSemanticColor(UI_COLOR_WARNING) : ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled), "%s", savedText);
	divider();
	ImGui::TextDisabled("%s", objectsText);
	ImGui::End();
}

// What the player view leaves out, over the top of the 3D view.
static void
uiPlayerViewOverlay(void)
{
	if(!gPlayerView || !isSA())
		return;
	const PlayerViewStats &s = GetPlayerViewStats();
	ImGuiIO &io = ImGui::GetIO();
	KeepNextEditorOverlayOnMainWindow();
	ImGui::SetNextWindowPos(EditorUiPoint(io.DisplaySize.x * 0.5f, ImGui::GetFrameHeight() * 2.6f),
		ImGuiCond_Always, ImVec2(0.5f, 0.0f));
	ImGui::SetNextWindowBgAlpha(0.75f);
	if(ImGui::Begin("##player_view_overlay", nil, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize |
		ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoFocusOnAppearing |
		ImGuiWindowFlags_NoNav)){
		ImGui::TextColored(UiSemanticColor(UI_COLOR_INFO), TI(ICON_FA_EYE, "Player view"));
		ImGui::SameLine();
		if(s.streamer)
			ImGui::Text(_("%d objects visible / %d streamed (of %d in stream range, limit 1000)"),
				s.objectsVisible, s.objectsStreamed, s.objectsInRange);
		else
			ImGui::Text(_("%d objects visible / %d created (native, limit 1000)"), s.objectsVisible, s.objectsStreamed);
		ImGui::TextDisabled(_("%d vehicles, %d actors streamed  |  virtual world %d, interior %d"), s.vehiclesStreamed,
			s.actorsStreamed, gPlayerViewWorld, currentArea);
		if(s.otherWorld)
			ImGui::TextDisabled(_("%d element(s) are in another virtual world or interior"), s.otherWorld);
		if(s.outsideArea)
			ImGui::TextDisabled(_("%d item(s) only show inside a dynamic area the camera is outside"), s.outsideArea);
	}
	ImGui::End();
}

// Shown on an empty map until the user places something or hides it.
static void
uiStartGuide(void)
{
	int objects, removed;
	countMapContents(&objects, &removed);
	// Only for a map that is still new: undoing back to an empty map isn't a fresh start.
	if(!gShowStartGuide || objects > 0 || removed > 0 || gPlaceMode || gBrushMode || StartScreenOpen() ||
	   gPrefabPlaceMode || !isSA() || MapHasUndoHistory())
		return;
	ImGuiIO &io = ImGui::GetIO();
	KeepNextEditorOverlayOnMainWindow();
	ImGui::SetNextWindowPos(EditorUiPoint(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f),
		ImGuiCond_Always, ImVec2(0.5f, 0.5f));
	ImGui::SetNextWindowBgAlpha(0.92f);
	if(!ImGui::Begin(L("Start mapping"), nil, ImGuiWindowFlags_AlwaysAutoResize |
		ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoMove)){
		ImGui::End();
		return;
	}
	ImGui::TextDisabled(_("Choose an object, then click the world to place it."));
	const char *workspace = GetWorkspaceDir();
	ImVec4 fill = UiAccentFill();
	ImGui::PushStyleColor(ImGuiCol_Button, fill);
	ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(fill.x*1.12f, fill.y*1.12f, fill.z*1.12f, 1.0f));
	ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(fill.x*0.9f, fill.y*0.9f, fill.z*0.9f, 1.0f));
	ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1, 1, 1, 1));
	if(ImGui::Button(TI(ICON_FA_MAGNIFYING_GLASS, "Browse objects")))
		showBrowserWindow = true;
	ImGui::PopStyleColor(4);
	ImGui::SetItemTooltip(_("Pick an object, then click in the world to place it."));
	ImGui::SameLine();
	if(ImGui::Button(TI(ICON_FA_FOLDER_OPEN, "Open a map...")))
		requestMapAction(MAP_ACTION_OPEN);
	if(!workspace[0]){
		ImGui::SameLine();
		if(ImGui::Button(TI(ICON_FA_GLOBE, "Workspace...")))
			gShowWorkspaceWindow = true;
	}
	ImGui::SameLine();
	if(ImGui::Button(TI(ICON_FA_CIRCLE_QUESTION, "Help")))
		showHelpWindow = true;
	ImGui::SameLine();
	if(ImGui::Button(_("Hide"))){
		gShowStartGuide = false;
		saveSaveSettings();
	}
	ImGui::SetItemTooltip(_("Help > Getting Started shows it again."));
	ImGui::End();
}

static int
uiSelectionCount(void)
{
	int count = 0;
	for(CPtrNode *p = selection.first; p; p = p->next) count++;
	return count;
}

static void
uiExitPlacementModes(void)
{
	if(gPlaceMode) SpawnExitPlaceMode();
	if(gPrefabPlaceMode) ExitPrefabPlaceMode();
	if(gBrushMode) ExitBrushMode();
}

// Scrolls the panel under the mouse, or the focused one, by most of a page.
static void
uiScrollPanel(float direction)
{
	ImGuiContext &g = *ImGui::GetCurrentContext();
	ImGuiWindow *window = g.HoveredWindow ? g.HoveredWindow : g.NavWindow;
	while(window && window->ScrollMax.y <= 0.0f && (window->Flags & ImGuiWindowFlags_ChildWindow))
		window = window->ParentWindow;
	if(window == nil || window->ScrollMax.y <= 0.0f)
		return;
	float page = window->InnerRect.GetHeight() * 0.8f;
	ImGui::SetScrollY(window, ImClamp(window->Scroll.y + direction * page, 0.0f, window->ScrollMax.y));
}

// What each entry of the shortcut table does, also run from the Edit menu.
// Arrow keys over the 3D view: the selection one move step, along the map
// axis closest to where the camera looks (so layouts stay on the grid).
// One undo step per press.
static void
uiNudgeSelection(int action)
{
	if(selection.first == nil)
		return;
	ObjectInst *leader = (ObjectInst*)selection.first->item;
	if(leader == nil || !IsPawnObjectEditable(leader))
		return;
	float step = gGizmoSnapTranslate > 0.0f ? gGizmoSnapTranslate : 1.0f;
	rw::V3d look = sub(TheCamera.m_target, TheCamera.m_position);
	rw::V3d forward = fabsf(look.x) > fabsf(look.y) ? rw::makeV3d(look.x > 0 ? 1.0f : -1.0f, 0, 0) :
		rw::makeV3d(0, look.y > 0 ? 1.0f : -1.0f, 0);
	rw::V3d right = rw::makeV3d(forward.y, -forward.x, 0);
	rw::V3d delta = rw::makeV3d(0, 0, 0);
	switch(action){
	case SC_NUDGE_LEFT: delta = scale(right, -step); break;
	case SC_NUDGE_RIGHT: delta = scale(right, step); break;
	case SC_NUDGE_FORWARD: delta = scale(forward, step); break;
	case SC_NUDGE_BACK: delta = scale(forward, -step); break;
	case SC_NUDGE_UP: delta = rw::makeV3d(0, 0, step); break;
	case SC_NUDGE_DOWN: delta = rw::makeV3d(0, 0, -step); break;
	}
	finishTransformPanelEdit();
	std::vector<UndoTransform> transforms;
	if(!CaptureObjectTransformTargets(leader, true, transforms))
		return;
	PreviewObjectTransformTargets(leader, transforms, add(leader->m_translation, delta),
		leader->m_rotation, UNDO_TRANSFORM_POS);
	CommitObjectTransformTargets(transforms);
}

static void
uiRunShortcut(int action)
{
 int count;
 if(InPawnIdeMode()){
  if(action == SC_SAVE_MAP) PawnEditorRequest(PAWN_EDITOR_SAVE);
  else if(action == SC_SAVE_MAP_AS) PawnEditorRequest(PAWN_EDITOR_SAVE_AS);
  else if(action == SC_NEW_MAP) PawnEditorRequest(PAWN_EDITOR_NEW);
  else if(action == SC_OPEN_MAP) PawnEditorRequest(PAWN_EDITOR_OPEN);
  else if(action == SC_WINDOW_PAWN_CODE) showPawnCodeWindow = false;
  return;
 }
	// Client Screens: its own undo, duplicate and delete, no map editing. They
	// save themselves, so Save is the map's.
	if(InClientScreensMode())
		switch(action){
		case SC_DUPLICATE: ClientScreensDo(CLIENT_SCREENS_DUPLICATE); return;
		case SC_DELETE: ClientScreensDo(CLIENT_SCREENS_REMOVE); return;
		case SC_UNDO: case SC_REDO: case SC_NEW_MAP: case SC_OPEN_MAP: case SC_SAVE_MAP: case SC_SAVE_MAP_AS:
		case SC_TEST_IN_GAME: case SC_SCROLL_UP: case SC_SCROLL_DOWN:
		case SC_UI_SCALE_UP: case SC_UI_SCALE_DOWN: case SC_UI_SCALE_RESET:
			break;
		default:
			if(action < SC_WINDOW_BROWSER)
				return;
		}
	// TextDraw mode takes the file keys and leaves out map editing.
	if(action != SC_UNDO && action != SC_REDO && TextDrawModeShortcut(action))
		return;
	switch(action){
	case SC_NEW_MAP: requestMapAction(MAP_ACTION_NEW); break;
	case SC_OPEN_MAP: requestMapAction(MAP_ACTION_OPEN); break;
	case SC_SAVE_MAP: savePawnMap(); break;
	case SC_SAVE_MAP_AS: gOpenSavePawnAs = true; break;
	case SC_EXPORT_PREFAB:
		if(selection.first)
			gOpenExportPrefab = true;
		break;
	case SC_IMPORT_PREFAB: gOpenImportPrefab = true; break;
	case SC_TEST_IN_GAME:
		uiMapCheckBefore("testing");
		TestServerRunMap(gPawnSaveFormat);
		showTestServerWindow = true;
		break;

	case SC_UNDO: uiUndo(); break;
	case SC_REDO: uiRedo(); break;
	case SC_COPY:
		finishTransformPanelEdit();
		count = uiSelectionCount();
		CopySelected();
		if(count > 0)
			ToastFor(TOAST_COPY_PASTE, 6.0f, _("Copied %d instance(s) | %s: paste at camera | %s: paste in place"),
				min(count, MAX_BATCH_OBJECTS), ShortcutLabel(SC_PASTE), ShortcutLabel(SC_PASTE_IN_PLACE));
		break;
	case SC_CUT:
		finishTransformPanelEdit();
		count = uiSelectionCount();
		CutSelected();
		if(count > 0)
			Toast(TOAST_COPY_PASTE, _("Cut %d instance(s)"), min(count, MAX_BATCH_OBJECTS));
		break;
	case SC_PASTE:
	case SC_PASTE_IN_PLACE:
		finishTransformPanelEdit();
		count = action == SC_PASTE_IN_PLACE ? PasteClipboardInPlace() : PasteClipboard();
		if(count > 0)
			Toast(TOAST_COPY_PASTE, action == SC_PASTE_IN_PLACE ?
				_("Pasted %d instance(s) at original position") : _("Pasted %d instance(s)"), count);
		break;
	case SC_DUPLICATE:
		finishTransformPanelEdit();
		count = MapToolsDuplicate(nil);
		if(count > 0)
			Toast(TOAST_COPY_PASTE, _("Duplicated %d instance(s)"), count);
		break;
	case SC_RENAME:
		// Map Objects: the variable of the selection, typed in its row.
		if(gOutliner.hovered && selection.first)
			uiOutlinerStartRename((ObjectInst*)selection.first->item);
		break;
	case SC_GROUP_SELECTION:
		uiRequestGroupSelection();
		break;
	case SC_DELETE:
		finishTransformPanelEdit();
		count = uiSelectionCount();
		if(count > 0){
			DeleteSelected();
			Toast(TOAST_DELETE, _("Deleted %d instance(s)"), min(count, MAX_BATCH_OBJECTS));
		}
		break;
	case SC_CANCEL:
		if(gBrushMode)
			ExitBrushMode();
		else if(gPrefabPlaceMode)
			ExitPrefabPlaceMode();
		else if(gPlaceMode)
			SpawnExitPlaceMode();
		break;

	case SC_GIZMO_MOVE:
		gGizmoEnabled = true;
		gGizmoMode = GIZMO_TRANSLATE;
		break;
	case SC_GIZMO_ROTATE:
		if(gPrefabPlaceMode)
			break;	// Q/E turn the prefab being placed instead
		gGizmoEnabled = true;
		gGizmoMode = GIZMO_ROTATE;
		break;
	case SC_GIZMO_SPACE:
		if(selection.first)
			gGizmoSpace = gGizmoSpace == GIZMO_LOCAL ? GIZMO_WORLD : GIZMO_LOCAL;
		break;
	case SC_SNAP_TO_GROUND:
	case SC_ALIGN_TO_GROUND:
		finishTransformPanelEdit();
		SnapSelectedToGround(action == SC_ALIGN_TO_GROUND);
		break;
	case SC_OBJECT_SNAP:
		gObjectSnapMode = !gObjectSnapMode;
		Toast(TOAST_SELECTION, "%s", gObjectSnapMode ? _("Object snap mode enabled") : _("Object snap mode disabled"));
		break;
	case SC_FOCUS_SELECTION: FocusSelection(); break;
	case SC_NUDGE_LEFT: case SC_NUDGE_RIGHT: case SC_NUDGE_FORWARD:
	case SC_NUDGE_BACK: case SC_NUDGE_UP: case SC_NUDGE_DOWN:
		uiNudgeSelection(action);
		break;
	case SC_GO_TO_COORDINATES: gOpenGoToCoordinates = true; break;
	case SC_COPY_CAMERA_POSITION: uiCopyCameraPosition(); break;

	case SC_OUTLINE_OBJECTS: gOutlineMapObjects = !gOutlineMapObjects; break;
	case SC_VIEWER_CAMERA: gUseViewerCam = !gUseViewerCam; break;
	case SC_PLAYER_VIEW:
		gPlayerView = !gPlayerView;
		Toast(TOAST_SELECTION, "%s", gPlayerView ? _("Player view on: what a player at the camera would see") : _("Player view off"));
		break;
	case SC_HIDE_SELECTION:
		count = HideSelected();
		if(count > 0)
			Toast(TOAST_SELECTION, _("Hid %d instance(s) | %s: show all"), count, uiKey(SC_SHOW_ALL));
		break;
	case SC_ISOLATE_SELECTION:
		count = IsolateSelected();
		if(count > 0)
			Toast(TOAST_SELECTION, _("Isolated the selection, %d other instance(s) hidden | %s: show all"),
				count, uiKey(SC_SHOW_ALL));
		break;
	case SC_SHOW_ALL:
		count = ShowAllInstances();
		if(count > 0)
			Toast(TOAST_SELECTION, _("Showing %d hidden instance(s)"), count);
		break;
	case SC_FOV_IN: TheCamera.m_fov = ClampCameraFov(TheCamera.m_fov - gFovWheelStep); break;
	case SC_FOV_OUT: TheCamera.m_fov = ClampCameraFov(TheCamera.m_fov + gFovWheelStep); break;
	case SC_FOV_RESET: TheCamera.m_fov = CAMERA_FOV_DEFAULT; break;
	case SC_FLY_FASTER:
	case SC_FLY_SLOWER:
		gFlySpeed = clamp(gFlySpeed * (action == SC_FLY_FASTER ? 1.25f : 0.8f), 0.1f, 70.0f);
		Toast(TOAST_SELECTION, _("Fly speed %.2f"), gFlySpeed);
		saveSaveSettings();
		break;
	case SC_UI_SCALE_UP: StepUiScale(1.0f); break;
	case SC_UI_SCALE_DOWN: StepUiScale(-1.0f); break;
	case SC_UI_SCALE_RESET: SetUiScale(1.0f); break;
	case SC_SCROLL_UP: uiScrollPanel(-1.0f); break;
	case SC_SCROLL_DOWN: uiScrollPanel(1.0f); break;

	case SC_WINDOW_BROWSER:
		showBrowserWindow ^= 1;
		if(!showBrowserWindow)
			uiExitPlacementModes();
		break;
	case SC_WINDOW_OBJECT_INFO: showInstanceWindow ^= 1; break;
	case SC_WINDOW_MAP_OBJECTS: showMapObjectsWindow ^= 1; break;
	case SC_WINDOW_TOOLS: showToolsWindow ^= 1; break;
	case SC_WINDOW_VIEW: showViewWindow ^= 1; break;
	case SC_WINDOW_TIME_WEATHER: showTimeWeatherWindow ^= 1; break;
	case SC_WINDOW_CAMERA: showEditorWindow ^= 1; break;
	case SC_WINDOW_CHANGES: showDiffWindow ^= 1; break;
	case SC_WINDOW_PAWN_CODE: ExitTextDrawMode(); showPawnCodeWindow ^= 1; break;
	case SC_WINDOW_TEXTURES: showTextureBrowserWindow ^= 1; break;
	case SC_WINDOW_NODES:
		if(isSA())
			showNodesWindow ^= 1;
		break;
	case SC_WINDOW_TERMINAL: showTerminalWindow ^= 1; break;
	case SC_WINDOW_SHORTCUTS: showShortcutsWindow ^= 1; break;
	case SC_WINDOW_LOG: showLogWindow ^= 1; break;
	case SC_WINDOW_PREFERENCES: showPreferencesWindow ^= 1; break;
	case SC_WINDOW_MAP_CHECK: showMapCheckWindow ^= 1; break;
	case SC_COMMAND_SEARCH: gOpenCommandSearch = true; break;
	}
}

// Floating windows stay whole on the screen: one saved where a bigger window
// had room, or grown past the edge (Terminal, Multiplayer), comes back inside,
// and one larger than the screen shrinks to it. Not while it is being dragged.
static void
uiKeepWindowsOnScreen(void)
{
	ImGuiContext &g = *ImGui::GetCurrentContext();
	ImGuiViewport *viewport = ImGui::GetMainViewport();
	ImVec2 lo = viewport->WorkPos;
	ImVec2 hi(lo.x + viewport->WorkSize.x, lo.y + viewport->WorkSize.y);
	if(viewport->WorkSize.x < 64.0f || viewport->WorkSize.y < 64.0f)
		return;	// minimised
	for(ImGuiWindow *window : g.Windows){
		if(!window->WasActive || window->Hidden || window == g.MovingWindow)
			continue;
		// Windows with a title bar only: overlays (the gizmo, toasts, bars) place themselves.
		if(window->Flags & (ImGuiWindowFlags_ChildWindow | ImGuiWindowFlags_Tooltip |
		   ImGuiWindowFlags_Popup | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoTitleBar))
			continue;
#ifdef IMGUI_HAS_DOCK
		if(window->DockIsActive || window->Viewport != viewport)
			continue;
#endif
		ImVec2 size = window->Size;
		ImVec2 fit(ImMin(size.x, hi.x - lo.x), ImMin(size.y, hi.y - lo.y));
		ImVec2 pos(ImClamp(window->Pos.x, lo.x, hi.x - fit.x), ImClamp(window->Pos.y, lo.y, hi.y - fit.y));
		if(fit.x != size.x || fit.y != size.y)
			ImGui::SetWindowSize(window, fit);
		if(pos.x != window->Pos.x || pos.y != window->Pos.y)
			ImGui::SetWindowPos(window, pos);
	}
}

void
gui(void)
{
	static bool show_another_window = false;
	static ImVec4 clear_color = ImVec4(0.45f, 0.55f, 0.60f, 1.00f);
	static bool camloaded = false;

	if(!camloaded){
		loadCamSettings();
		loadSaveSettings();
		// Legacy Pawn-layer state is intentionally not part of the open.mp
		// workflow. Keep old sessions on the single normal editing layer.
		gPawnEditMode = false;
		gPawnWorldDeleteMode = false;
		camloaded = true;
	}
	gCopyableTextCopiedThisFrame = false;
	gTransformPanelDrawnThisFrame = false;


	Path::guiHoveredNode = nil;
	{
		// The document starts untitled; reopen the last map once the world is up.
		static bool startupMapHandled;
		if(!startupMapHandled){
			startupMapHandled = true;
			// SA-MP's fonts and the free stand-ins, into the user's fonts folder.
			InstallBundledMaterialFonts();
			// The workspace's 0.3.DL / open.mp custom models, map or not.
			LoadCustomModelsForMap(nil, std::string());
			gPawnSavePath[0] = '\0';
			gPawnLastSavedChangeSeq = GetLatestChangeSeq();
			// Developer check: --pawn-roundtrip <in.pwn> <out.pwn> [<in> <out>...]
			// opens each map in turn, saves it to its other file and quits, so
			// a test loads the game once for many maps. A later pair may read
			// what an earlier one wrote. An output ending in .db is written as
			// a Texture Studio map.
			// --open <map.pwn> opens that map instead of the last one.
			const char *roundtripIn = nil, *openPath = nil;
			std::vector<std::pair<const char*, const char*>> roundtrips;
			const char *selftestIn = nil, *selftestOut = nil, *profileIn = nil;
			const char *textDrawsIn = nil, *textDrawsOut = nil;
			for(int i = 1; i + 2 < sk::args.argc; i++)
				if(strcmp(sk::args.argv[i], "--pawn-roundtrip") == 0){
					roundtripIn = sk::args.argv[i+1];
					for(int k = i + 1; k + 1 < sk::args.argc && strncmp(sk::args.argv[k], "--", 2) != 0 &&
					    strncmp(sk::args.argv[k+1], "--", 2) != 0; k += 2)
						roundtrips.push_back({ sk::args.argv[k], sk::args.argv[k+1] });
				}else if(strcmp(sk::args.argv[i], "--textdraw-roundtrip") == 0){
					// The same for a textdraw file (the textdraws of any Pawn file).
					textDrawsIn = sk::args.argv[i+1];
					textDrawsOut = sk::args.argv[i+2];
				}else if(strcmp(sk::args.argv[i], "--undo-selftest") == 0){
					selftestIn = sk::args.argv[i+1];
					selftestOut = sk::args.argv[i+2];
				}else if(strcmp(sk::args.argv[i], "--profile") == 0){
					profileIn = sk::args.argv[i+1];
					selftestOut = sk::args.argv[i+2];
				}
			const char *categoriesOut = nil, *metaOut = nil;
			for(int i = 1; i + 1 < sk::args.argc; i++)
				if(strcmp(sk::args.argv[i], "--open") == 0)
					openPath = sk::args.argv[i+1];
				else if(strcmp(sk::args.argv[i], "--dump-categories") == 0)
					categoriesOut = sk::args.argv[i+1];
				else if(strcmp(sk::args.argv[i], "--dump-model-meta") == 0)
					metaOut = sk::args.argv[i+1];
			// --dump-zone-settings out.txt: the zones' start-up population as
			// read from the game's main.scm (tests).
			for(int i = 1; i + 1 < sk::args.argc; i++)
				if(strcmp(sk::args.argv[i], "--dump-zone-settings") == 0){
					bool written = SAPaths::DumpZoneSettings(sk::args.argv[i+1]);
					printf("dump-zone-settings: %s\n", written ? sk::args.argv[i+1] : "failed");
					fflush(stdout);
					sk::globals.quit = 1;
				}
			// --material-text-png out.png text materialSize font fontSize bold alignment:
			// one SetObjectMaterialText texture, white on transparent (tests).
			for(int i = 1; i + 7 < sk::args.argc; i++)
				if(strcmp(sk::args.argv[i], "--material-text-png") == 0){
					ObjectMaterialOverride m = {};
					m.textEnabled = true;
					snprintf(m.text, sizeof(m.text), "%s", sk::args.argv[i+2]);
					m.materialSize = atoi(sk::args.argv[i+3]);
					snprintf(m.font, sizeof(m.font), "%s", sk::args.argv[i+4]);
					m.fontSize = atoi(sk::args.argv[i+5]);
					m.bold = atoi(sk::args.argv[i+6]) != 0;
					m.alignment = atoi(sk::args.argv[i+7]);
					m.textColor = { 255, 255, 255, 255 };
					m.backgroundColor = { 0, 0, 0, 0 };
					std::string font;
					DescribeMaterialFont(m.font, m.bold, &font);
					rw::Image *image = RenderMaterialTextImage(m);
					bool written = image != nil;
					if(image){
						rw::writePNG(image, sk::args.argv[i+1]);
						image->destroy();
					}
					printf("material-text-png: %s (%s)\n", written ? sk::args.argv[i+1] : "failed", font.c_str());
					fflush(stdout);
					sk::globals.quit = 1;
				}
			// --textdraw-colours text RRGGBBAA: each line's colours (tests).
			for(int i = 1; i + 2 < sk::args.argc; i++)
				if(strcmp(sk::args.argv[i], "--textdraw-colours") == 0){
					TextDraw td;
					InitTextDraw(&td);
					td.text = sk::args.argv[i+1];
					td.colour = (unsigned int)strtoul(sk::args.argv[i+2], nil, 16);
					printf("textdraw-colours:\n%s\n", DescribeTextDrawColours(td).c_str());
					fflush(stdout);
					sk::globals.quit = 1;
				}
			if(sk::globals.quit){
			}else if(metaOut){
				// Every model's facts, for the agent's index and coverage checks.
				ReadAllModelMetaDetails();
				printf("dump-model-meta: %d model(s) to %s\n", DumpModelMeta(metaOut), metaOut);
				fflush(stdout);
				sk::globals.quit = 1;
			}else if(categoriesOut){
				// Developer check: every model with its category, for coverage reports.
				printf("dump-categories: %d model(s) to %s\n", DumpObjectCategories(categoriesOut), categoriesOut);
				fflush(stdout);
				sk::globals.quit = 1;
			}else if(textDrawsIn){
				std::string error;
				bool done = OpenTextDrawFile(textDrawsIn, &error) && SaveTextDrawFile(textDrawsOut, &error);
				printf("textdraw-roundtrip: %s -> %s: %d textdraw(s)%s%s\n", textDrawsIn, textDrawsOut,
					done ? (int)GetTextDraws().size() : -1, done ? "" : ", ", done ? "" : error.c_str());
				fflush(stdout);
				sk::globals.quit = 1;
			}else if(selftestIn || profileIn){
				// Developer self-tests (selftest.h): report to a file, then quit.
				FILE *report = fopen(selftestOut, "w");
				if(report == nil)
					report = stdout;
				auto start = std::chrono::steady_clock::now();
				bool opened = openPawnMap(selftestIn ? selftestIn : profileIn);
				double openSeconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
				if(!opened)
					fprintf(report, "FAIL open: could not open the map\n");
				else if(selftestIn){
					RunUndoSelfTest(report);
					sk::globals.quit = 1;
				}else{
					RunProfile(report, openSeconds);
					gProfileReport = report;
					gProfileFrames = 0;
				}
				if(selftestIn && report != stdout)
					fclose(report);
				if(!opened)
					sk::globals.quit = 1;
			}else if(openPath && !roundtripIn){
				// A textdraw file named on the command line (or double-clicked)
				// opens in the TextDraw editor, not as a map.
				if(IsTextDrawFile(openPath))
					OpenTextDrawFileInEditor(openPath);
				else if(openPawnMap(openPath))
					OfferMoveMapTextDraws(openPath);
			}
			else if(roundtripIn){
				for(auto &roundtrip : roundtrips){
					bool opened = openPawnMap(roundtrip.first);
					if(isTextureStudioMap(roundtrip.second)){
						// A .db output is a Texture Studio map (File > Export).
						std::string error;
						TStudioExportReport report;
						int written = opened ? ExportTextureStudioMap(roundtrip.second, error, &report) : -1;
						printf("tstudio-export: %s -> %s: %d object(s), %d vehicle(s), %d removal(s); "
							"left out: %d texture(s), %d text slot(s), %d other element(s), %d over limits; "
							"%d unknown font(s), %d cut text(s), %d mixed world(s); list %s%s%s\n",
							roundtrip.first, roundtrip.second, written, report.vehicles, report.removals,
							report.unknownTextures, report.otherTextSlots, report.otherElements, report.overLimit,
							report.unknownFonts, report.cutTexts, report.mixedWorlds, report.textureList.c_str(),
							error.empty() ? "" : "; ", error.c_str());
						fflush(stdout);
						continue;
					}
					int skipped = 0;
					int saved = opened ? ExportPawnCode(roundtrip.second,
						(PawnCodeFormat)gPawnSaveFormat, false, &skipped) : -1;
					printf("pawn-roundtrip: %s -> %s: %d operation(s), %d skipped on save\n",
						roundtrip.first, roundtrip.second, saved, skipped);
					fflush(stdout);
				}
				sk::globals.quit = 1;
			}else if(StartScreenWantedAtLaunch()){
				ShowStartScreen();	// it opens the map the user picks
			}else if(gReopenLastMap && gNumRecentMaps > 0 && isSA()){
				// An older version could list a textdraw file among the maps.
				while(gNumRecentMaps > 0 && IsTextDrawFile(gRecentMaps[0]))
					removeRecentMap(gRecentMaps[0]);
				if(gNumRecentMaps > 0 && openPawnMap(gRecentMaps[0]))
					OfferMoveMapTextDraws(gRecentMaps[0]);
			}
		}
	}
	if(gProfileFrames >= 0){
		static std::chrono::steady_clock::time_point last;
		static double total, worst;
		auto now = std::chrono::steady_clock::now();
		if(gProfileFrames > 30){	// after the first frames settle
			double ms = std::chrono::duration<double, std::milli>(now - last).count();
			total += ms;
			worst = max(worst, ms);
		}
		last = now;
		if(++gProfileFrames == 330){
			fprintf(gProfileReport, "frame avg %.2f ms, worst %.2f ms (300 frames)\n", total / 300.0, worst);
			if(gProfileReport != stdout)
				fclose(gProfileReport);
			sk::globals.quit = 1;
		}
	}
	if(gWindowCloseRequested){
		gWindowCloseRequested = false;
		requestMapAction(MAP_ACTION_QUIT);
	}
	updateMapWindowTitle();
	uiSnapPanels();
	uiMainmenu();
	uiCommandBar();
	uiWorkspaceWindow();
	uiStatusBar();
#ifdef IMGUI_HAS_DOCK
	uiDockSpace();
#endif
	if(InMapMode()){
		uiStartGuide();
		uiPlayerViewOverlay();
		uiDrawSampElementOverlays();
		uiDrawNpcPaths();
	}
	uiUnsavedNodesPopup();
	uiUnsavedMapPopup();
	uiMapChangedOnDiskPopup();
	uiGoToCoordinatesPopup();
	uiServerDownloadToast();
	DrawStartScreen(true);
	// TODO: restore when the Destroy Entire Map workflow is finished.
	UpdaterDrawGui();
	CrashReportsDrawBanner();
	autosaveTick();
	CustomModelsTick();
	mapDiskWatchTick();

	// While looking around, W/A/S/D fly and no key is a shortcut (W/E/R
	// don't switch the gizmo).
	if(InPawnIdeMode()) PawnEditorDraw();
	if(InClientScreensMode()) DrawClientScreens();
	else ClientScreensFlush();
	PawnEditorTick();
	DiscordPresenceTick();
	ShortcutsBeginFrame(gCopyableTextCopiedThisFrame || gCameraLooking || InPawnIdeMode());
	for(int action = 0; action < SC_NUM_ACTIONS; action++)
		if(ShortcutPressed(action))
			uiRunShortcut(action);
	UpdateMaterialIndexView();
	if(!InMapMode()){
		// Map editing is off: nothing selected or being placed.
		ClearMaterialFlash();
		uiExitPlacementModes();
		if(selection.first)
			ClearSelection();
	}

	// TextDraw mode keeps only its own panel and the editor's general windows:
	// the map's panels go, and their docks give the canvas the room.
	const bool mapPanels = InMapMode();
	if(mapPanels && showTimeWeatherWindow){
		ImGuiWindowFlags flags = UiPlaceToolWindow(LI(ICON_FA_CLOUD_SUN, "Time & Weather"), 24.0f, true);
		ImGui::Begin(LI(ICON_FA_CLOUD_SUN, "Time & Weather"), &showTimeWeatherWindow, flags);
		uiFitItemsToPanel();
		uiTimeWeather();
		ImGui::End();
	}

	if(mapPanels && showSavedSelectionsWindow)
		uiSavedSelectionsWindow();

	if(mapPanels && showHistoryWindow)
		uiHistoryWindow();

	if(mapPanels && showViewWindow){
		ImGuiWindowFlags flags = UiPlaceToolWindow(LI(ICON_FA_EYE, "View"), 24.0f, true);
		ImGui::Begin(LI(ICON_FA_EYE, "View"), &showViewWindow, flags);
		uiFitItemsToPanel();
		uiView();
		ImGui::End();
	}

	if(mapPanels && showToolsWindow) uiToolsWindow();
	if(showLicensesWindow) DrawLicensesWindow(&showLicensesWindow);
	if(mapPanels && showMapCheckWindow)
		uiMapCheckWindow();
	if(showPreferencesWindow)
		uiPreferencesWindow();
	else if(gShortcutCaptureAction >= 0){
		gShortcutCaptureAction = -1;
		ShortcutsSetCapturing(false);
	}

	{
		static SAPaths::Node *prevSaNode = nil;
		gSaNodeJustSelected = SAPaths::selectedNode != nil && SAPaths::selectedNode != prevSaNode;
		prevSaNode = SAPaths::selectedNode;
		if(gSaNodeJustSelected)
			showInstanceWindow = true;
	}
	if(mapPanels && showInstanceWindow) uiInstWindow();
	uiAttachmentTargetPickWindow();
	if(IsAttachmentWorkspaceActive()) uiAttachmentWorkspaceWindow();

	if(mapPanels && showEditorWindow) uiEditorWindow();

	if(mapPanels && showDiffWindow) uiDiffWindow();

	if(mapPanels && showMapObjectsWindow) uiMapObjectsWindow();

	if(mapPanels && showBrowserWindow){
		uiBrowserWindow();
		// ImGui X button can set showBrowserWindow to false
		if(!showBrowserWindow){
			if(gPlaceMode) SpawnExitPlaceMode();
			if(gPrefabPlaceMode) ExitPrefabPlaceMode();
			if(gBrushMode) ExitBrushMode();
		}
	}
	if(mapPanels){
		uiTextureBrowserWindow();
		SAPaths::DrawNodesWindow(&showNodesWindow);
	}
	BrowserDiscoveryHighlight(mapPanels && showBrowserWindow);
	MapToolsLineOverlay(mapPanels);
	CoordinatePinOverlay(mapPanels);
	MultiplayerOverlay(mapPanels);
	LayoutPathsOverlay(mapPanels);
	SAPaths::UpdateNodesUndo();
	DrawTextDrawsWindow();
	DrawTextDrawsOverlay();
	DrawAddCustomModelDialog();
	if(showTestServerWindow) TestServerWindow(&showTestServerWindow, gPawnSaveFormat);
	if(mapPanels && showInteriorsWindow) InteriorsWindow(&showInteriorsWindow);
	if(mapPanels && showMapSettingsWindow) uiMapSettingsWindow();
	if(mapPanels && showCameraPathWindow) DrawCameraPathWindow(&showCameraPathWindow);
	CameraPathUpdate(showCameraPathWindow && mapPanels ? ImGui::GetIO().DeltaTime : 1.0e9f);	// closed: the preview ends
	uiWorkspaceNewHints();
	DrawNamakaWindow(&showNamakaWindow);	// also runs the updater's queued Namaka update
	DrawMultiplayerWindow(&showMultiplayerWindow);
	{
		// A new shell starts beside the open map, else in the home folder.
		std::string folder = gPawnSavePath;
		size_t slash = folder.find_last_of("/\\");
		folder = slash == std::string::npos ? std::string() : folder.substr(0, slash);
		if(folder.empty()){
			const char *home = getenv("USERPROFILE");
			if(home == nil)
				home = getenv("HOME");
			folder = home ? home : "";
		}
		DrawTerminalWindow(&showTerminalWindow, folder.c_str());
	}



		if(showHelpWindow) uiHelpWindow();
		if(showShortcutsWindow) uiKeyboardShortcutsWindow();
	uiCommandSearch();
	if(showLogWindow) drawLogWindow(&showLogWindow);

	// Place mode overlay
	if(gPlaceMode && GetSpawnObjectId() >= 0){
		ObjectDef *obj = GetObjectDef(GetSpawnObjectId());
		if(obj){

			ImGuiIO &placeIO = ImGui::GetIO();
			if(!placeIO.WantCaptureMouse){
				rw::V3d hitPos, hitNormal;
				if(GetPlacementSurfaceHit(&hitPos, &hitNormal)){
					rw::V3d centerPos = hitPos;
					centerPos.z += GetElementPlacementBaseOffset(GetSpawnElementKind(), GetSpawnObjectId());

					rw::V3d centerScreen;
					float csw, csh;
					if(Sprite::CalcScreenCoors(centerPos, &centerScreen, &csw, &csh, false)){
						ImDrawList *dl = EditorForegroundDrawList();
						ImU32 outer = IM_COL32(80, 230, 130, 240);
						ImU32 inner = IM_COL32(80, 230, 130, 70);
						float r = 14.0f * csw;
						if(r < 7.0f) r = 7.0f;
						if(r > 52.0f) r = 52.0f;
						ImVec2 c = EditorUiPoint(centerScreen.x, centerScreen.y);
						dl->AddCircleFilled(c, r, inner, 32);
						dl->AddCircle(c, r, outer, 32, 1.6f);
						dl->AddCircleFilled(c, 4.0f, outer, 12);

						rw::V3d normalEnd = add(hitPos, scale(hitNormal, 2.0f));
						normalEnd.z += GetElementPlacementBaseOffset(GetSpawnElementKind(), GetSpawnObjectId());
						rw::V3d normalScreen;
						float nsw, nsh;
						if(Sprite::CalcScreenCoors(normalEnd, &normalScreen, &nsw, &nsh, false))
							dl->AddLine(c, EditorUiPoint(normalScreen.x, normalScreen.y), outer, 2.0f);
					}
				}
			}
		}
	}

	// Prefab placement overlay
	if(gPrefabPlaceMode){

		ImGuiIO &prefabIO = ImGui::GetIO();
		if(!prefabIO.WantCaptureMouse){
			rw::V3d hitPos, hitNormal;
			if(GetPlacementSurfaceHit(&hitPos, &hitNormal)){
				rw::V3d centerScreen;
				float csw, csh;
				if(Sprite::CalcScreenCoors(hitPos, &centerScreen, &csw, &csh, false)){
					ImDrawList *dl = EditorForegroundDrawList();
					ImU32 outer = IM_COL32(80, 180, 255, 240);
					ImU32 inner = IM_COL32(80, 180, 255, 60);
					float r = 18.0f * csw;
					if(r < 8.0f) r = 8.0f;
					if(r > 64.0f) r = 64.0f;
					ImVec2 c = EditorUiPoint(centerScreen.x, centerScreen.y);
					dl->AddCircleFilled(c, r, inner, 32);
					dl->AddCircle(c, r, outer, 32, 1.8f);
					dl->AddCircleFilled(c, 4.0f, outer, 12);
				}
			}
		}
	}

	// Brush mode overlay + on-surface preview marker
	if(gBrushMode && GetSpawnObjectId() >= 0){
		ObjectDef *obj = GetObjectDef(GetSpawnObjectId());
		if(obj){

			// On-surface preview — only if not over an ImGui panel
			ImGuiIO &brushIO = ImGui::GetIO();
			if(!brushIO.WantCaptureMouse){
				rw::V3d bHit, bNormal;
				if(GetBrushSurfaceHit(&bHit, &bNormal)){
					rw::V3d centerPos = bHit;
					centerPos.z += GetElementPlacementBaseOffset(GetSpawnElementKind(), GetSpawnObjectId());
					centerPos.z += gBrushZOffset;

					ImDrawList *dl = EditorForegroundDrawList();
					ImU32 outer = IM_COL32(240, 190, 50, 230);
					ImU32 inner = IM_COL32(255, 220, 100, 70);

					// Center marker: fixed-size crosshair in screen space
					rw::V3d centerScreen;
					float csw, csh;
					if(Sprite::CalcScreenCoors(centerPos, &centerScreen, &csw, &csh, false)){
						float cr = 4.0f;
						dl->AddCircleFilled(EditorUiPoint(centerScreen.x, centerScreen.y), cr, outer, 12);
					}

					// World-radius disc: sample points around the brush circle in world XY,
					// ground-snap each so it hugs the terrain, project to screen and stroke.
					if(gBrushRadius > 0.01f){
						const int segs = 48;
						ImVec2 pts[segs + 1];
						int validPts = 0;
						bool continuous = true;
						for(int i = 0; i <= segs; i++){
							float theta = (float)i / (float)segs * 6.28318530718f;
							rw::V3d wp = bHit;
							wp.x += gBrushRadius * cosf(theta);
							wp.y += gBrushRadius * sinf(theta);
							rw::V3d snapped = wp;
							GetGroundPlacementSurface(wp, &snapped, nil, true);
							// lift slightly to avoid z-fighting with ground
							snapped.z += 0.05f;

							rw::V3d sp;
							float sw, sh;
							if(Sprite::CalcScreenCoors(snapped, &sp, &sw, &sh, false))
								pts[validPts++] = EditorUiPoint(sp.x, sp.y);
							else
								continuous = false;
						}
						if(validPts > 2){
							dl->AddPolyline(pts, validPts, outer, continuous ? ImDrawFlags_Closed : 0, 2.0f);
							// faint inner shade so the disc reads as a filled region
							dl->AddConvexPolyFilled(pts, validPts, inner);
						}
					}else{
						// radius 0: small screen-space ring around the single-placement point
						if(Sprite::CalcScreenCoors(centerPos, &centerScreen, &csw, &csh, false)){
							float r = 14.0f * csw;
							if(r < 6.0f) r = 6.0f;
							if(r > 64.0f) r = 64.0f;
							dl->AddCircle(EditorUiPoint(centerScreen.x, centerScreen.y), r, outer, 32, 1.5f);
						}
					}
				}
			}
		}
	}


	if(gTransformPanel.editKind != TRANSFORM_PANEL_NONE && !gTransformPanelDrawnThisFrame)
		finishTransformPanelEdit();

	uiDrawPanelSnapGuides();
#ifdef IMGUI_HAS_DOCK
	uiDrawDockTabUnderlines();
#endif
	KeycastFrame();
	RadarFrame();
	uiToasts();
	uiKeepWindowsOnScreen();
	gResetPanelLayout = false;

	gSettingsAutosaveSeconds += ImGui::GetIO().DeltaTime;
	if(gSettingsAutosaveSeconds >= 1.0f){
		saveSaveSettings();
		gSettingsAutosaveSeconds = 0.0f;
	}

//	uiTest();
}

// The map document for other front ends (the agent bridge). They behave like
// the File menu without its prompts, so callers check for unsaved work first.
bool
OpenPawnMapFile(const char *path)
{
	// A textdraw file is no map (Namaka, a session's map, a script).
	if(path && path[0] && IsTextDrawFile(path)){
		log("%s is a textdraw file, not a map: open it in TextDraw mode\n", path);
		return false;
	}
	if(path && path[0])
		leaveJoinedSession(true);
	return path && path[0] && openPawnMap(path);
}

// An autosave of the open map's unsaved work, before something else throws
// it away (an agent asking to discard it): File > Recover Autosave brings it
// back. The path written, or empty if there was nothing to keep or it failed.
std::string
AutosaveBeforeDiscard(void)
{
	if(!mapHasUnsavedChanges())
		return std::string();
	std::string path = writeAutosave(true);
	if(!path.empty()){
		gAutosaveLastSavedSeq = GetLatestChangeSeq();
		ToastFor(TOAST_SAVE, 8.0f, _("Unsaved changes were kept in an autosave (File > Recover Autosave)"));
	}
	return path;
}

void
NewPawnMapDocument(void)
{
	leaveJoinedSession(false);
	newPawnMap();
}

// The open map as Pawn in its own format, to path, leaving its own path and
// saved state alone (a session's server autosave).
bool
ExportOpenPawnMap(const char *path)
{
	int skipped = 0;
	return path && ExportPawnCode(path, (PawnCodeFormat)gPawnSaveFormat, false, &skipped) >= 0;
}

bool
SavePawnMapTo(const char *path, int format)
{
	char oldPath[sizeof(gPawnSavePath)];
	snprintf(oldPath, sizeof(oldPath), "%s", gPawnSavePath);
	int oldFormat = gPawnSaveFormat;
	if(path && path[0])
		snprintf(gPawnSavePath, sizeof(gPawnSavePath), "%s", path);
	if(format == PAWN_CODE_NATIVE || format == PAWN_CODE_STREAMER)
		gPawnSaveFormat = format;
	if(gPawnSavePath[0] && savePawnMap())
		return true;
	snprintf(gPawnSavePath, sizeof(gPawnSavePath), "%s", oldPath);
	gPawnSaveFormat = oldFormat;
	return false;
}

void
SaveEditorSettings(void)
{
	saveSaveSettings();
}

bool
PickPawnFile(char *dst, size_t size, bool save, const char *suggested)
{
	return pickPawnFileDialog(dst, size, save, suggested);
}

const std::vector<std::string>&
GetRecentMapPaths(void)
{
	static std::vector<std::string> paths;
	paths.clear();
	for(int i = 0; i < gNumRecentMaps; i++)
		paths.push_back(gRecentMaps[i]);
	return paths;
}

const char*
GetPawnMapPath(void)
{
	return gPawnSavePath;
}

int
GetPawnMapFormat(void)
{
	return gPawnSaveFormat;
}

void
SetPawnMapFormat(int format)
{
	if(format == PAWN_CODE_NATIVE || format == PAWN_CODE_STREAMER)
		gPawnSaveFormat = format;
}

bool
PawnMapChangedOnDisk(void)
{
	return mapChangedOnDisk();
}

bool
PawnMapHasUnsavedChanges(void)
{
	return mapHasUnsavedChanges();
}

// Merges a map file into the open map like File > Merge (Pawn, Texture
// Studio .db, MTA:SA .map, IPL); GetLastPawnImportReport says what came in.
int
MergeMapFile(const char *path, int *skipped)
{
	return path && path[0] ? importMapFile(path, skipped) : -1;
}
