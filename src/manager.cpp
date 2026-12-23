#include "manager.hpp"

#include <algorithm>
#include <cctype>
#include <future>

#include "GlobalNamespace/LevelCollectionNavigationController.hpp"
#include "GlobalNamespace/LevelCollectionViewController.hpp"
#include "GlobalNamespace/LevelFilteringNavigationController.hpp"
#include "GlobalNamespace/LevelSelectionNavigationController.hpp"
#include "bsml/shared/BSML/MainThreadScheduler.hpp"
#include "bsml/shared/Helpers/getters.hpp"
#include "customtypes/allsongs.hpp"
#include "customtypes/mainmenu.hpp"
#include "customtypes/playlistgrid.hpp"
#include "customtypes/playlistinfo.hpp"
#include "customtypes/playlistsongs.hpp"
#include "main.hpp"
#include "metacore/shared/songs.hpp"
#include "playlistcore/shared/PlaylistCore.hpp"
#include "shortcuts.hpp"
#include "songcore/shared/SongCore.hpp"
#include "utils.hpp"
#include "web-utils/shared/WebUtils.hpp"

using namespace PlaylistManager;

namespace Manager {
    std::optional<PlaylistCore::Playlist> addingPlaylist = std::nullopt;
    PlaylistCore::Playlist* selectedPlaylist = nullptr;
    GlobalNamespace::BeatmapLevel* selectedLevel = nullptr;
    bool shouldReload = false;
    std::string packIdFromShortcut = "";

    bool selectingPlaylists = false;
    bool rangeSelecting = false;
    PlaylistCore::Playlist* rangeAnchor = nullptr;
    std::set<PlaylistCore::Playlist*> playlistSelection;

    PlaylistCore::Playlist* processingPlaylist = nullptr;
    bool syncing = false;
    bool downloading = false;
    bool compiling = false;
    std::vector<PlaylistCore::Playlist*> processingQueue;
    std::vector<PlaylistCore::Playlist*> syncQueue;
    size_t syncTotal = 0;
    bool batchHadDownloads = false;
    bool batchSynced = false;

    GlobalNamespace::BeatmapLevel* addingLevel = nullptr;

    GlobalNamespace::LevelSelectionNavigationController* selectionController;

    static void RefreshInfo() {
        if (MainMenu::InstanceCreated())
            PlaylistInfo::GetInstance()->Refresh();
    }

    static void RefreshInfoProcessing() {
        if (MainMenu::InstanceCreated())
            PlaylistInfo::GetInstance()->RefreshProcessing();
    }

    GlobalNamespace::LevelSelectionNavigationController* GetSelectionNavigationController() {
        if (!selectionController)
            selectionController = UnityEngine::Object::FindObjectOfType<GlobalNamespace::LevelSelectionNavigationController*>(true);
        return selectionController;
    }

    void PresentMenu() {
        selectedLevel = MetaCore::Songs::GetSelectedLevel(false);
        BSML::Helpers::GetMainFlowCoordinator()->YoungestChildFlowCoordinatorOrSelf()->PresentFlowCoordinator(
            MainMenu::GetInstance(), nullptr, HMUI::ViewController::AnimationDirection::Horizontal, false, false
        );
    }

    void Invalidate() {
        addingPlaylist = std::nullopt;
        selectedPlaylist = nullptr;
        selectedLevel = nullptr;
        shouldReload = false;
        packIdFromShortcut = "";
        selectingPlaylists = false;
        rangeSelecting = false;
        rangeAnchor = nullptr;
        playlistSelection.clear();
        processingPlaylist = nullptr;
        syncing = false;
        downloading = false;
        compiling = false;
        processingQueue.clear();
        syncQueue.clear();
        syncTotal = 0;
        batchHadDownloads = false;
        batchSynced = false;
        selectionController = nullptr;
        Shortcuts::Invalidate();
    }

    void PresentAddShortcut(GlobalNamespace::BeatmapLevel* level) {
        if (auto nav = GetSelectionNavigationController())
            packIdFromShortcut = (std::string) nav->selectedBeatmapLevelPack->packID;
        MainMenu::GetInstance()->presentDestination = 0;
        addingLevel = level;
        PresentMenu();
    }

