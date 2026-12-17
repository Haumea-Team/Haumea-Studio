// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <string>

// Community prefabs: reviewed and published in the Haumea-Team/prefabs repo
// (index.json + .haumea files), downloaded into the config folder's
// community_prefabs. Sharing opens a submission on that repo.
// HAUMEA_PREFABS_URL overrides the source (folder URL ending in /) for tests and
// forks; plain http only for the updater's test server.

enum { COMMUNITY_IDLE, COMMUNITY_RUNNING, COMMUNITY_DONE, COMMUNITY_FAILED };

// On a worker thread.
void CommunityPrefabsRefresh(void);
// message: "12 prefabs", or an error.
int CommunityPrefabsState(std::string *message);
// True once after a fetch finishes: re-read the prefab list.
bool CommunityPrefabsTakeChanged(void);
// "" without a config folder.
std::string CommunityPrefabsDir(void);
// "" when the index doesn't say.
std::string CommunityPrefabAuthor(const std::string &path);
// Copies the prefab text and opens the submission page. False (with why) when
// unreadable or it contains custom models.
bool CommunityPrefabShare(const std::string &path, const std::string &name, std::string *error);
// For tests.
std::string CommunityPrefabSubmitUrl(const std::string &name, const std::string &text);
