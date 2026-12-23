#pragma once

#include <set>
#include <vector>

#include "playlistcore/shared/PlaylistCore.hpp"

namespace Manager {
    void PresentMenu();
    void Invalidate();

    void PresentAddShortcut(GlobalNamespace::BeatmapLevel* level);
    void PresentCreateShortcut();
    void PresentEditShortcut(PlaylistCore::Playlist* playlist);
    void PresentEditShortcut(GlobalNamespace::BeatmapLevelPack* pack);
    bool InAddShortcut();

    void OnDetailExit();
    void OnMenuExit();

    bool IsCreatingPlaylist();
    PlaylistCore::Playlist* GetSyncing();
    PlaylistCore::Playlist* GetDownloading();
    bool IsSyncing();
    bool IsDownloading();
    bool IsProcessing();
    PlaylistCore::Playlist* GetSelectedPlaylist();
    void SelectPlaylist(PlaylistCore::Playlist* playlist);

    bool IsSelectingPlaylists();
    void ToggleSelectingPlaylists();
    void StopSelectingPlaylists();
    void TogglePlaylistSelection(PlaylistCore::Playlist* playlist);
    bool IsPlaylistSelected(PlaylistCore::Playlist* playlist);
    std::vector<PlaylistCore::Playlist*> GetSelectedPlaylists();
    bool IsRangeSelecting();
    void ToggleRangeSelecting();
    void RangeSelectPlaylist(PlaylistCore::Playlist* playlist);
    void SelectAllPlaylists();
    void DeselectAllPlaylists();

    void BeginAddition();
    void ResetAddition();
    void ConfirmAddition(bool select);
    void CancelAddition();

    void SetShouldReload(PlaylistCore::Playlist* fullReloadPlaylist = nullptr);
    void Reload();

    void SetPlaylistName(std::string value);
    void SetPlaylistAuthor(std::string value);
    void SetPlaylistDescription(std::string value);
    void SetPlaylistCover(int imageIndex);

    void Delete();
    void DeleteSongsInPlaylist();
    void DeleteSongsAndPlaylist();
    void ClearHighlights();
    void ClearUndownloaded();
    void ClearSync();
    void DownloadMissing();
    void Sync();
    void SyncPlaylist(PlaylistCore::Playlist* playlist);
}
