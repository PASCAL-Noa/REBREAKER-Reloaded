find_package(doctest CONFIG REQUIRED)

file(GLOB_RECURSE TEST_SOURCES CONFIGURE_DEPENDS "source/*.cpp")

add_executable(RebreakerTests 
    ${TEST_SOURCES} 
    "${CMAKE_SOURCE_DIR}/Game/source/RogueliteDraft.cpp"
    "${CMAKE_SOURCE_DIR}/Game/source/ProceduralEndlessGenerator.cpp"
    "${CMAKE_SOURCE_DIR}/Game/source/BrickFactory.cpp"
    "${CMAKE_SOURCE_DIR}/Game/source/LevelManager.cpp"
    "${CMAKE_SOURCE_DIR}/Game/source/LeaderboardManager.cpp"
    "${CMAKE_SOURCE_DIR}/Game/source/PlaylistManager.cpp"
    "${CMAKE_SOURCE_DIR}/Game/source/ProfileGarageState.cpp"
    "${CMAKE_SOURCE_DIR}/Game/source/ProfileGarageLayout.cpp"
    "${CMAKE_SOURCE_DIR}/Game/source/ProfileGarageInput.cpp"
    "${CMAKE_SOURCE_DIR}/Game/source/IntroSequenceState.cpp"
    "${CMAKE_SOURCE_DIR}/Game/source/SaveIndicatorOverlay.cpp"
    "${CMAKE_SOURCE_DIR}/Game/source/ScoreManager.cpp"
    "${CMAKE_SOURCE_DIR}/Game/source/StoryCampaignManager.cpp"
    "${CMAKE_SOURCE_DIR}/Game/source/StoryResultsState.cpp"
    "${CMAKE_SOURCE_DIR}/Game/source/Story/Boss/BossStateMachine.cpp"
    "${CMAKE_SOURCE_DIR}/Game/source/Story/Boss/BossArchetypes.cpp"
    "${CMAKE_SOURCE_DIR}/Game/source/Story/Boss/PlasmaBossArena.cpp"
    "${CMAKE_SOURCE_DIR}/Game/source/Story/Boss/PlasmaBossArenaRender.cpp"
    "${CMAKE_SOURCE_DIR}/Game/source/Story/CampaignLevelConverter.cpp"
    "${CMAKE_SOURCE_DIR}/Game/source/Story/Zone1Act3EncounterManager.cpp"
    "${CMAKE_SOURCE_DIR}/Game/source/UI/PostMatchSummaryState.cpp"
    "${CMAKE_SOURCE_DIR}/Game/source/UI/GameplayHudFrame.cpp"
    "${CMAKE_SOURCE_DIR}/Game/source/ECS/BallSystem.cpp"
    "${CMAKE_SOURCE_DIR}/Game/source/ECS/PaddleSystem.cpp"
    "${CMAKE_SOURCE_DIR}/Game/source/ECS/PowerUpSystem.cpp"
    "${CMAKE_SOURCE_DIR}/Game/source/ECS/DynamicEventSystem.cpp"
    "${CMAKE_SOURCE_DIR}/Game/source/ECS/GameFeelSystem.cpp"
    "${CMAKE_SOURCE_DIR}/Game/source/Core/AchievementManager.cpp"
    "${CMAKE_SOURCE_DIR}/Game/source/Core/ProfileManager.cpp"
    "${CMAKE_SOURCE_DIR}/Game/source/Core/LoreManager.cpp"
    "${CMAKE_SOURCE_DIR}/Game/source/PowerUps/PowerUpConfig.cpp"
    "${CMAKE_SOURCE_DIR}/Game/source/Graphics/CosmeticRenderer.cpp"
)

target_include_directories(RebreakerTests PRIVATE "${CMAKE_SOURCE_DIR}/Game/include")

target_link_libraries(RebreakerTests PRIVATE
    doctest::doctest
    Engine
    Audio
    Core
)

add_test(NAME UnitTests COMMAND RebreakerTests)
set_tests_properties(UnitTests PROPERTIES WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")