    void PresentCreateShortcut() {
        if (auto nav = GetSelectionNavigationController())
            packIdFromShortcut = (std::string) nav->selectedBeatmapLevelPack->packID;
        ResetAddition();
        MainMenu::GetInstance()->presentDestination = 1;
        PresentMenu();
    }

    void PresentEditShortcut(PlaylistCore::Playlist* playlist) {
        if (!playlist)
            return;
        if (auto nav = GetSelectionNavigationController())
            packIdFromShortcut = (std::string) nav->selectedBeatmapLevelPack->packID;
        selectedPlaylist = playlist;
        MainMenu::GetInstance()->presentDestination = 2;
        PresentMenu();
    }

    void PresentEditShortcut(GlobalNamespace::BeatmapLevelPack* pack) {
        PresentEditShortcut(PlaylistCore::GetPlaylistWithPrefix(pack->packID));
    }

    bool InAddShortcut() {
        return addingLevel != nullptr;
    }

    void OnDetailExit() {
        selectedPlaylist = nullptr;
    }

    void OnMenuExit() {
        if (shouldReload)
            Reload();
        // fix weird view controller layout issue and update playlists if necessary
        auto nav = GetSelectionNavigationController();
        if (nav && nav->_levelFilteringNavigationController->isInViewControllerHierarchy) {
            auto filter = nav->_levelFilteringNavigationController;
            filter->LayoutViewControllers(filter->viewControllers);
            if (!packIdFromShortcut.empty())
                filter->_levelPackIdToBeSelectedAfterPresent = packIdFromShortcut;
            filter->UpdateCustomSongs();
            // check that the task is completed instantly (it should be)
            if (!filter->_cancellationTokenSource && selectedLevel)
                nav->_levelCollectionNavigationController->SelectLevel(selectedLevel);
        }
        selectedPlaylist = nullptr;
        selectedLevel = nullptr;
        addingPlaylist = std::nullopt;
        addingLevel = nullptr;
        packIdFromShortcut = "";
        selectingPlaylists = false;
        rangeSelecting = false;
        rangeAnchor = nullptr;
        playlistSelection.clear();
    }

    bool IsCreatingPlaylist() {
        return addingPlaylist.has_value();
    }

    PlaylistCore::Playlist* GetSyncing() {
        if (syncing)
            return processingPlaylist;
        return nullptr;
    }

    PlaylistCore::Playlist* GetDownloading() {
        if (downloading)
            return processingPlaylist;
        return nullptr;
    }

    bool IsSyncing() {
        return syncing;
    }

    bool IsDownloading() {
        return downloading;
    }

    bool IsProcessing() {
        return syncing || downloading || compiling;
    }

    PlaylistCore::Playlist* GetSelectedPlaylist() {
        return selectedPlaylist;
    }

    bool IsSelectingPlaylists() {
        return selectingPlaylists;
    }

    void ToggleSelectingPlaylists() {
        if (selectingPlaylists) {
            StopSelectingPlaylists();
            return;
        }
        // entering select mode keeps the current selection but turns range select off
        selectingPlaylists = true;
        rangeSelecting = false;
        rangeAnchor = nullptr;
    }

    void StopSelectingPlaylists() {
        selectingPlaylists = false;
        rangeSelecting = false;
        rangeAnchor = nullptr;
        playlistSelection.clear();
    }

    void TogglePlaylistSelection(PlaylistCore::Playlist* playlist) {
        if (!playlist || !selectingPlaylists)
            return;
        if (!playlistSelection.erase(playlist))
            playlistSelection.emplace(playlist);
    }

    bool IsPlaylistSelected(PlaylistCore::Playlist* playlist) {
        return playlistSelection.contains(playlist);
    }

    std::vector<PlaylistCore::Playlist*> GetSelectedPlaylists() {
        std::vector<PlaylistCore::Playlist*> ret;
        for (auto playlist : PlaylistCore::GetLoadedPlaylists()) {
            if (playlistSelection.contains(playlist))
                ret.emplace_back(playlist);
        }
        return ret;
    }

    bool IsRangeSelecting() {
        return rangeSelecting;
    }

    void ToggleRangeSelecting() {
        rangeSelecting = !rangeSelecting;
        rangeAnchor = nullptr;
    }

