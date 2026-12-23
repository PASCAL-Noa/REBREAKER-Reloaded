/**
 * @file GameContext.h
 * @brief Non-owning service locator bundle passed into scenes and systems each frame.
 */
#pragma once

class   InputManager;
class   Renderer;
class   ResourceManager;
class   SceneManager;
class   AudioMixer;
class   EventDispatcher;
struct  GameData;
class   GameRules;
class   Timer;

/**
 * @struct GameContext
 * @ingroup EngineCore
 * @brief Aggregates references to all core engine subsystems for dependency injection into @ref Scene and @ref System instances.
 */
struct GameContext
{
    InputManager&       Input;     ///< Keyboard, mouse, text, and gamepad input state.
    Renderer&           Render;    ///< 2D renderer, camera, lighting, and post-processing pipeline.
    ResourceManager&    Resources; ///< Synchronous and asynchronous asset cache.
    GameData&           Data;      ///< Shared lightweight runtime telemetry (score, lives, FPS).
    SceneManager&       Scenes;    ///< Active scene controller and transition manager.
    AudioMixer&         Audio;     ///< Multi-bus SFX and streaming music mixer.
    EventDispatcher&    Events;    ///< Decoupled publish/subscribe event bus.
    GameRules&          Rules;     ///< Toggleable runtime graphics, gameplay, and debug flags.
    Timer&              Time;      ///< Frame delta-time and FPS tracker.
};
