// SPDX-License-Identifier: GPL-2.0-or-later
#include "haumea.h"
#include "camerapath.h"
#include "workspace.h"
#include "i18n.h"
#include "icons.h"

#include <ctype.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <algorithm>
#include <vector>

namespace {

// A view, and how the camera gets from it to the next one.
struct CamKey {
	rw::V3d pos, look;
	int ms = 3000;	// to the next key
	bool cut = false;	// CAMERA_CUT: a jump to the next view, then a wait
};

std::vector<CamKey> gKeys;
char gName[17] = "intro";	// in the Pawn names: Cam_<name>_Play, 31 characters at most
char gSavePath[1024];
bool gLoaded;
bool gPlaying;
float gPlayTime;	// seconds since the preview started
int gSelected = -1;

std::string
storePath(void)
{
	char path[1024];
	return GetHaumeaDataPath(path, sizeof(path), "camera_path.txt") ? path : "";
}

// One line a key ("key x y z lx ly lz ms cut"), after the name.
void
save(void)
{
	std::string path = storePath();
	if(path.empty())
		return;
	std::string temporary = path + ".tmp";
	FILE *f = fopen(temporary.c_str(), "w");
	if(f == nil)
		return;
	fprintf(f, "name %s\n", gName);
	for(const CamKey &k : gKeys)
		fprintf(f, "key %.4f %.4f %.4f %.4f %.4f %.4f %d %d\n", k.pos.x, k.pos.y, k.pos.z,
			k.look.x, k.look.y, k.look.z, k.ms, k.cut ? 1 : 0);
	bool written = fflush(f) == 0 && !ferror(f);
	written = fclose(f) == 0 && written;
	if(!written || !ReplaceFileWith(temporary.c_str(), path.c_str()))
		remove(temporary.c_str());
}

static void sanitizeName(char *name);

void
load(void)
{
	gLoaded = true;
	std::string path = storePath();
	FILE *f = path.empty() ? nil : fopen(path.c_str(), "r");
	if(f == nil)
		return;
	char line[256];
	gKeys.clear();
	while(fgets(line, sizeof(line), f)){
		CamKey k;
		int cut = 0;
		char name[64];
		if(sscanf(line, "name %63s", name) == 1){
			snprintf(gName, sizeof(gName), "%s", name);
			sanitizeName(gName);
		}else if(sscanf(line, "key %f %f %f %f %f %f %d %d", &k.pos.x, &k.pos.y, &k.pos.z,
		          &k.look.x, &k.look.y, &k.look.z, &k.ms, &cut) == 8){
			k.ms = std::max(0, k.ms);
			k.cut = cut != 0;
			gKeys.push_back(k);
		}
	}
	fclose(f);
}

// Letters, digits and _ only, not starting with a digit: a part of Pawn names.
void
sanitizeName(char *name)
{
	char *out = name;
	for(const char *p = name; *p; p++)
		if(isalnum((unsigned char)*p) || *p == '_')
			*out++ = *p;
	*out = '\0';
	if(name[0] == '\0' || isdigit((unsigned char)name[0])){
		char fixed[sizeof(gName)];
		snprintf(fixed, sizeof(fixed), "p%s", name);
		snprintf(name, sizeof(gName), "%s", fixed);
	}
}

float
lengthOf(const rw::V3d &v)
{
	return sqrtf(v.x*v.x + v.y*v.y + v.z*v.z);
}

// The camera at t seconds into the path, as the client plays it: each
// segment from its key to the next over the key's time, linear, or a cut.
void
viewAt(float t, rw::V3d *pos, rw::V3d *look, bool *done)
{
	*done = false;
	float start = 0.0f;
	for(size_t i = 0; i + 1 < gKeys.size(); i++){
		const CamKey &a = gKeys[i], &b = gKeys[i + 1];
		float len = a.ms / 1000.0f;
		if(t < start + len){
			float f = a.cut || len <= 0.0f ? 1.0f : (t - start) / len;
			pos->x = a.pos.x + (b.pos.x - a.pos.x) * f;
			pos->y = a.pos.y + (b.pos.y - a.pos.y) * f;
			pos->z = a.pos.z + (b.pos.z - a.pos.z) * f;
			look->x = a.look.x + (b.look.x - a.look.x) * f;
			look->y = a.look.y + (b.look.y - a.look.y) * f;
			look->z = a.look.z + (b.look.z - a.look.z) * f;
			return;
		}
		start += len;
	}
	*pos = gKeys.back().pos;
	*look = gKeys.back().look;
	*done = true;
}

int
totalMs(void)
{
	int ms = 0;
	for(size_t i = 0; i + 1 < gKeys.size(); i++)
		ms += gKeys[i].ms;
	return ms;
}

void
goTo(const CamKey &k)
{
	TheCamera.m_position = k.pos;
	TheCamera.m_target = k.look;
}

CamKey
currentView(void)
{
	CamKey k;
	k.pos = TheCamera.m_position;
	k.look = TheCamera.m_target;
	// A target on top of the camera would give no direction: look ahead.
	if(lengthOf(sub(k.look, k.pos)) < 0.01f)
		k.look = add(k.pos, { 0.0f, 1.0f, 0.0f });
	return k;
}

std::string
defaultSavePath(void)
{
	std::string dir = WorkspaceDefaultDir("gamemodes");
	return (dir.empty() ? std::string(".") : dir) + "/camera_" + gName + ".pwn";
}

void
appendf(std::string &out, const char *fmt, ...)
{
	char line[512];
	va_list args;
	va_start(args, fmt);
	vsnprintf(line, sizeof(line), fmt, args);
	va_end(args);
	out += line;
}

}	// namespace

