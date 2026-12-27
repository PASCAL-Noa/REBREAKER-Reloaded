#pragma once

#include "Scenes/GameScene.h"
#include "Editor/LevelData.h"
#include "Editor/CustomThemeLibrary.h"
#include "Story/Zone1EnvironmentRenderer.h"
#include "Story/Zone1Act3EncounterManager.h"
#include <vector>
#include <string>
#include <memory>
#include <optional>

enum class EditorTool : uint8_t
{
    Paint = 0,
    Eraser = 1,
    Select = 2
};

enum class EditorTab : uint8_t
{
    Inspector = 0,
    Procedural = 1,
    ThemeLighting = 2,
    EventQueue = 3,
    Gamerules = 4
};

enum class EditorTextModalMode : uint8_t
{
    None = 0,
    SaveLevelAs = 1,
    NewTheme = 2,
    RenameTheme = 3
};

class EditorScene : public GameScene
{
public:
    EditorScene();
    explicit EditorScene(std::string editLevelId, bool returnToRobostock = false);
    ~EditorScene() override = default;

    void OnInit(GameContext& context) override;
    void OnUpdate(float dt, GameContext& context) override;
    void OnRender(GameContext& context) override;
    void OnDestroy(GameContext& context) override;

    // Safety and lifecycle hooks
    [[nodiscard]] bool IsGameOver() const override;
    [[nodiscard]] bool IsLevelCleared() const override;
    void OnGameOverEnter() override;
    void OnGameOverExit() override;
    void OnVictoryEnter() override;
    void OnVictoryExit() override;
    void FullReset() override;
    void OnReplayRequested() override;
    void LoadLevel(int levelIndex, bool preserveStats = false) override;
    void StartLevelTransition() override;
    void CompleteLevelTransition() override;
    void RestorePostUltimateMusic() override;
    [[nodiscard]] bool HasNextLevel() const override { return false; }
    [[nodiscard]] uint32_t GetPostProcessShader() const override { return m_isPlaytesting ? m_shaderId : 0; }

    // Playtest Mode Controls
    void StartPlaytesting(GameContext& context);
    void StopPlaytesting(GameContext& context);
    [[nodiscard]] bool IsPlaytesting() const noexcept { return m_isPlaytesting; }

    // Editor Actions
    void PushUndo();
    void Undo();
    void SetTool(EditorTool tool);
    void SetSelectedTile(EditorTileType tile);
    void SaveLevel(GameContext& context);
    void SaveLevelAs(GameContext& context);
    void OpenLoadLevelModal(GameContext& context);
    void GenerateProceduralLevel();

    // Event Queue Drag & Drop / Trash
    void ClearEventQueue();
    void DeleteEvent(size_t index);

protected:
    bool RenderCustomArenaBackground(GameContext& context, const Color& bgColor, const Vector2f& camPos, const Vector2f& paddlePos) override;
    void RenderCustomLights(GameContext& context, const Vector2f& camPos, const Vector2f& paddlePos) const override;
    void RenderSceneSpecificHUD(GameContext& context) override;
    void HandleBrickCollision(Entity entity, Entity ballEntity = NULL_ENTITY, bool isLaser = false, bool isExplosion = false, int damage = 1) override;
    void OnPaddleShattered(GameContext& context) override;
    void OnLifeLost(GameContext& context) override;
    void OnStormStrikePath(const std::vector<Vector2f>& nodes, float strikeRadius, int damage) override;
    void OnAreaDamagePulse(const Vector2f& center, float radius, int damage, bool continuous = false) override;

private:
    struct EditorGridLayout
    {
        float CanvasMinX = 0.0f;
        float CanvasMaxX = 0.0f;
        float CanvasMinY = 0.0f;
        float CanvasMaxY = 0.0f;
        float PageBarHeight = 64.0f;
        float GridMinX = 0.0f;
        float GridMinY = 0.0f;
        float BrickW = 80.0f;
        float BrickH = 34.0f;
        float PadX = 6.0f;
        float PadY = 8.0f;
        float StepX = 86.0f;
        float StepY = 42.0f;

