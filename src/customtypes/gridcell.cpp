#include "customtypes/gridcell.hpp"

#include "HMUI/Interactable.hpp"
#include "System/Single.hpp"
#include "UnityEngine/Time.hpp"
#include "UnityEngine/EventSystems/EventSystem.hpp"
#include "UnityEngine/EventSystems/PointerEventData.hpp"
#include "VRUIControls/ButtonState.hpp"
#include "VRUIControls/MouseButtonEventData.hpp"
#include "VRUIControls/MouseState.hpp"
#include "VRUIControls/VRInputModule.hpp"
#include "bsml/shared/BSML-Lite.hpp"
#include "bsml/shared/Helpers/getters.hpp"
#include "bsml/shared/Helpers/utilities.hpp"
#include "main.hpp"
#include "metacore/shared/game.hpp"

DEFINE_TYPE(PlaylistManager, GridCell);

using namespace PlaylistManager;

static constexpr UnityEngine::Color defaultColor = {1, 1, 1, 0};
static constexpr UnityEngine::Color highlightColor = {0.0, 0.75, 1, 1};
static constexpr UnityEngine::Color selectedColor = {1.0, 0.55, 0.0, 1};

void GridCell::SetDragging(bool value) {
    isDragging = value;
    transform->localScale = value ? UnityEngine::Vector3(1.05, 1.05, 1.05) : UnityEngine::Vector3(1, 1, 1);
    auto hinter = BSML::Helpers::GetHoverHintController();
    hinter->gameObject->active = !value;
    if (layout)
        layout->ignoreLayout = value;
    if (value)
        transform->SetAsLastSibling();
}

void GridCell::SetSelected(bool value) {
    selected = value;
    if (selectionImage)
        selectionImage->color = selected ? selectedColor : defaultColor;
}

bool GridCell::IsPosValid(UnityEngine::EventSystems::PointerEventData* eventData) {
    auto raycast = eventData->pointerCurrentRaycast;
    if (!raycast.isValid)
        return false;
    return raycast.screenPosition.x < System::Single::MaxValue || raycast.screenPosition.y < System::Single::MaxValue;
}

UnityEngine::Vector3 GridCell::GetPointerPos(UnityEngine::EventSystems::PointerEventData* eventData) {
    if (!canvas)
        canvas = GetComponentInParent<UnityEngine::Canvas*>();
    auto screenPos = eventData->pointerCurrentRaycast.screenPosition;
    auto pos = canvas->rootCanvas->transform->InverseTransformPoint({screenPos.x, screenPos.y, 0});
    pos.z = 0;
    return pos;
}

void GridCell::OnDisable() {
    if (isDragging)
        SetDragging(false);
    SetSelected(false);
}

void GridCell::OnInitializePotentialDrag(UnityEngine::EventSystems::PointerEventData* eventData) {
    // their drag threshold sucks so we do our own
    eventData->useDragThreshold = false;
    eventData->dragging = true;
    pointerGrab = UnityEngine::Vector3::op_Subtraction(transform->localPosition, GetPointerPos(eventData));
}

void GridCell::OnDrag(UnityEngine::EventSystems::PointerEventData* eventData) {
    if (!IsPosValid(eventData))
        return;
    auto pos = GetPointerPos(eventData);
    if (!isDragging) {
        auto diff = UnityEngine::Vector3::op_Addition(pos, pointerGrab);
        float dist = UnityEngine::Vector3::op_Subtraction(diff, transform->localPosition).sqrMagnitude;
        if (dist > threshold)
            SetDragging(true);
    }
    if (isDragging) {
        transform->localPosition = UnityEngine::Vector3::op_Addition(pos, pointerGrab);
        hoverHint->OnPointerEnter(nullptr);
        if (onDrag)
            onDrag();
    }
}

void GridCell::OnEndDrag(UnityEngine::EventSystems::PointerEventData* eventData) {
    bool wasDragging = isDragging;
    if (isDragging)
        SetDragging(false);
    if (wasDragging) {
        if (onEndDrag)
            onEndDrag();
    } else {
        auto now = UnityEngine::Time::get_unscaledTime();
        if (onDoubleClick && now - lastClickTime < 0.35f) {
            lastClickTime = -10;
            onDoubleClick();
        } else {
            lastClickTime = now;
            if (onClick)
                onClick();
        }
    }
}

void GridCell::OnPointerEnter(UnityEngine::EventSystems::PointerEventData* eventData) {
    selectionImage->color = selected ? selectedColor : highlightColor;
    if (eventData->pointerDrag)
        eventData->pointerPress = gameObject;
}

void GridCell::OnPointerExit(UnityEngine::EventSystems::PointerEventData* eventData) {
    selectionImage->color = selected ? selectedColor : defaultColor;
}

void GridCell::SetData(StringW hover, UnityEngine::Sprite* sprite) {
    spriteImage->sprite = sprite;
    hoverHint->text = hover;
    lastClickTime = -10;
    SetSelected(false);
}

GridCell* GridCell::Create(UnityEngine::Transform* parent, StringW hover, UnityEngine::Sprite* sprite) {
    auto playlistImage = BSML::Lite::CreateImage(parent, sprite, {}, {14, 14});
    playlistImage->material = MetaCore::Game::GetCurvedCornersMaterial();
    playlistImage->name = "PlaylistManagerPlaylistImage";

    auto image = BSML::Lite::CreateImage(playlistImage, BSML::Utilities::FindSpriteCached("ArtworkSmallGlow"), {}, {21.0f, 21.0f});
    image->name = "PlaylistManagerGridCell";
    image->color = defaultColor;
    image->m_RaycastTarget = false;

    auto ret = playlistImage->gameObject->AddComponent<GridCell*>();
    ret->selectionImage = image;
    ret->spriteImage = playlistImage;
    ret->layout = playlistImage->GetComponent<UnityEngine::UI::LayoutElement*>();
    ret->hoverHint = playlistImage->gameObject->AddComponent<HMUI::HoverHint*>();
    ret->hoverHint->_hoverHintController = BSML::Helpers::GetHoverHintController();
    ret->hoverHint->text = hover;
    playlistImage->gameObject->AddComponent<HMUI::Interactable*>();
    return ret;
}
