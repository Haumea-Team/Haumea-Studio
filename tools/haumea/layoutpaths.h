// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "editorxml.h"
#include <map>
#include <memory>
#include <string>
#include <vector>
struct ImVec2;
void LayoutPathsPanel();
void LayoutPathsOverlay(bool enabled);
bool LayoutPathsHandleViewport();
bool LayoutPathsGizmo();
bool LayoutPathsOwnsMouse();
void ResetLayoutPaths();
EditorXML::Node WriteLayoutPathsXML();
bool ReadLayoutPathsXML(const EditorXML::Node &, std::string *error, bool apply = true);
void RestoreLayoutPaths(const std::shared_ptr<void> &);
int LayoutPathCount();
bool LayoutPathPointScreen(ImVec2 *, int index, int handle = 0); // 0 knot, 1 outgoing, 2 midpoint
float LayoutPathPointHeight(int index);
int LayoutPathObjectCount();
int LayoutPathUpsideDownCount();
bool LayoutPathObjectsMatch();
void LayoutPathsReferencedObjects(std::vector<int> &out);
// Namaka's entry (agent bridge): op + key=value fields, answered as JSON members
// in *json; each change is one undo step. ops: list, get, new, set, add_point,
// insert_point, remove_point, move_point, generate, detach, delete.
bool LayoutPathsAgent(const std::string &op, const std::map<std::string, std::string> &fields,
	std::string *json, std::string *error);
// Full state for an agent session to restore on rollback (RestoreLayoutPaths).
std::shared_ptr<void> LayoutPathsSnapshot();