        [[nodiscard]] Vector2f GetCellCenter(int col, int row) const
        {
            return Vector2f{
                GridMinX + BrickW * 0.5f + static_cast<float>(col) * StepX,
                GridMinY + BrickH * 0.5f + static_cast<float>(row) * StepY
            };
        }
    };

    [[nodiscard]] EditorGridLayout ComputeGridLayout(const Vector2f& viewSize) const;
    [[nodiscard]] std::optional<size_t> FindNextPlayablePage(size_t startIndex) const;
    void RebuildPlayfieldFromGrid(GameContext& context);
    void RebuildPlayfieldFromPage(size_t pageIdx, GameContext& context, bool withDescent = true);
    void ApplyEditorThemeToPlaytest();
    void ExitEditor(GameContext& context);

    void HandleEditorInput(GameContext& context);
    void RenderEditorUI(GameContext& context);
    void RenderToolbar(GameContext& context);
    void RenderPalette(GameContext& context);
    void RenderTabsAndPanels(GameContext& context);
    void RenderInspectorTab(GameContext& context, const Vector2f& panelCenter, float sideWidth, float toolbarH, float halfH, const Vector2f& worldMouse);
    bool HandleInspectorTabInput(GameContext& context, const Vector2f& panelCenter, float sideWidth, float toolbarH, float halfH, const Vector2f& worldMouse, bool leftClick);
    void RenderThemeTab(GameContext& context, const Vector2f& panelCenter, float sideWidth, float toolbarH, float halfH, const Vector2f& worldMouse);
    bool HandleThemeTabInput(GameContext& context, const Vector2f& panelCenter, float sideWidth, float toolbarH, float halfH, const Vector2f& worldMouse, bool leftClick);
    void RenderEventQueueTab(GameContext& context, const Vector2f& panelCenter, float sideWidth, float toolbarH, float halfH, const Vector2f& worldMouse);
    bool HandleEventQueueTabInput(GameContext& context, const Vector2f& panelCenter, float sideWidth, float toolbarH, float halfH, const Vector2f& worldMouse, bool leftClick);
    void RenderPageBar(GameContext& context, const EditorGridLayout& layout, const Vector2f& worldMouse);
    bool HandlePageBarInput(const EditorGridLayout& layout, const Vector2f& worldMouse, bool leftClick, GameContext& context);
    void RenderEventTrashBin(GameContext& context, const Vector2f& trashPos, const Vector2f& trashSize);
    void RenderGrid(GameContext& context);
    void RenderDefeatModal(GameContext& context);
    void HandleDefeatModalInput(GameContext& context);
    void OpenSaveAsModal();
    void OpenThemeModal(EditorTextModalMode mode);
    void ConfirmTextModal(GameContext& context);
    void RenderTextModal(GameContext& context);
    void HandleTextModalInput(GameContext& context);
    void RefreshLoadModalEntries();
    void ConfirmLoadLevelSelection(GameContext& context);
    void RenderLoadLevelModal(GameContext& context);
    void HandleLoadLevelModalInput(GameContext& context);
    void RenderPlaytestStopButton(GameContext& context);
    void ShowToast(const std::string& message, Color color = Color{110, 235, 165, 255}, float duration = 2.0f);
    void RenderBottomToast(GameContext& context);

    [[nodiscard]] EditorCellData GetInspectorTargetData() const;
    void ApplyInspectorTargetData(const EditorCellData& updated);
    void DrawTilePreview(GameContext& context, const EditorCellData& cell, const Vector2f& center, float w, float h) const;

