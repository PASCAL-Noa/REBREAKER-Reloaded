# Getting Started with RebreakerEngine {#getting_started}

This guide walks you through RebreakerEngine's core architecture and shows how to bootstrap a standalone C++20 2D application (window, resource loading, ECS entity, and input handling) in **under 50 lines of code**.

---

## 1. Engine Architecture Overview

RebreakerEngine follows a data-oriented, scene-scoped architecture with strict separation between engine primitives and game logic:

```text
+-------------------------------------------------------------------+
|                        Application Loop                           |
|  Timer -> ResourceManager::ProcessPendingUploads -> AudioMixer    |
|        -> InputManager::Update -> Window::PollEvents              |
|        -> SceneManager::Update -> Renderer::Begin/EndDraw         |
+-------------------------------------------------------------------+
         |                       |                       |
         v                       v                       v
  +--------------+      +-----------------+      +---------------+
  | SceneManager |      | EventDispatcher |      |   Renderer    |
  | (Scene Stack |      | (Type-Safe Bus  |      | (Offscreen RT |
  | + Transitions|      | + ScopedSub)    |      | + 2D Lighting |
  +--------------+      +-----------------+      | + PostProcess)|
         |                                       +---------------+
         v
  +---------------------------------------------------------------+
  |                      Active Scene                             |
  |  Registry (Generational Entities + Paged SparseSet<T> Pools)  |
  |  CommandBuffer (Safe Deferred Spawn / Destroy / Mutate)       |
  |  SystemManager -> Physics / Animator / Tween / Audio / Render |
  +---------------------------------------------------------------+
```

### Core Subsystems

1. **ECS (`Registry`, `SparseSet<T>`, `CommandBuffer`, `SystemManager`)**
   - Entities are 32-bit generational handles (`20-bit index + 12-bit version`). Stale handles are rejected automatically by `Registry::IsAlive()`.
   - Each component type is stored in its own lazily paged `SparseSet<T>` for O(1) lookup and contiguous memory iteration via `Registry::View<Ts...>()`.
   - Call `Registry::DestroyEntityDeferred()` inside iteration callbacks and flush mutations once per frame with `Registry::ProcessDeferredCommands()`.

2. **Decoupled Events (`EventDispatcher` & `ScopedSubscription`)**
   - Custom events inherit from `Event` and are dispatched synchronously via `EventDispatcher::Publish(MyEvent{...})`.
   - Store the `ScopedSubscription` returned by `EventDispatcher::SubscribeScoped<MyEvent>(...)` as a member variable so listeners unsubscribe automatically when destroyed.

3. **Scene Lifecycle (`Scene` & `SceneManager`)**
   - Subclass `Scene` and override `OnInit`, `OnUpdate`, `OnRender`, and `OnDestroy`.
   - Trigger smooth screen wipes (`FadeBlack`, `CrossFade`, `IrisWipe`, `CurtainWipe`, `StaticSnow`) with `SceneManager::LoadSceneWithTransition<NextScene>(...)`.

4. **Asset Pipeline (`ResourceManager`)**
   - `LoadResource(path)` loads textures, shaders, fonts, audio buffers, and text synchronously and caches them by deterministic 32-bit hash ID.
   - `LoadResourceAsync(path, callback)` decodes files on the internal `ThreadPool`; call `ProcessPendingUploads()` each frame on the main thread to upload textures/shaders to OpenGL.

5. **2D Rendering & Lighting (`Renderer` & `RenderSystem`)**
   - All drawing renders into a letterboxed offscreen `sf::RenderTexture`, then composites to the OS `Window` with an optional post-processing fragment shader (`PostProcessParams`).
   - Wrap world light draws in `BeginLightingPass(ambient)` / `DrawPointLight(...)` / `EndLightingPass()` for multiplicative 2D dynamic lighting.