    void RangeSelectPlaylist(PlaylistCore::Playlist* playlist) {
        if (!rangeSelecting || !playlist)
            return;
        auto loaded = PlaylistCore::GetLoadedPlaylists();
        auto it = std::find(loaded.begin(), loaded.end(), playlist);
        if (it == loaded.end())
            return;
        int idx = it - loaded.begin();
        auto anchorIt = rangeAnchor ? std::find(loaded.begin(), loaded.end(), rangeAnchor) : loaded.end();
        if (anchorIt == loaded.end()) {
            // first click becomes the anchor
            rangeAnchor = playlist;
            playlistSelection.emplace(playlist);
            return;
        }
        int anchorIdx = anchorIt - loaded.begin();
        int from = std::min(anchorIdx, idx);
        int to = std::max(anchorIdx, idx);
        for (int i = from; i <= to; i++)
            playlistSelection.emplace(loaded[i]);
        // next range starts from the last clicked playlist
        rangeAnchor = playlist;
    }

    void SelectAllPlaylists() {
        for (auto playlist : PlaylistCore::GetLoadedPlaylists())
            playlistSelection.emplace(playlist);
        rangeAnchor = nullptr;
        rangeSelecting = false;
        selectingPlaylists = true;
    }

    void DeselectAllPlaylists() {
        playlistSelection.clear();
        rangeAnchor = nullptr;
    }

    static std::vector<PlaylistCore::Playlist*> GetActionTargets() {
        if (selectingPlaylists)
            return GetSelectedPlaylists();
        if (selectedPlaylist && !addingPlaylist.has_value())
            return {selectedPlaylist};
        return {};
    }

    void SelectPlaylist(PlaylistCore::Playlist* playlist) {
        logger.info("playlist {} ({}) selected", playlist->name, fmt::ptr(playlist));
        if (addingLevel) {
            PlaylistCore::AddSongToPlaylist(playlist, addingLevel);
            Shortcuts::RefreshPlaylistList();
            addingLevel = nullptr;
            MainMenu::GetInstance()->HandleScreenSystemBackButtonWasPressed();
            return;
        }
        // todo: confirm cancel (or do something else idk)
        addingPlaylist.reset();
        selectedPlaylist = playlist;
        MainMenu::GetInstance()->ShowDetail();
    }

    void BeginAddition() {
        if (IsCreatingPlaylist())
            return;
        ResetAddition();
    }

    void ResetAddition() {
        addingPlaylist.emplace();
        auto& json = addingPlaylist->playlistJSON;
        json.PlaylistTitle = "New Playlist";
        json.PlaylistAuthor = "Playlist Manager";
        selectedPlaylist = &addingPlaylist.value();
        PlaylistGrid::GetInstance()->Refresh();
        PlaylistInfo::GetInstance()->Refresh();
        MainMenu::GetInstance()->ShowCreation();
    }

    void ConfirmAddition(bool select) {
        logger.info("adding new playlist {}", addingPlaylist->playlistJSON.PlaylistTitle);
        shouldReload = false;
        auto [_, added] = PlaylistCore::AddPlaylist(addingPlaylist->playlistJSON, true);
        if (addingPlaylist->imageIndex != -1)
            PlaylistCore::ChangePlaylistCover(added, addingPlaylist->imageIndex);
        addingPlaylist.reset();
        selectedPlaylist = nullptr;
        PlaylistGrid::GetInstance()->Refresh();
        MainMenu::GetInstance()->ShowGrid();
        if (select)
            SelectPlaylist(added);
        else
            RefreshInfo();
    }

    void CancelAddition() {
        addingPlaylist.reset();
        selectedPlaylist = nullptr;
        PlaylistGrid::GetInstance()->Refresh();
        MainMenu::GetInstance()->ShowGrid();
        RefreshInfo();
    }

    void SetShouldReload(PlaylistCore::Playlist* fullReloadPlaylist) {
        shouldReload = true;
        if (fullReloadPlaylist)
            PlaylistCore::MarkPlaylistForReload(fullReloadPlaylist);
    }

    void Reload() {
        shouldReload = false;
        PlaylistCore::ReloadPlaylists();
    }