int
CameraPathKeyCount(void)
{
	if(!gLoaded)
		load();
	return (int)gKeys.size();
}

void
CameraPathAddCurrentView(void)
{
	if(!gLoaded)
		load();
	gKeys.push_back(currentView());
	gSelected = (int)gKeys.size() - 1;
	save();
}

void
CameraPathClear(void)
{
	gKeys.clear();
	gSelected = -1;
	gPlaying = false;
	save();
}

bool
CameraPathPreviewing(void)
{
	return gPlaying;
}

void
CameraPathUpdate(float timeStep)
{
	if(!gPlaying)
		return;
	if(gKeys.empty()){
		gPlaying = false;
		return;
	}
	gPlayTime += timeStep;
	rw::V3d pos, look;
	bool done;
	viewAt(gPlayTime, &pos, &look, &done);
	TheCamera.m_position = pos;
	TheCamera.m_target = look;
	if(done)
		gPlaying = false;
}

std::string
BuildCameraPathCode(void)
{
	if(!gLoaded)
		load();
	std::string out;
	const char *n = gName;
	auto add = [&out](const char *fmt, auto... args){ appendf(out, fmt, args...); };
	add("// Camera path \"%s\", made with Haumea Studio (Game > Camera Path).\n", n);
	if(gKeys.empty()){
		add("// It has no views yet.\n");
		return out;
	}
	add("// Cam_%s_Play(playerid) runs it; the camera stays on the last view until\n"
		"// SetCameraBehindPlayer(playerid). Cam_%s_Stop(playerid) stops it, and\n"
		"// OnPlayerDisconnect should call it too.\n\n", n, n);
	size_t count = gKeys.size();
	add("static const Float:Cam_%s_Pos[%d][3] = {\n", n, (int)count);
	for(size_t i = 0; i < count; i++)
		add("\t{ %.4f, %.4f, %.4f }%s\n", gKeys[i].pos.x, gKeys[i].pos.y, gKeys[i].pos.z, i + 1 < count ? "," : "");
	add("};\n");
	add("static const Float:Cam_%s_Look[%d][3] = {\n", n, (int)count);
	for(size_t i = 0; i < count; i++)
		add("\t{ %.4f, %.4f, %.4f }%s\n", gKeys[i].look.x, gKeys[i].look.y, gKeys[i].look.z, i + 1 < count ? "," : "");
	add("};\n");
	// The time and the way from each view to the next (the last one's are unused).
	add("static const Cam_%s_Time[%d] = { ", n, (int)count);
	for(size_t i = 0; i < count; i++)
		add("%d%s", i + 1 < count ? std::max(gKeys[i].ms, 1) : 0, i + 1 < count ? ", " : " };\n");
	add("static const Cam_%s_Cut[%d] = { ", n, (int)count);
	for(size_t i = 0; i < count; i++)
		add("%d%s", gKeys[i].cut ? 1 : 0, i + 1 < count ? ", " : " };\n");
	add("static Cam_%s_Step[MAX_PLAYERS], Cam_%s_Timer[MAX_PLAYERS];\n\n", n, n);

	add("forward Cam_%s_Next(playerid);\n", n);
	add("public Cam_%s_Next(playerid)\n{\n", n);
	add("\tnew i = Cam_%s_Step[playerid];\n", n);
	add("\tCam_%s_Timer[playerid] = 0;\n", n);
	add("\tif(i + 1 >= sizeof(Cam_%s_Time))\n\t\treturn 0;\n", n);
	// A jump cut sets the next view at once and holds it; otherwise the
	// camera glides there. (CAMERA_CUT in the Interpolate natives only means
	// "start from the first point", which would glide too.)
	add("\tif(Cam_%s_Cut[i])\n\t{\n", n);
	add("\t\tSetPlayerCameraPos(playerid, Cam_%s_Pos[i + 1][0], Cam_%s_Pos[i + 1][1], Cam_%s_Pos[i + 1][2]);\n", n, n, n);
	add("\t\tSetPlayerCameraLookAt(playerid, Cam_%s_Look[i + 1][0], Cam_%s_Look[i + 1][1], Cam_%s_Look[i + 1][2]);\n", n, n, n);
	add("\t}\n\telse\n\t{\n");
	add("\t\tInterpolateCameraPos(playerid, Cam_%s_Pos[i][0], Cam_%s_Pos[i][1], Cam_%s_Pos[i][2],\n"
		"\t\t\tCam_%s_Pos[i + 1][0], Cam_%s_Pos[i + 1][1], Cam_%s_Pos[i + 1][2], Cam_%s_Time[i], CAMERA_MOVE);\n", n, n, n, n, n, n, n);
	add("\t\tInterpolateCameraLookAt(playerid, Cam_%s_Look[i][0], Cam_%s_Look[i][1], Cam_%s_Look[i][2],\n"
		"\t\t\tCam_%s_Look[i + 1][0], Cam_%s_Look[i + 1][1], Cam_%s_Look[i + 1][2], Cam_%s_Time[i], CAMERA_MOVE);\n", n, n, n, n, n, n, n);
	add("\t}\n");
	add("\tCam_%s_Step[playerid] = i + 1;\n", n);
	add("\tCam_%s_Timer[playerid] = SetTimerEx(\"Cam_%s_Next\", Cam_%s_Time[i], false, \"i\", playerid);\n", n, n, n);
	add("\treturn 1;\n}\n\n");

	add("stock Cam_%s_Stop(playerid)\n{\n", n);
	add("\tif(Cam_%s_Timer[playerid])\n\t{\n\t\tKillTimer(Cam_%s_Timer[playerid]);\n\t\tCam_%s_Timer[playerid] = 0;\n\t}\n", n, n, n);
	add("\treturn 1;\n}\n\n");

	add("stock Cam_%s_Play(playerid)\n{\n", n);
	add("\tCam_%s_Stop(playerid);\n", n);
	add("\tCam_%s_Step[playerid] = 0;\n", n);
	add("\tSetPlayerCameraPos(playerid, Cam_%s_Pos[0][0], Cam_%s_Pos[0][1], Cam_%s_Pos[0][2]);\n", n, n, n);
	add("\tSetPlayerCameraLookAt(playerid, Cam_%s_Look[0][0], Cam_%s_Look[0][1], Cam_%s_Look[0][2]);\n", n, n, n);
	add("\tCam_%s_Next(playerid);\n", n);
	add("\treturn 1;\n}\n");
	return out;
}