6. **Audio (`AudioMixer`)**
   - Manages independent Master, SFX, and Music volume buses, pooled SFX with stereo panning/pitch, seamless music crossfades (`FadeToMusic`), automatic ducking, a real-time 2-pole low-pass Edit Mode filter, and temporal pitch glides.

---

## 2. Minimal Application in Under 50 Lines

Create a `CMakeLists.txt` linking `RebreakerEngine::Engine`:

```cmake
cmake_minimum_required(VERSION 3.28)
project(MyFirstGame LANGUAGES CXX)

find_package(RebreakerEngine REQUIRED)

add_executable(MyFirstGame main.cpp)
target_link_libraries(MyFirstGame PRIVATE RebreakerEngine::Engine)
```

Then write `main.cpp` — creating a window, loading a texture, spawning an ECS entity with `Transform2D` + `SpriteComponent`, and moving it with keyboard input:

```cpp
#include "Core/InputManager.h"
#include "Core/Timer.h"
#include "ECS/Components/Camera2D.h"
#include "ECS/Components/SpriteComponent.h"
#include "ECS/Components/Transform2D.h"
#include "ECS/Registry.hpp"
#include "ECS/Systems/RenderSystem.h"
#include "Graphics/Renderer.h"
#include "Resources/ResourceManager.h"
#include "System/Window.h"

int main()
{
    Window window(WindowConfig{1280, 720, "My RebreakerEngine Game", WindowMode::Windowed, 120, true});
    ResourceManager resources;
    Renderer renderer(window, resources);
    InputManager input;
    Timer timer(120);

    Registry registry;
    RenderSystem renderSystem(registry, renderer);

    // 1. Spawn a 2D camera
    Entity camera = registry.CreateEntity();
    registry.AddComponent<Camera2D>(camera, Camera2D{{0.0f, 0.0f}, 1.0f, 0.0f});

    // 2. Load a texture (falls back to built-in checkerboard if missing) and spawn a sprite entity
    uint32_t texId = resources.LoadResource("assets/player.png");
    Entity player = registry.CreateEntity();
    registry.AddComponent<Transform2D>(player, Transform2D{{0.0f, 0.0f}, 0.0f, {1.0f, 1.0f}});
    registry.AddComponent<SpriteComponent>(player, SpriteComponent{texId, Colors::Cyan, 1});

    // 3. Main loop: input -> update -> render
    while (window.IsOpen())
    {
        timer.Update();
        const float dt = timer.GetDeltaTime();
        resources.ProcessPendingUploads();

        input.Update();
        if (!window.PollEvents(input, &renderer) || input.IsKeyPress(KeyCode::Escape)) break;

        auto& pos = registry.GetComponent<Transform2D>(player).Position;
        if (input.IsKeyDown(KeyCode::Left)  || input.IsKeyDown(KeyCode::A)) pos.X -= 400.0f * dt;
        if (input.IsKeyDown(KeyCode::Right) || input.IsKeyDown(KeyCode::D)) pos.X += 400.0f * dt;

        renderer.BeginDraw(Color{16, 20, 32, 255});
        renderSystem.OnUpdate(dt);
        renderSystem.OnRender();
        renderer.EndDraw();
    }
    return 0;
}
```

---

## 3. Recommended Next Steps

- **Use `Scene` & `SceneManager`:** Organize menus, levels, and overlays as independent `Scene` subclasses with animated transitions.
- **Add Physics & Collisions:** Register `PhysicsSystem(m_registry, context.Events)` in `m_systemManager`, attach `RigidBody` + `BoxCollider` / `CircleCollider`, and subscribe to `CollisionEvent` via `EventDispatcher::SubscribeScoped<CollisionEvent>`.
- **Add Audio & Juice:** Call `AudioMixer::PlaySfx()` / `FadeToMusic()` and attach procedural animations with `TweenEffects::Shake()` or `TweenComponent::AddTween()`.
- **Check the Standalone Sample:** Inspect `Samples/HelloEngine/` in this repository for a verified headless CMake consumer project.