    void SetPlaylistName(std::string value) {
        if (!selectedPlaylist)
            return;
        selectedPlaylist->playlistJSON.PlaylistTitle = value;
        if (!addingPlaylist)
            selectedPlaylist->Save();
        // PlaylistInfo::GetInstance()->Refresh();
    }

    void SetPlaylistAuthor(std::string value) {
        if (!selectedPlaylist)
            return;
        if (value.empty())
            selectedPlaylist->playlistJSON.PlaylistAuthor = std::nullopt;
        else
            selectedPlaylist->playlistJSON.PlaylistAuthor = value;
        if (!addingPlaylist)
            selectedPlaylist->Save();
        // PlaylistInfo::GetInstance()->Refresh();
    }

    void SetPlaylistDescription(std::string value) {
        if (!selectedPlaylist)
            return;
        selectedPlaylist->playlistJSON.PlaylistDescription = value;
        if (!addingPlaylist)
            selectedPlaylist->Save();
        // PlaylistInfo::GetInstance()->Refresh();
    }

    void SetPlaylistCover(int imageIndex) {
        if (!selectedPlaylist && !addingPlaylist)
            return;
        if (addingPlaylist)
            addingPlaylist->imageIndex = imageIndex;
        else
            PlaylistCore::ChangePlaylistCover(selectedPlaylist, imageIndex);
        PlaylistInfo::GetInstance()->Refresh();
    }

    static void DeletePlaylists(std::vector<PlaylistCore::Playlist*> const& targets) {
        selectingPlaylists = false;
        rangeSelecting = false;
        rangeAnchor = nullptr;
        playlistSelection.clear();
        selectedPlaylist = nullptr;
        for (auto playlist : targets) {
            logger.info("deleting playlist {}", playlist->name);
            PlaylistCore::DeletePlaylist(playlist);
        }
        Reload();
        MainMenu::GetInstance()->ShowGrid();
        PlaylistGrid::GetInstance()->Refresh();
        RefreshInfo();
    }

    static void DeletePlaylistSongs(std::vector<PlaylistCore::Playlist*> const& targets) {
        std::vector<std::shared_future<void>> futures;
        for (auto playlist : targets) {
            std::vector<GlobalNamespace::BeatmapLevel*> levels;
            for (auto& song : playlist->playlistJSON.Songs) {
                if (auto level = MetaCore::Songs::FindLevel(song.LevelID))
                    levels.emplace_back(level);
            }
            for (auto level : levels) {
                if (auto custom = il2cpp_utils::try_cast<SongCore::SongLoader::CustomBeatmapLevel>(level)) {
                    logger.info("deleting song {} from playlist {}", level->levelID, playlist->name);
                    PlaylistCore::RemoveSongFromAllPlaylists(level);
                    futures.emplace_back(SongCore::API::Loading::DeleteSong(*custom));
                }
            }
        }
        if (futures.empty())
            return;
        BSML::MainThreadScheduler::ScheduleUntil(
            [futures]() {
                for (auto& future : futures) {
                    if (!future.valid() || future.wait_for(std::chrono::nanoseconds(0)) != std::future_status::ready)
                        return false;
                }
                return true;
            },
            []() { SongCore::API::Loading::RefreshSongs(); }
        );
    }

    void Delete() {
        auto targets = GetActionTargets();
        if (targets.empty())
            return;
        DeletePlaylists(targets);
    }

    void DeleteSongsInPlaylist() {
        auto targets = GetActionTargets();
        if (targets.empty())
            return;
        DeletePlaylistSongs(targets);
        RefreshInfo();
    }

    void DeleteSongsAndPlaylist() {
        auto targets = GetActionTargets();
        if (targets.empty())
            return;
        DeletePlaylistSongs(targets);
        DeletePlaylists(targets);
    }

    void ClearHighlights() {
        auto targets = GetActionTargets();
        if (targets.empty())
            return;
        for (auto playlist : targets) {
            for (auto& song : playlist->playlistJSON.Songs)
                song.Difficulties.reset();
            playlist->Save();
        }
        if (selectingPlaylists)
            RefreshInfo();
    }