    // Vector Icon Drawing Helpers
    void DrawIconPlay(GameContext& context, const Vector2f& pos, float size, Color color);
    void DrawIconStop(GameContext& context, const Vector2f& pos, float size, Color color);
    void DrawIconUndo(GameContext& context, const Vector2f& pos, float size, Color color);
    void DrawIconSelect(GameContext& context, const Vector2f& pos, float size, Color color);
    void DrawIconEraser(GameContext& context, const Vector2f& pos, float size, Color color);
    void DrawIconFloppy(GameContext& context, const Vector2f& pos, float size, Color color);
    void DrawIconFloppyPlus(GameContext& context, const Vector2f& pos, float size, Color color);
    void DrawIconFolderOpen(GameContext& context, const Vector2f& pos, float size, Color color);
    void DrawIconTrash(GameContext& context, const Vector2f& pos, float size, Color color);
    void DrawIconExit(GameContext& context, const Vector2f& pos, float size, Color color);
    void DrawChevron(GameContext& context, const Vector2f& pos, float size, bool pointsRight, Color color);
    [[nodiscard]] Color GetBrickColor(EditorTileType tile) const;

    // Turret Bricks & Downward Projectiles in Playtest (Campaign-fidelity)
    struct TriangleProjectile
    {
        Vector2f Position{0.0f, 0.0f};
        Vector2f Velocity{0.0f, 210.0f};
        float    Size = 16.0f;
        float    Damage = 34.0f;
        float    RotationDeg = 0.0f;
    };

    struct TurretBrick
    {
        Entity EntityId = NULL_ENTITY;
        float  ShootTimer = 3.5f;
        float  Cooldown = 3.2f;
        float  ProjectileSpeed = 210.0f;
        float  Damage = 34.0f;
        bool   Aimed = false;
        int    BaseHP = 3;
    };

    struct EditorPatrolDrone
    {
        Entity   EntityId = NULL_ENTITY;
        Vector2f LastPosition{0.0f, 0.0f};
        float    BaseX = 0.0f;
        float    Amplitude = 180.0f;
        float    Speed = 1.8f;
        float    Phase = 0.0f;
        int      SpawnMode = 1;
        int      SpawnZone = 0;
        int      SpecificMob = 0;
    };

    struct EditorOrbitalBumper
    {
        Vector2f Position{0.0f, 40.0f};
        Vector2f BasePosition{0.0f, 40.0f};
        float    Radius = 30.0f;
        float    BounceBoost = 1.12f;
        float    FlashTimer = 0.0f;
        float    HitCooldown = 0.0f;
        float    MoveAmpX = 110.0f;
        float    MoveSpeed = 1.6f;
        float    MovePhase = 0.0f;
        int      VisualSkin = 0;
        Color    Accent{85, 236, 255, 255};
    };

    void UpdateTurrets(float dt, GameContext& context);
    void RenderTurrets(GameContext& context);
    void ResetTurretsAndProjectiles();
    void UpdateCampaignEntities(float dt, GameContext& context);
    void RenderCampaignEntities(GameContext& context) const;

    void SyncEditorThemeMusic(GameContext& context);

    struct LoadableLevelItem
    {
        std::string Id;       // e.g. "RBK-0001" or "STAGE 01"
        std::string Name;     // Display name
        std::string FilePath; // Path on disk
        int PageCount = 1;
        int BrickCount = 0;
        bool IsCustomVault = true;
    };

    // Editor State
    LevelData           m_levelData;
    CustomThemeLibrary  m_themeLibrary;
    int                 m_selectedCustomThemeIdx = -1;
    EditorTool          m_tool = EditorTool::Paint;
    EditorTileType      m_selectedTile = EditorTileType::Light;
    int                 m_paletteCategory = 0; // 0 = BRICKS, 1 = MOBS
    float               m_bgTransitionTimer = 0.0f;
    EditorTab           m_activeTab = EditorTab::Inspector;
    bool                m_isPlaytesting = false;
    bool                m_environmentMusicMuted = false;
    bool                m_showDefeatModal = false;
    bool                m_leftPanelOpen = true;
    bool                m_rightPanelOpen = true;

