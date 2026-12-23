/**
 * @file Scene.h
 * @brief Abstract base class for game states/levels managed by @ref SceneManager.
 */
#pragma once
#include "ECS/Registry.hpp"
#include "ECS/SystemManager.hpp"
#include "Data/Color.h"
#include "Data/PostProcessParams.h"

struct GameContext;

/**
 * @class Scene
 * @ingroup EngineCore
 * @brief Owns an isolated ECS @ref Registry and @ref SystemManager and defines lifecycle hooks invoked by @ref SceneManager.
 *
 * Derive from @ref Scene to implement menus, levels, editors, or cutscenes:
 * @code{.cpp}
 * class MyScene : public Scene {
 * public:
 *     void OnInit(GameContext& ctx) override { ... }
 *     void OnUpdate(float dt, GameContext& ctx) override { ... }
 *     void OnRender(GameContext& ctx) override { ... }
 *     void OnDestroy(GameContext& ctx) override { ... }
 * };
 * @endcode
 */
class Scene
{
public:
    /// @brief Default constructor.
    Scene() = default;
    /// @brief Virtual destructor.
    virtual ~Scene() = default;

    /** @brief Called once when the scene becomes active. @param context Shared engine services. */
    virtual void                    OnInit(GameContext& context) { (void)context; }
    /** @brief Called once per frame to advance simulation and input handling. @param dt Frame delta time in seconds. @param context Shared engine services. */
    virtual void                    OnUpdate(float dt, GameContext& context) { (void)dt; (void)context; }
    /** @brief Called once per frame between @ref Renderer::BeginDraw and @ref Renderer::EndDraw. @param context Shared engine services. */
    virtual void                    OnRender(GameContext& context) { (void)context; }
    /** @brief Called once before the scene is destroyed or replaced. @param context Shared engine services. */
    virtual void                    OnDestroy(GameContext& context) { (void)context; }
    /** @brief Returns an optional fullscreen post-processing shader handle (`0` = none). @return Shader resource ID. */
    [[nodiscard]] virtual uint32_t  GetPostProcessShader() const { return 0; }
    /** @brief Returns uniform parameters forwarded to the scene's post-processing shader. @return Post-process parameter struct. */
    [[nodiscard]] virtual PostProcessParams GetPostProcessParams() const { return PostProcessParams{}; }
    /** @brief Returns the background clear color for @ref Renderer::BeginDraw. @return Clear color. */
    [[nodiscard]] virtual Color     GetClearColor() const { return Colors::Black; }

protected:
    Registry        m_registry;      ///< Scene-local ECS entity and component registry.
    SystemManager   m_systemManager; ///< Scene-local ordered ECS system container.
};