    void ClearUndownloaded() {
        auto targets = GetActionTargets();
        if (targets.empty())
            return;
        for (auto playlist : targets)
            PlaylistCore::RemoveMissingSongsFromPlaylist(playlist);
        RefreshInfo();
    }

    void ClearSync() {
        auto targets = GetActionTargets();
        if (targets.empty())
            return;
        for (auto playlist : targets) {
            auto& json = playlist->playlistJSON;
            if (json.CustomData)
                json.CustomData->SyncURL.reset();
            playlist->Save();
        }
        RefreshInfo();
    }

    void DownloadProgress(int total, int done) {
        BSML::MainThreadScheduler::Schedule([total, done]() {
            if (!downloading)
                return;
            logger.info("download progress {}/{}", done, total);

            auto progress = MainMenu::GetProgress();
            progress->gameObject->active = true;
            progress->subText1->text = fmt::format("{} / {}", done, total);
            progress->SetProgress(done / (float) total);
        });
    }

    static void FinishDownload();

    static void FinishBatch() {
        auto queue = processingQueue;
        processingQueue.clear();
        syncQueue.clear();
        bool refreshSongs = batchHadDownloads;
        bool reloadPlaylists = batchSynced;
        batchHadDownloads = false;
        batchSynced = false;
        processingPlaylist = nullptr;
        syncing = false;
        downloading = false;
        compiling = false;
        syncTotal = 0;
        shouldReload = false;
        MainMenu::GetProgress()->gameObject->active = false;
        MainMenu::GetSyncProgress()->gameObject->active = false;
        RefreshInfoProcessing();
        if (refreshSongs || reloadPlaylists) {
            for (auto playlist : queue)
                PlaylistCore::MarkPlaylistForReload(playlist);
            if (refreshSongs)
                SongCore::API::Loading::RefreshSongs();
            else
                PlaylistCore::ReloadPlaylists();
        }
        RefreshInfo();
    }

    static void StartNextSync();
    static void CompileDownloadBatch();

    static void StartDownloadPhase() {
        syncing = false;
        compiling = true;
        processingPlaylist = nullptr;
        auto bar = MainMenu::GetSyncProgress();
        bar->headerText->text = "Compiling Downloads...";
        bar->subText1->text = fmt::format("{} playlists", processingQueue.size());
        bar->SetProgress(1.0f);
        // let the compiling bar show up before the download list is built
        BSML::MainThreadScheduler::Schedule([]() { CompileDownloadBatch(); });
    }

    static void CompileDownloadBatch() {
        if (!compiling)
            return;
        compiling = false;
        // collect the missing songs of every playlist in the batch, only once per song
        std::vector<std::string> levelIds;
        std::set<std::string> seen;
        for (auto playlist : processingQueue) {
            for (auto& song : playlist->playlistJSON.Songs) {
                if (MetaCore::Songs::FindLevel(song.LevelID))
                    continue;
                std::string key = song.LevelID;
                std::transform(key.begin(), key.end(), key.begin(), [](unsigned char c) { return std::tolower(c); });
                if (!seen.emplace(key).second)
                    continue;
                levelIds.emplace_back(song.LevelID);
            }
        }
        if (levelIds.empty()) {
            FinishBatch();
            return;
        }
        // give playlist core one fake playlist so all songs download in one batch
        auto dummy = new PlaylistCore::Playlist();
        dummy->playlistCS = SongCore::SongLoader::CustomLevelPack::New("playlistmanager_batch", "Playlist Manager", nullptr);
        for (auto& id : levelIds) {
            PlaylistCore::BPSong song;
            song.LevelID = id;
            dummy->playlistJSON.Songs.emplace_back(std::move(song));
        }
        downloading = true;
        batchHadDownloads = false;
        processingPlaylist = processingQueue.size() == 1 ? processingQueue[0] : nullptr;
        logger.info("downloading missing songs for {} playlists ({} songs)", processingQueue.size(), levelIds.size());
        MainMenu::GetSyncProgress()->gameObject->active = false;
        RefreshInfoProcessing();
        PlaylistCore::DownloadMissingSongsFromPlaylist(
            dummy,
            [dummy]() {
                delete dummy;
                FinishDownload();
            },
            DownloadProgress
        );
    }

