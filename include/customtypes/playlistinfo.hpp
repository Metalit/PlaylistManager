#pragma once

#include "HMUI/IconSegmentedControl.hpp"
#include "HMUI/ImageView.hpp"
#include "HMUI/InputFieldView.hpp"
#include "HMUI/ModalView.hpp"
#include "HMUI/TextPageScrollView.hpp"
#include "HMUI/ViewController.hpp"
#include "UnityEngine/GameObject.hpp"
#include "UnityEngine/UI/Button.hpp"
#include "UnityEngine/UI/GridLayoutGroup.hpp"
#include "custom-types/shared/macros.hpp"

DECLARE_CLASS_CODEGEN(PlaylistManager, PlaylistInfo, HMUI::ViewController) {
    DECLARE_DEFAULT_CTOR();

    DECLARE_INSTANCE_METHOD(void, OnEnable);
    DECLARE_INSTANCE_METHOD(void, OnDisable);
    DECLARE_INSTANCE_METHOD(void, SetupFields);
    DECLARE_OVERRIDE_METHOD_MATCH(
        void, DidActivate, &HMUI::ViewController::DidActivate, bool firstActivation, bool addedToHierarchy, bool screenSystemEnabling
    );
    DECLARE_INSTANCE_METHOD(void, PostParse);
    DECLARE_INSTANCE_METHOD(void, OnDestroy);
    DECLARE_STATIC_METHOD(PlaylistInfo*, GetInstance);

    DECLARE_INSTANCE_METHOD(void, Refresh);
    DECLARE_INSTANCE_METHOD(void, RefreshProcessing);
    DECLARE_INSTANCE_METHOD(void, RefreshImages);
    DECLARE_INSTANCE_METHOD(void, UpdateImageButtons);
    DECLARE_INSTANCE_METHOD(void, UpdateInfoLayout);
    DECLARE_INSTANCE_METHOD(void, UpdateKeyboardOffsets);
    DECLARE_INSTANCE_METHOD(void, OpenCoverModal);
    DECLARE_INSTANCE_METHOD(void, OpenDeleteModal);
    DECLARE_INSTANCE_METHOD(void, OpenConfirmModal, int action);

    DECLARE_INSTANCE_FIELD(ListW<HMUI::IconSegmentedControl::DataItem*>, editButtonData);
    DECLARE_INSTANCE_FIELD(ListW<HMUI::IconSegmentedControl::DataItem*>, creationButtonData);

    DECLARE_INSTANCE_FIELD(UnityEngine::UI::Button*, dummyButton);
    DECLARE_INSTANCE_FIELD(HMUI::ImageView*, dummyImage);
    DECLARE_INSTANCE_FIELD(UnityEngine::GameObject*, infoHeader);
    DECLARE_INSTANCE_FIELD(UnityEngine::GameObject*, descriptionBox);
    DECLARE_INSTANCE_FIELD(UnityEngine::GameObject*, selectionTools);
    DECLARE_INSTANCE_FIELD(TMPro::TextMeshProUGUI*, selectionText);
    DECLARE_INSTANCE_FIELD(UnityEngine::UI::Button*, selectButton);
    DECLARE_INSTANCE_FIELD(UnityEngine::UI::Button*, rangeButton);
    DECLARE_INSTANCE_FIELD(UnityEngine::UI::Button*, selectAllButton);
    DECLARE_INSTANCE_FIELD(UnityEngine::UI::Button*, deselectAllButton);
    DECLARE_INSTANCE_FIELD(HMUI::ImageView*, coverImage);
    DECLARE_INSTANCE_FIELD(HMUI::ScrollView*, infoScroll);
    DECLARE_INSTANCE_FIELD(TMPro::TextMeshProUGUI*, nameText);
    DECLARE_INSTANCE_FIELD(UnityEngine::GameObject*, namePlaceholder);
    DECLARE_INSTANCE_FIELD(TMPro::TextMeshProUGUI*, authorText);
    DECLARE_INSTANCE_FIELD(UnityEngine::GameObject*, authorPlaceholder);
    DECLARE_INSTANCE_FIELD(HMUI::TextPageScrollView*, descriptionText);
    DECLARE_INSTANCE_FIELD(HMUI::IconSegmentedControl*, creationIconControl);
    DECLARE_INSTANCE_FIELD(HMUI::IconSegmentedControl*, editIconControl);
    DECLARE_INSTANCE_FIELD(HMUI::ModalView*, coverModal);
    DECLARE_INSTANCE_FIELD(UnityEngine::Transform*, imageGrid);
    DECLARE_INSTANCE_FIELD(UnityEngine::UI::Button*, imageLeft);
    DECLARE_INSTANCE_FIELD(UnityEngine::UI::Button*, imageRight);
    DECLARE_INSTANCE_FIELD(HMUI::ModalView*, deleteModal);
    DECLARE_INSTANCE_FIELD(HMUI::ModalView*, confirmModal);
    DECLARE_INSTANCE_FIELD(TMPro::TextMeshProUGUI*, confirmActionText);
    DECLARE_INSTANCE_FIELD(HMUI::ModalView*, processingModal);
    DECLARE_INSTANCE_FIELD(HMUI::InputFieldView*, nameInput);
    DECLARE_INSTANCE_FIELD(HMUI::InputFieldView*, authorInput);
    DECLARE_INSTANCE_FIELD(UnityEngine::GameObject*, syncText);
    DECLARE_INSTANCE_FIELD(UnityEngine::GameObject*, downloadText);

    DECLARE_INSTANCE_METHOD(void, coverClicked);
    DECLARE_INSTANCE_METHOD(void, nameTyped, StringW value);
    DECLARE_INSTANCE_METHOD(void, authorTyped, StringW value);
    DECLARE_INSTANCE_METHOD(void, creationIconClicked, HMUI::SegmentedControl*, int index);
    DECLARE_INSTANCE_METHOD(void, editIconClicked, HMUI::SegmentedControl*, int index);
    DECLARE_INSTANCE_METHOD(void, imageClicked, int index);
    DECLARE_INSTANCE_METHOD(void, imageLeftClicked);
    DECLARE_INSTANCE_METHOD(void, imageRightClicked);
    DECLARE_INSTANCE_METHOD(void, modalYesClicked);
    DECLARE_INSTANCE_METHOD(void, deletePlaylistClicked);
    DECLARE_INSTANCE_METHOD(void, deleteSongsClicked);
    DECLARE_INSTANCE_METHOD(void, deleteSongsAndPlaylistClicked);
    DECLARE_INSTANCE_METHOD(void, selectClicked);
    DECLARE_INSTANCE_METHOD(void, rangeClicked);
    DECLARE_INSTANCE_METHOD(void, selectAllClicked);
    DECLARE_INSTANCE_METHOD(void, deselectAllClicked);

    DECLARE_INSTANCE_FIELD(int, imageCount);
    DECLARE_INSTANCE_FIELD_DEFAULT(int, imagePage, 0);
    // reset, cancel, delete, clear highlights, clear undownloaded, clear sync,
    // delete playlist, delete songs in playlist, delete songs and playlist
    DECLARE_INSTANCE_FIELD_DEFAULT(int, confirmModalAction, 0);

   private:
    static inline PlaylistInfo* instance;
};
