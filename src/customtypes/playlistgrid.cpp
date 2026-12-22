#include "customtypes/playlistgrid.hpp"

#include <cmath>

#include "UnityEngine/Time.hpp"
#include "UnityEngine/UI/LayoutRebuilder.hpp"
#include "assets.hpp"
#include "bsml/shared/BSML.hpp"
#include "bsml/shared/Helpers/creation.hpp"
#include "customtypes/gridcell.hpp"
#include "customtypes/mainmenu.hpp"
#include "customtypes/playlistinfo.hpp"
#include "main.hpp"
#include "manager.hpp"
#include "metacore/shared/input.hpp"
#include "playlistcore/shared/PlaylistCore.hpp"

DEFINE_TYPE(PlaylistManager, PlaylistGrid);

using namespace PlaylistManager;

static constexpr int minCols = 5;
static constexpr int maxCols = 7;
static constexpr int cellSize = 14;
static constexpr int cellGap = 1;
static constexpr float thumbstickScrollSpeed = 60.0f;
static constexpr float thumbstickDeadzone = 0.15f;

inline constexpr int roundUpDiv(int a, int b) {
    return (a + b - 1) / b;
}

constexpr int calcParts(int length) {
    return (length + cellGap) / (cellSize + cellGap);
}

constexpr int calcCols(int height, int cellNum) {
    int rowCount = calcParts(height);
    return std::clamp(roundUpDiv(cellNum, rowCount), minCols, maxCols);
}

constexpr float calcWidth(int colCount) {
    return colCount * cellSize + (colCount - 1) * cellGap;
}

constexpr int calcClosePart(float pos, int max) {
    pos += cellGap / (float) 2;
    int rounded = pos / (cellSize + cellGap);
    return std::clamp(rounded, 0, max);
}

constexpr UnityEngine::Vector3 calcOffset(UnityEngine::Vector3 pos, UnityEngine::Rect rect) {
    pos.x -= rect.m_XMin;
    pos.y -= rect.m_YMin;
    return pos;
}

void PlaylistGrid::OnEnable() {
    name = "PlaylistGrid";
    rectTransform->anchorMin = {0.5, 0.5};
    rectTransform->anchorMax = {0.5, 0.5};
    rectTransform->sizeDelta = {std::max(calcWidth(minCols), rectTransform->sizeDelta.x), 80};
}

void PlaylistGrid::Update() {
    if (!scroller || !scroller->isActiveAndEnabled)
        return;
    // MetaCore's "Either" returns only the left controller for axes, so read both sticks directly
    float leftAxis = MetaCore::Input::GetThumbstick(MetaCore::Input::Controllers::Left).y;
    float rightAxis = MetaCore::Input::GetThumbstick(MetaCore::Input::Controllers::Right).y;
    float axis = std::abs(leftAxis) >= std::abs(rightAxis) ? leftAxis : rightAxis;
    if (std::abs(axis) < thumbstickDeadzone)
        return;
    float maxPos = scroller->get_maxPosition();
    if (maxPos <= 0.0f)
        return;
    float current = scroller->contentTransform->anchoredPosition.y;
    float target = std::clamp(current - axis * thumbstickScrollSpeed * UnityEngine::Time::get_deltaTime(), 0.0f, maxPos);
    if (std::abs(target - current) > 0.001f)
        scroller->ScrollTo(target, false);
}

void PlaylistGrid::DidActivate(bool firstActivation, bool addedToHierarchy, bool screenSystemEnabling) {
    if (firstActivation)
        BSML_FILE(playlistgrid);
    else
        Refresh();
    if (scroller)
        scroller->ScrollTo(0, false);
}

void PlaylistGrid::PostParse() {
    if (!grid || !addCell)
        return;
    grid->constraint = UnityEngine::UI::GridLayoutGroup::Constraint::FixedColumnCount;
    gridCells = ListW<GridCell*>::New();
    for (auto image : addCell->GetChild(0)->GetComponentsInChildren<HMUI::ImageView*>()) {
        image->_skew = 0;
        image->__Refresh();
    }
    Refresh();
}

void PlaylistGrid::OnDestroy() {
    instance = nullptr;
}

