#pragma once

#include "Scenes/DefaultScene.h"
#include <cstdint>
#include <memory>

class SceneManager;

class IntroScene : public DefaultScene
{
public:
    IntroScene();
    ~IntroScene() override;

    static void Launch(SceneManager& scenes);
    static void LaunchReplay(SceneManager& scenes);

    void OnInit(GameContext& context) override;
    void OnUpdate(float dt, GameContext& context) override;
    void OnRender(GameContext& context) override;
    void OnDestroy(GameContext& context) override;

    [[nodiscard]] uint32_t GetPostProcessShader() const override;
    [[nodiscard]] PostProcessParams GetPostProcessParams() const override;

protected:
    [[nodiscard]] bool PreservesMusicOnDestroy() const override { return true; }

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};
