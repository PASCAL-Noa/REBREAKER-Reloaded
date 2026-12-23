#include "AudioMixer.h"
#include "Core/GameRules.h"
#include "Core/Scene.h"
#include "Core/Timer.h"
#include "Data/Color.h"
#include "ECS/Components/Transform2D.h"
#include "ECS/Registry.hpp"
#include "Events/EventDispatcher.h"
#include "Resources/ResourceManager.h"

#include <cmath>
#include <iostream>

struct PingEvent : public Event
{
    int Value = 0;
    explicit PingEvent(int v) : Value(v) {}
};

int main()
{
    // 1. Verify Core + Audio + Engine standalone primitives
    ResourceManager resources;
    AudioMixer audio(resources);
    audio.SetMasterVolume(75.0f);

    GameRules rules;
    Timer timer;
    timer.Update();

    // 2. Verify ECS Registry & Transform2D
    Registry registry;
    Entity entity = registry.CreateEntity();
    registry.AddComponent<Transform2D>(entity, Transform2D{Vector2f{100.0f, 200.0f}, 0.0f, Vector2f{1.0f, 1.0f}});

    auto& transform = registry.GetComponent<Transform2D>(entity);
    transform.Position.X += 42.0f;

    // 3. Verify EventDispatcher
    EventDispatcher events;
    int received = 0;
    auto sub = events.SubscribeScoped<PingEvent>([&received](const PingEvent& e) {
        received = e.Value;
    });
    events.Publish(PingEvent{114});

    // 4. Verify Engine Color & Scene base class
    Scene baseScene;
    const Color clearColor = baseScene.GetClearColor();

    if (std::abs(transform.Position.X - 142.0f) > 0.001f || received != 114 || clearColor.a != 255)
    {
        std::cerr << "[HelloEngine] Verification failed!\n";
        return 1;
    }

    (void)rules;
    std::cout << "[HelloEngine] Standalone RebreakerEngine SDK verified successfully! "
              << "(EntityX=" << transform.Position.X << ", Event=" << received << ")\n";
    return 0;
}