    // Load Level Modal state
    bool                m_loadModalOpen = false;
    int                 m_loadModalScroll = 0;
    int                 m_loadModalSelected = 0;
    std::vector<LoadableLevelItem> m_loadableLevels;

    // Robostock & Reusable Text Modal state (Save Level / New Theme / Rename Theme)
    std::string         m_editingLevelId;
    bool                m_returnToRobostock = false;
    EditorTextModalMode m_textModalMode = EditorTextModalMode::None;
    std::string         m_textModalBuffer;
    std::string         m_textModalBadge;

    // Selected cell for Inspector
    bool            m_hasSelectedCell = false;
    int             m_selectedCol = 0;
    int             m_selectedRow = 0;
    float           m_paintSfxCooldown = 0.0f;

    // Multi-page & EventQueue Playtest tracking
    size_t          m_playtestPageIndex = 0;
    float           m_pageBannerTimer = 0.0f;
    float           m_playtestElapsed = 0.0f;
    size_t          m_nextQueuedEventIdx = 0;
    bool            m_initialEventTriggered = false;

    // Undo stack (stores full multi-page + event queue snapshots)
    std::vector<LevelData::Snapshot> m_undoStack;

    // Procedural Generator Settings
    int   m_procBrickCount = 44;
    float m_procDifficulty = 0.50f;
    int   m_procSymmetry = 1; // 0: None, 1: Horiz, 2: Vert, 3: Dual

    // Drag and Drop & Scroll for Event Queue
    int      m_draggedEventIdx = -1;
    Vector2f m_dragMousePos{0.0f, 0.0f};
    bool     m_isDraggingEvent = false;
    bool     m_trashCanHovered = false;
    int      m_eventQueueScroll = 0;

    // Turrets & Projectiles (paddle damage is unified in GameScene)
    std::vector<TurretBrick>        m_turretBricks;
    std::vector<TriangleProjectile> m_turretBullets;

    // Campaign / Mobile Entities & Thematic Environment Runtime
    Zone1EnvironmentRenderer         m_zone1Env;
    Zone1Act3EncounterManager        m_act3Encounter;
    std::vector<EditorPatrolDrone>   m_patrolDrones;
    std::vector<EditorOrbitalBumper> m_orbitalBumpers;
    std::array<uint32_t, 4>          m_droneFrames{};
    uint32_t                         m_droneTexId = 0;
    uint32_t                         m_plasmaCellTexId = 0;
    uint32_t                         m_bumperTexId = 0;
    uint32_t                         m_bumperHexTexId = 0;
    uint32_t                         m_skirmisherTexId = 0;
    uint32_t                         m_dasherTexId = 0;
    uint32_t                         m_deflectorTexId = 0;
    uint32_t                         m_bumperSfxId = 0;

    // Subtle transient bottom toast (only for explicit user actions like Save/Undo)
    std::string m_toastMessage;
    float       m_toastTimer = 0.0f;
    Color       m_toastColor{110, 235, 165, 255};
    std::string m_currentSavePath = "Resources/levels/custom_level.txt";

    // Audio & Visual Assets
    uint32_t m_fontId = 0;
    uint32_t m_clickSfxId = 0;
    uint32_t m_switchSfxId = 0;
    uint32_t m_shootSfxId = 0;
    uint32_t m_hitSfxId = 0;
    uint32_t m_bossLaserSfxId = 0;
    float    m_pulseTimer = 0.0f;

    // Persistent Gamepad Virtual Cursor & Console OSK state
    Vector2f m_virtualCursorPos{960.0f, 540.0f};
    bool     m_virtualCursorInitialized = false;
    bool     m_usingGamepadCursor = false;
    int      m_oskRow = 1;
    int      m_oskCol = 0;
};