void
DrawCameraPathWindow(bool *open)
{
	if(!gLoaded)
		load();
	const char *title = _("Camera Path###camera_path");
	ImGui::SetNextWindowSize(ImVec2(ImGui::GetFontSize() * 36.0f, ImGui::GetFontSize() * 30.0f), ImGuiCond_FirstUseEver);
	if(!ImGui::Begin(title, open)){
		ImGui::End();
		return;
	}
	ImGui::TextWrapped("%s", _("Camera shots for a cutscene or a login screen: move the 3D view to a shot and add it. "
		"The script moves the camera from each to the next (InterpolateCameraPos and InterpolateCameraLookAt)."));
	if(UiInputText(_("Name"), gName, sizeof(gName))){
		sanitizeName(gName);
		save();
	}
	ImGui::SetItemTooltip(_("Part of the Pawn names: Cam_%s_Play(playerid). Letters, digits and _."), gName);

	float w = ImGui::GetContentRegionAvail().x, gap = ImGui::GetStyle().ItemSpacing.x;
	if(ImGui::Button(TI(ICON_FA_PLUS, "Add current view"), ImVec2(floorf((w - gap) * 0.5f), 0))){
		CameraPathAddCurrentView();
		Toast(TOAST_SPAWN, _("View %d added"), (int)gKeys.size());
	}
	ImGui::SetItemTooltip("%s", _("Where the 3D view's camera is now, and the point it looks at."));
	ImGui::SameLine();
	ImGui::BeginDisabled(gKeys.size() < 2);
	if(ImGui::Button(gPlaying ? TI(ICON_FA_STOP, "Stop") : TI(ICON_FA_PLAY, "Preview"), ImVec2(-FLT_MIN, 0))){
		gPlaying = !gPlaying;
		gPlayTime = 0.0f;
	}
	ImGui::EndDisabled();
	ImGui::SetItemTooltip(_("Plays it in the 3D view, %.1f s."), totalMs() / 1000.0f);

	// The keys: go to one, take the current view into it, its time and way to the next.
	int remove = -1, later = -1;
	bool changed = false;
	ImGuiTableFlags flags = ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_ScrollY |
		ImGuiTableFlags_SizingFixedFit;
	float listH = std::max(ImGui::GetFontSize() * 8.0f, ImGui::GetContentRegionAvail().y - ImGui::GetFrameHeightWithSpacing() * 3.2f);
	if(ImGui::BeginTable("##camera_keys", 4, flags, ImVec2(0, listH))){
		ImGui::TableSetupColumn("#", ImGuiTableColumnFlags_WidthFixed);
		ImGui::TableSetupColumn(_("View"), ImGuiTableColumnFlags_WidthStretch);
		ImGui::TableSetupColumn(_("To the next"), ImGuiTableColumnFlags_WidthFixed);
		ImGui::TableSetupColumn("##actions", ImGuiTableColumnFlags_WidthFixed);
		ImGui::TableSetupScrollFreeze(0, 1);
		ImGui::TableHeadersRow();
		for(int i = 0; i < (int)gKeys.size(); i++){
			CamKey &k = gKeys[i];
			ImGui::PushID(i);
			ImGui::TableNextRow();
			ImGui::TableNextColumn();
			char num[8];
			snprintf(num, sizeof(num), "%d", i + 1);
			if(ImGui::Selectable(num, gSelected == i, ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowOverlap)){
				gSelected = i;
				gPlaying = false;
				goTo(k);
			}
			ImGui::SetItemTooltip("%s", _("Click to look through it in the 3D view."));
			ImGui::TableNextColumn();
			ImGui::Text("%.1f, %.1f, %.1f", k.pos.x, k.pos.y, k.pos.z);
			ImGui::TextDisabled(_("looks at %.1f, %.1f, %.1f"), k.look.x, k.look.y, k.look.z);
			ImGui::TableNextColumn();
			if(i + 1 < (int)gKeys.size()){
				ImGui::SetNextItemWidth(ImGui::GetFontSize() * 7.0f);
				if(ImGui::InputInt("ms", &k.ms, 250, 1000)){
					k.ms = std::max(k.ms, 0);
					changed = true;
				}
				ImGui::SetItemTooltip("%s", _("Milliseconds from this view to the next."));
				int way = k.cut ? 1 : 0;
				const char *ways[] = { _("Glide"), _("Jump cut") };
				ImGui::SetNextItemWidth(ImGui::GetFontSize() * 5.0f);
				if(ImGui::Combo("##way", &way, ways, 2)){
					k.cut = way == 1;
					changed = true;
				}
				ImGui::SetItemTooltip("%s", _("Glide: the camera moves smoothly to the next view (CAMERA_MOVE).\n"
					"Jump cut: it jumps there and stays for the time (CAMERA_CUT)."));
			}else
				ImGui::TextDisabled("%s", _("last"));
			ImGui::TableNextColumn();
			if(ImGui::SmallButton(ICON_FA_VIDEO "##take")){
				CamKey taken = currentView();
				k.pos = taken.pos;
				k.look = taken.look;
				changed = true;
			}
			ImGui::SetItemTooltip("%s", _("Replace it with the current view"));
			ImGui::SameLine();
			ImGui::BeginDisabled(i + 1 >= (int)gKeys.size());
			if(ImGui::SmallButton(ICON_FA_CARET_DOWN "##later"))
				later = i;
			ImGui::EndDisabled();
			ImGui::SetItemTooltip("%s", _("Later: swap it with the next one"));
			ImGui::SameLine();
			if(ImGui::SmallButton(ICON_FA_TRASH "##remove"))
				remove = i;
			ImGui::SetItemTooltip("%s", _("Remove"));
			ImGui::PopID();
		}
		ImGui::EndTable();
	}
	if(gKeys.empty())
		ImGui::TextDisabled("%s", _("No views yet: move the camera to the first shot and add it."));
	if(later >= 0 && later + 1 < (int)gKeys.size()){
		std::swap(gKeys[later], gKeys[later + 1]);
		if(gSelected == later || gSelected == later + 1)
			gSelected = gSelected == later ? later + 1 : later;	// the same view, where it went
		changed = true;
	}
	if(remove >= 0){
		gKeys.erase(gKeys.begin() + remove);
		gSelected = -1;
		changed = true;
	}
	if(changed)
		save();

	// The Pawn: to the clipboard, or a file the gamemode includes.
	ImGui::BeginDisabled(gKeys.empty());
	w = ImGui::GetContentRegionAvail().x;
	if(ImGui::Button(TI(ICON_FA_COPY, "Copy Pawn"), ImVec2(floorf((w - gap) * 0.5f), 0))){
		ImGui::SetClipboardText(BuildCameraPathCode().c_str());
		Toast(TOAST_SAVE, "%s", _("Camera path code copied"));
	}
	ImGui::SetItemTooltip("%s", _("Paste it into your gamemode and call Cam_<name>_Play(playerid)."));
	ImGui::SameLine();
	if(ImGui::Button(TI(ICON_FA_FLOPPY_DISK, "Save .pwn..."), ImVec2(-FLT_MIN, 0))){
		snprintf(gSavePath, sizeof(gSavePath), "%s", defaultSavePath().c_str());
		ImGui::OpenPopup("##camera_path_save");
	}
	ImGui::EndDisabled();
	if(ImGui::BeginPopup("##camera_path_save")){
		ImGui::TextDisabled("%s", _("A file your gamemode includes (#include \"camera_<name>.pwn\")."));
		ImGui::SetNextItemWidth(ImGui::GetFontSize() * 28.0f);
		ImGui::InputText("##camera_path_file", gSavePath, sizeof(gSavePath));
		if(ImGui::Button(_("Save"))){
			std::string code = BuildCameraPathCode();
			std::string temporary = std::string(gSavePath) + ".tmp";
			FILE *f = EnsureParentDirectoriesForPath(gSavePath) ? fopen(temporary.c_str(), "wb") : nil;
			bool written = f && fwrite(code.data(), 1, code.size(), f) == code.size();
			if(f)
				written = fclose(f) == 0 && written;
			if(written && ReplaceFileWith(temporary.c_str(), gSavePath))
				Toast(TOAST_SAVE, _("Saved %s"), gSavePath);
			else{
				if(f)
					::remove(temporary.c_str());
				ToastFor(TOAST_SAVE, 5.0f, _("Could not save %s"), gSavePath);
			}
			ImGui::CloseCurrentPopup();
		}
		ImGui::EndPopup();
	}
	ImGui::End();
}
