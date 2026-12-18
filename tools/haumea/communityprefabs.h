// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <string>

// Community prefabs: ones other people made, reviewed and published in the
// Haumea-Team/prefabs repository (index.json and the .haumea files). The
// Prefabs tab downloads them into the config folder's community_prefabs,
// where they are listed as the Community folder. Sharing one sends it for
// review; once it is reviewed and added, everyone gets it at their next refresh.
//
// HAUMEA_PREFABS_URL names another place for the index and files (a folder
// URL ending in /), for tests and forks; plain http only for the test
// server the updater allows.

enum { COMMUNITY_IDLE, COMMUNITY_RUNNING, COMMUNITY_DONE, COMMUNITY_FAILED };

// Starts fetching the index and the prefabs it lists, on a worker thread.
void CommunityPrefabsRefresh(void);
// The state, and what to say about it ("12 prefabs", an error).
int CommunityPrefabsState(std::string *message);
// True once after a fetch finishes: the prefab list should be read again.
bool CommunityPrefabsTakeChanged(void);
// Where the downloaded prefabs are, "" without a config folder.
std::string CommunityPrefabsDir(void);
// Who made a downloaded prefab, from the index ("" when it doesn't say).
std::string CommunityPrefabAuthor(const std::string &path);
// Sharing: the prefab and what the form says about it go to the reports
// server (HAUMEA_PREFABS_SUBMIT_URL for tests), which opens the review on
// Haumea-Team/prefabs: no GitHub account needed. False (and why) when it
// can't be shared: unreadable, too big, or custom models in it.
struct CommunityPrefabSubmission
{
	std::string path, name, place, tags, author;
};
bool CommunityPrefabShareable(const std::string &path, std::string *text, std::string *error);
bool CommunityPrefabSend(const CommunityPrefabSubmission &sub, std::string *error);
// COMMUNITY_RUNNING while sending; DONE or FAILED (and why) once, then IDLE.
int CommunityPrefabSendState(std::string *message);
// The old way, for people who'd rather: the prefab on the clipboard and the
// GitHub issue page opened with it.
bool CommunityPrefabShareOnGitHub(const std::string &path, const std::string &name, std::string *error);
// The submission page's address for a prefab (for tests).
std::string CommunityPrefabSubmitUrl(const std::string &name, const std::string &text);
