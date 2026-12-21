#pragma once

#include "Scenes/GameScene.h"
#include "Editor/LevelData.h"
#include "Editor/CustomLevelLibrary.h"
#include "Story/Zone1EnvironmentRenderer.h"
#include "Story/Zone1Act3EncounterManager.h"
#include <string>
#include <vector>
#include <optional>

class CustomLevelPlayScene : public GameScene
{
public:
    // Single level run (does NOT chain; returns to RobostockScene on completion)
    explicit CustomLevelPlayScene(std::string singleLevelId);

    // Special Playlist run (chains up to 10 levels in order; returns to RobostockScene on completion)
    CustomLevelPlayScene(std::vector<std::string> playlistLevelIds, std::string playlistName);

    ~CustomLevelPlayScene() override = default;

    void OnInit(GameContext& context) override;
    void OnUpdate(float dt, GameContext& context) override;
    void OnRender(GameContext& context) override;

    [[nodiscard]] bool IsGameOver() const override;
    [[nodiscard]] bool IsLevelCleared() const override;
    [[nodiscard]] bool HasNextLevel() const override;
    [[nodiscard]] int  GetCurrentLevel() const override { return static_cast<int>(m_currentSlot); }
    [[nodiscard]] int  GetLevelCount() const override { return static_cast<int>(m_levelIds.size()); }

    void LoadLevel(int levelIndex, bool preserveStats = false) override;
    void AdvanceToNextLevel() override;
    void OnVictoryEnter() override;
    void FullReset() override;
    void OnReplayRequested() override;
    void RestorePostUltimateMusic() override;

protected:
    bool RenderCustomArenaBackground(GameContext& context, const Color& bgColor, const Vector2f& camPos, const Vector2f& paddlePos) override;
    void RenderCustomLights(GameContext& context, const Vector2f& camPos, const Vector2f& paddlePos) const override;
    void RenderSceneWorldOverlay(GameContext& context) override;
    void RenderSceneSpecificHUD(GameContext& context) override;
    void PopulateHudFrameState(GameplayHudState& out) const override;
    void OnPaddleShattered(GameContext& context) override;
    void OnLifeLost(GameContext& context) override;
    void OnStormStrikePath(const std::vector<Vector2f>& nodes, float strikeRadius, int damage) override;
    void OnAreaDamagePulse(const Vector2f& center, float radius, int damage, bool continuous = false) override;

private:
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

    struct PatrolDrone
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

    struct OrbitalBumper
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

    void UpdateCampaignEntities(float dt, GameContext& context);
    void RenderCampaignEntities(GameContext& context) const;

    [[nodiscard]] std::optional<size_t> FindNextPlayablePage(size_t startIndex) const;
    void LoadSlotLevel(size_t slotIndex, GameContext& context, bool preserveStats);
    void RebuildPlayfieldFromPage(size_t pageIdx, GameContext& context, bool withDescent);
    void ApplyCustomTheme(GameContext& context);
    void ResetTurretsAndProjectiles();
    void UpdateTurrets(float dt, GameContext& context);
    void RenderTurrets(GameContext& context) const;
    void ReturnToRobostock(GameContext& context);

    CustomLevelLibrary              m_library;
    std::vector<std::string>        m_levelIds;
    std::string                     m_playlistName;
    bool                            m_isPlaylist = false;
    size_t                          m_currentSlot = 0;

    LevelData                       m_levelData;
    size_t                          m_activePageIndex = 0;
    float                           m_pageBannerTimer = 0.0f;

    // Scheduled EventQueue & Initial Event runtime
    float                           m_levelElapsed = 0.0f;
    size_t                          m_nextQueuedEventIdx = 0;
    bool                            m_initialEventTriggered = false;

    // Campaign-fidelity turrets
    std::vector<TurretBrick>        m_turretBricks;
    std::vector<TriangleProjectile> m_turretBullets;

    // Campaign / Mobile Entities & Thematic Environment Runtime
    Zone1EnvironmentRenderer        m_zone1Env;
    Zone1Act3EncounterManager       m_act3Encounter;
    std::vector<PatrolDrone>        m_patrolDrones;
    std::vector<OrbitalBumper>      m_orbitalBumpers;
    float                           m_animTime = 0.0f;
    std::array<uint32_t, 4>         m_droneFrames{};
    uint32_t                        m_droneTexId = 0;
    uint32_t                        m_plasmaCellTexId = 0;
    uint32_t                        m_bumperTexId = 0;
    uint32_t                        m_bumperHexTexId = 0;
    uint32_t                        m_bumperSfxId = 0;

    // Auto-return timer on Victory so completed runs return cleanly to Vault
    bool                            m_victoryReturnActive = false;
    float                           m_victoryReturnTimer = 0.0f;

    uint32_t                        m_bossLaserSfxId = 0;
};
