#include "systemplaylist.hpp"

#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "assets.hpp"
#include "bsml/shared/Helpers/utilities.hpp"
#include "main.hpp"
#include "playlistcore/shared/PlaylistCore.hpp"
#include "playlistcore/shared/Utils.hpp"
#include "songcore/shared/SongCore.hpp"

namespace SystemPlaylist {
    namespace {
        constexpr char const* Title = "Unsorted";
        constexpr char const* Author = "PlaylistManager (system)";
        constexpr char const* CoverFileName = "playlistmanager_unsorted";
        bool rebuilding = false;
        bool coverChecked = false;

        UnityEngine::Texture2D* CreateCoverImage() {
            return BSML::Utilities::LoadTextureRaw(static_cast<ArrayW<uint8_t>>(IncludedAssets::covers::unsorted_png));
        }

        PlaylistCore::Playlist* Get() {
            for (auto* playlist : PlaylistCore::GetLoadedPlaylists()) {
                if (IsSystem(playlist))
                    return playlist;
            }
            return nullptr;
        }

        void EnsureCover(PlaylistCore::Playlist* playlist) {
            if (coverChecked)
                return;

            auto* cover = CreateCoverImage();
            auto expectedImage = PlaylistCore::Utils::ProcessImage(cover, true);
            if (!playlist->playlistJSON.ImageString || *playlist->playlistJSON.ImageString != expectedImage) {
                auto imageIndex = PlaylistCore::AddCoverImage(cover, CoverFileName);
                PlaylistCore::ChangePlaylistCover(playlist, imageIndex);
                logger.info("updated cover image for the system Unsorted playlist");
            }
            coverChecked = true;
        }
    }

    bool IsSystem(PlaylistCore::Playlist const* playlist) {
        return playlist && playlist->playlistJSON.PlaylistTitle == Title && playlist->playlistJSON.PlaylistAuthor &&
               *playlist->playlistJSON.PlaylistAuthor == Author;
    }

    void Rebuild() {
        if (rebuilding || !PlaylistCore::hasLoaded)
            return;

        rebuilding = true;
        auto* unsorted = Get();
        if (!unsorted) {
            auto [_, playlist] = PlaylistCore::AddPlaylist(Title, Author, nullptr, true);
            unsorted = playlist;
        }
        if (!unsorted) {
            logger.warn("could not create the system Unsorted playlist");
            rebuilding = false;
            return;
        }

        EnsureCover(unsorted);

        std::unordered_set<GlobalNamespace::BeatmapLevel*> assigned;
        for (auto* playlist : PlaylistCore::GetLoadedPlaylists()) {
            if (IsSystem(playlist))
                continue;
            for (auto* level : playlist->playlistCS->_beatmapLevels)
                assigned.emplace(level);
        }

        std::vector<GlobalNamespace::BeatmapLevel*> desiredLevels;
        auto allLevels = SongCore::API::Loading::GetAllLevels();
        desiredLevels.reserve(allLevels.size());
        for (auto* level : allLevels) {
            if (!assigned.contains(level))
                desiredLevels.emplace_back(level);
        }

        std::unordered_set<GlobalNamespace::BeatmapLevel*> currentSet;
        currentSet.reserve(unsorted->playlistCS->_beatmapLevels.size());
        for (auto* level : unsorted->playlistCS->_beatmapLevels)
            currentSet.emplace(level);

        std::unordered_set<GlobalNamespace::BeatmapLevel*> desiredSet(desiredLevels.begin(), desiredLevels.end());
        int added = 0;
        for (auto* level : desiredLevels)
            added += !currentSet.contains(level);
        int removed = 0;
        for (auto* level : currentSet)
            removed += !desiredSet.contains(level);

        bool orderChanged = desiredLevels.size() != unsorted->playlistCS->_beatmapLevels.size();
        if (!orderChanged) {
            for (size_t i = 0; i < desiredLevels.size(); i++) {
                if (desiredLevels[i] != unsorted->playlistCS->_beatmapLevels[i]) {
                    orderChanged = true;
                    break;
                }
            }
        }

        if (orderChanged) {
            std::unordered_map<std::string, PlaylistCore::BPSong> existingSongs;
            existingSongs.reserve(unsorted->playlistJSON.Songs.size());
            for (auto const& song : unsorted->playlistJSON.Songs)
                existingSongs.emplace(song.LevelID, song);

            std::vector<PlaylistCore::BPSong> desiredSongs;
            desiredSongs.reserve(desiredLevels.size());
            for (auto* level : desiredLevels) {
                std::string levelId = level->levelID;
                auto existing = existingSongs.find(levelId);
                if (existing != existingSongs.end()) {
                    desiredSongs.emplace_back(std::move(existing->second));
                } else {
                    PlaylistCore::BPSong song{};
                    song.LevelID = std::move(levelId);
                    song.SongName = std::string(level->songName);
                    desiredSongs.emplace_back(std::move(song));
                }
            }

            unsorted->playlistJSON.Songs = std::move(desiredSongs);
            unsorted->playlistCS->SetLevels(desiredLevels);
            unsorted->Save();
        }

        logger.info("updated Unsorted playlist in one batch: +{}, -{}, total {}", added, removed, desiredLevels.size());
        rebuilding = false;
    }
}