PlaylistGrid* PlaylistGrid::GetInstance() {
    if (!instance)
        instance = BSML::Helpers::CreateViewController<PlaylistGrid*>();
    return instance;
}

void PlaylistGrid::Refresh() {
    if (!grid || !addCell || !fakeCell || !scrollBar)
        return;

    auto playlists = PlaylistCore::GetLoadedPlaylists();
    int size = playlists.size();
    bool showAdd = !Manager::IsSelectingPlaylists();
    int totalCells = size + 1;

    float height = rectTransform->sizeDelta.y;
    int cols = calcCols(height, totalCells);
    grid->constraintCount = cols;
    int rows = roundUpDiv(totalCells, cols);
    bool overflow = rows > calcParts(height);
    rectTransform->sizeDelta = {calcWidth(cols) + (overflow ? 8 : 0), height};
    scrollBar->anchoredPosition = {calcWidth(cols) / 2 + 1, 0};
    scrollBar->gameObject->active = overflow;

    usedCells = 0;
    for (int i = 0; i < playlists.size(); i++) {
        auto& playlist = playlists[i];
        auto cell = GetCell(playlist->name, PlaylistCore::GetCoverImage(playlist));
        cell->SetSelected(Manager::IsPlaylistSelected(playlist));
        auto transform = cell->transform;
        cell->onDrag = [this, transform, size]() mutable {
            fakeCell->gameObject->active = true;
            int idx = GetIndexForPos(transform->localPosition);
            fakeCell->SetSiblingIndex(std::clamp(idx, 0, size - 1));
        };
        cell->onEndDrag = [this, i, transform, size, playlist]() mutable {
            fakeCell->SetAsLastSibling();
            fakeCell->gameObject->active = false;
            transform->SetSiblingIndex(i);

            int idx = GetIndexForPos(transform->localPosition);
            idx = std::clamp(idx, 0, size - 1);
            logger.debug("end drag {} {}", playlist->name, idx);

            PlaylistCore::MovePlaylist(playlist, idx);
            Refresh();
            Manager::SetShouldReload();
        };
        cell->onClick = [this, playlist]() {
            if (Manager::IsRangeSelecting()) {
                Manager::RangeSelectPlaylist(playlist);
                Refresh();
                if (MainMenu::InstanceCreated())
                    PlaylistInfo::GetInstance()->Refresh();
            } else if (Manager::IsSelectingPlaylists()) {
                Manager::TogglePlaylistSelection(playlist);
                Refresh();
                if (MainMenu::InstanceCreated())
                    PlaylistInfo::GetInstance()->Refresh();
            } else
                Manager::SelectPlaylist(playlist);
        };
    }
    for (int i = usedCells; i < gridCells.size(); i++)
        gridCells[i]->gameObject->active = false;
    addCell->gameObject->active = showAdd;
    addCell->SetAsLastSibling();
    fakeCell->SetAsLastSibling();

    if (grid->isActiveAndEnabled)
        grid->StartCoroutine(grid->DelayedSetDirty(grid->rectTransform));
}

void PlaylistGrid::addClicked() {
    Manager::BeginAddition();
}

int PlaylistGrid::GetIndexForPos(UnityEngine::Vector3 pos) {
    if (!grid)
        return 0;
    pos = calcOffset(pos, grid->rectTransform->rect);
    auto size = grid->rectTransform->sizeDelta;
    auto cols = calcParts(size.x);
    auto rows = calcParts(size.y);
    int col = calcClosePart(pos.x, cols - 1);
    int row = calcClosePart(pos.y, rows - 1);
    // pos y goes up, grid goes down
    row = rows - row - 1;
    return col + row * cols;
}

GridCell* PlaylistGrid::GetCell(StringW name, UnityEngine::Sprite* image) {
    int idx = usedCells++;
    if (idx < gridCells.size()) {
        auto ret = gridCells[idx];
        ret->SetData(name, image);
        ret->gameObject->active = true;
        return ret;
    }
    auto ret = GridCell::Create(grid->rectTransform, name, image);
    gridCells->Add(ret);
    return ret;
}
