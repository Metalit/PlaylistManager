#pragma once

namespace PlaylistCore {
    struct Playlist;
}

namespace SystemPlaylist {
    bool IsSystem(PlaylistCore::Playlist const* playlist);
    void Rebuild();
}