    static void FinishSyncFailure(PlaylistCore::Playlist* playlist) {
        processingQueue.erase(std::remove(processingQueue.begin(), processingQueue.end(), playlist), processingQueue.end());
        processingPlaylist = nullptr;
        syncing = false;
        if (!syncQueue.empty()) {
            StartNextSync();
            return;
        }
        StartDownloadPhase();
    }

    static void FinishSyncFetch() {
        processingPlaylist = nullptr;
        syncing = false;
        if (!syncQueue.empty()) {
            StartNextSync();
            return;
        }
        StartDownloadPhase();
    }

    static void StartNextSync() {
        if (syncQueue.empty()) {
            StartDownloadPhase();
            return;
        }
        auto playlist = syncQueue.front();
        syncQueue.erase(syncQueue.begin());
        if (!playlist->playlistJSON.CustomData || !playlist->playlistJSON.CustomData->SyncURL) {
            StartNextSync();
            return;
        }
        processingPlaylist = playlist;
        downloading = false;
        syncing = true;
        logger.info("syncing playlist {}", playlist->name);
        size_t syncDone = syncTotal > syncQueue.size() ? syncTotal - syncQueue.size() - 1 : 0;
        auto bar = MainMenu::GetSyncProgress();
        bar->headerText->text = "Syncing Playlists...";
        bar->subText1->text = fmt::format("{} / {}", syncDone, syncTotal);
        bar->SetProgress(syncTotal ? syncDone / (float) syncTotal : 0.0f);
        RefreshInfoProcessing();

        auto url = *playlist->playlistJSON.CustomData->SyncURL;
        WebUtils::GetAsync<WebUtils::StringResponse>({url}, [url, playlist](WebUtils::StringResponse response) {
            BSML::MainThreadScheduler::Schedule([url, response, playlist]() {
                if (!syncing || processingPlaylist != playlist)
                    return;
                if (!response.responseData || !response.IsSuccessful()) {
                    logger.error("{} request failed: {} {}", url, response.httpCode, response.curlStatus);
                    FinishSyncFailure(playlist);
                    return;
                }
                try {
                    ReadFromString(*response.responseData, processingPlaylist->playlistJSON);
                } catch (JSONException const& exc) {
                    logger.error("reading playlist sync response failed: {} ({})", exc.what(), url);
                }
                // keep sync url if none is downloaded
                if (!processingPlaylist->playlistJSON.CustomData)
                    processingPlaylist->playlistJSON.CustomData.emplace();
                if (!processingPlaylist->playlistJSON.CustomData->SyncURL)
                    processingPlaylist->playlistJSON.CustomData->SyncURL = url;
                processingPlaylist->Save();
                SetShouldReload(processingPlaylist);
                batchSynced = true;
                FinishSyncFetch();
            });
        });
    }

    static void SyncTargets(std::vector<PlaylistCore::Playlist*> const& targets) {
        if (syncing || downloading || compiling)
            return;
        processingQueue.clear();
        syncQueue.clear();
        batchSynced = false;
        for (auto playlist : targets) {
            if (playlist->playlistJSON.CustomData && playlist->playlistJSON.CustomData->SyncURL.has_value()) {
                processingQueue.emplace_back(playlist);
                syncQueue.emplace_back(playlist);
            }
        }
        if (processingQueue.empty())
            return;
        syncTotal = syncQueue.size();
        batchHadDownloads = false;
        StartNextSync();
    }

    void Sync() {
        SyncTargets(GetActionTargets());
    }

    void SyncPlaylist(PlaylistCore::Playlist* playlist) {
        if (playlist)
            SyncTargets({playlist});
    }

    static void FinishDownload() {
        if (!downloading)
            return;
        logger.info("finishing missing songs download batch");
        MainMenu::GetProgress()->gameObject->active = false;
        batchHadDownloads = true;
        downloading = false;
        FinishBatch();
    }

    void DownloadMissing() {
        if (syncing || downloading || compiling)
            return;
        auto targets = GetActionTargets();
        processingQueue.clear();
        syncQueue.clear();
        batchSynced = false;
        syncTotal = 0;
        for (auto playlist : targets)
            processingQueue.emplace_back(playlist);
        if (processingQueue.empty())
            return;
        batchHadDownloads = false;
        StartDownloadPhase();
    }
}
