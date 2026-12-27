#include "System/Window.h"
#include "System/InputTranslator.h"
#include "Graphics/Renderer.h"
#include <SFML/Window/Joystick.hpp>
#include <optional>


Window::Window(const WindowConfig& config)
{
    ApplyConfig(config);
}

Window::~Window()
{
    if (m_window.isOpen()) m_window.close();
}

bool Window::IsOpen() const
{
    return m_window.isOpen();
}

void Window::Close()
{
    m_window.close();
}

void Window::Clear()
{
    m_window.clear();
}

void Window::Display()
{
    m_window.display();
}

bool Window::PollEvents(InputManager& input, Renderer* renderer)
{
    static bool s_joysticksInitialized = false;
    if (!s_joysticksInitialized)
    {
        sf::Joystick::update();
        for (unsigned int i = 0; i < sf::Joystick::Count; ++i)
        {
            input.SetJoystickConnected(i, sf::Joystick::isConnected(i));
        }
        s_joysticksInitialized = true;
    }

    const auto handleKey = [&input](auto sfKey, bool isPressed)
    {
        if (const KeyCode code = InputTranslator::TranslateKey(sfKey); code != KeyCode::Count)
            input.SetKeyState(code, isPressed);
    };

    const auto handleMouse = [&input](auto sfButton, bool isPressed)
    {
        if (const MouseButton btn = InputTranslator::TranslateMouseButton(sfButton); btn != MouseButton::Count)
            input.SetMouseButtonState(btn, isPressed);
    };

    while (const std::optional<sf::Event> event = m_window.pollEvent())
    {
        if (event->is<sf::Event::Closed>())
            return false;

        if (const auto* keyPress = event->getIf<sf::Event::KeyPressed>())
            handleKey(keyPress->code, true);
        else if (const auto* keyRelease = event->getIf<sf::Event::KeyReleased>())
            handleKey(keyRelease->code, false);
        else if (const auto* mousePress = event->getIf<sf::Event::MouseButtonPressed>())
            handleMouse(mousePress->button, true);
        else if (const auto* mouseRelease = event->getIf<sf::Event::MouseButtonReleased>())
            handleMouse(mouseRelease->button, false);
        else if (const auto* scroll = event->getIf<sf::Event::MouseWheelScrolled>())
            input.SetMouseWheelDelta(scroll->delta);
        else if (const auto* text = event->getIf<sf::Event::TextEntered>())
            input.AppendEnteredText(text->unicode);
        else if (const auto* joyConn = event->getIf<sf::Event::JoystickConnected>())
            input.SetJoystickConnected(joyConn->joystickId, true);
        else if (const auto* joyDisconn = event->getIf<sf::Event::JoystickDisconnected>())
            input.SetJoystickConnected(joyDisconn->joystickId, false);
        else if (const auto* joyPress = event->getIf<sf::Event::JoystickButtonPressed>())
            input.SetJoystickButton(joyPress->joystickId, joyPress->button, true);
        else if (const auto* joyRelease = event->getIf<sf::Event::JoystickButtonReleased>())
            input.SetJoystickButton(joyRelease->joystickId, joyRelease->button, false);
        else if (const auto* joyMoved = event->getIf<sf::Event::JoystickMoved>())
            input.SetJoystickAxis(joyMoved->joystickId, static_cast<unsigned int>(joyMoved->axis), joyMoved->position);
        else if (const auto* resize = event->getIf<sf::Event::Resized>())
        {
            m_config.Width = resize->size.x;
            m_config.Height = resize->size.y;
            m_window.setView(sf::View(sf::FloatRect({0.f, 0.f}, {static_cast<float>(resize->size.x), static_cast<float>(resize->size.y)})));
            if (renderer)
            {
                renderer->OnWindowResized(resize->size.x, resize->size.y);
            }
        }
    }

    const sf::Vector2i mousePos = sf::Mouse::getPosition(m_window);
    if (!m_hasLastPhysicalMousePos || mousePos != m_lastPhysicalMousePos)
    {
        m_lastPhysicalMousePos = mousePos;
        m_hasLastPhysicalMousePos = true;
        if (renderer)
        {
            const Vector2f logicalPos = renderer->MapPixelToCoords(Vector2f{static_cast<float>(mousePos.x), static_cast<float>(mousePos.y)});
            input.SetMousePosition(logicalPos.X, logicalPos.Y);
        }
        else
        {
            input.SetMousePosition(static_cast<float>(mousePos.x), static_cast<float>(mousePos.y));
        }
    }

    return true;
}

void Window::ApplyConfig(const WindowConfig &config)
{
    m_config = config;

    if (m_window.isOpen())
        m_window.close();

    uint32_t sfStyle = sf::Style::Default;
    sf::State sfState = sf::State::Windowed;

    switch (m_config.Mode)
    {
        case WindowMode::Windowed:
            sfStyle = sf::Style::Default;
            sfState = sf::State::Windowed;
            break;
        case WindowMode::Fullscreen:
            sfStyle = sf::Style::Default;
            sfState = sf::State::Fullscreen;
            break;
        case WindowMode::Borderless:
            sfStyle = sf::Style::None;
            sfState = sf::State::Windowed;
            break;
    }

    sf::VideoMode vm({m_config.Width, m_config.Height});
    if (m_config.Mode == WindowMode::Borderless)
    {
        vm = sf::VideoMode::getDesktopMode();
        sfStyle = sf::Style::None;
        sfState = sf::State::Windowed;
    }
    else if (m_config.Mode == WindowMode::Fullscreen && !vm.isValid())
    {
        vm = sf::VideoMode::getDesktopMode();
    }

    m_window.create(vm, m_config.Title, sfStyle, sfState);
    if (!m_window.isOpen() && (m_config.Mode == WindowMode::Fullscreen || m_config.Mode == WindowMode::Borderless))
    {
        m_config.Mode = WindowMode::Windowed;
        sfStyle = sf::Style::Default;
        sfState = sf::State::Windowed;
        m_window.create(sf::VideoMode({m_config.Width, m_config.Height}), m_config.Title, sfStyle, sfState);
    }

    if (m_config.Mode == WindowMode::Borderless)
    {
        m_window.setPosition({0, 0});
    }

    const sf::Vector2u actualSize = m_window.getSize();
    m_config.Width = actualSize.x;
    m_config.Height = actualSize.y;
    m_window.setView(sf::View(sf::FloatRect({0.f, 0.f}, {static_cast<float>(actualSize.x), static_cast<float>(actualSize.y)})));
    m_window.setFramerateLimit(0);
    m_window.setVerticalSyncEnabled(m_config.VSync);
    m_window.setMouseCursorVisible(m_mouseCursorVisible);
    m_hasLastPhysicalMousePos = false;
    (void)m_window.setActive(true);
}

void Window::SetMouseCursorVisible(bool visible)
{
    m_mouseCursorVisible = visible;
    if (m_window.isOpen())
    {
        m_window.setMouseCursorVisible(visible);
    }
}

const WindowConfig& Window::GetConfig() const
{
    return m_config;
}

sf::RenderWindow& Window::GetNative()
{
    return m_window;
}

void Window::SetVSync(bool enabled)
{
    m_config.VSync = enabled;
    if (enabled) {
        m_window.setFramerateLimit(0);
    }
    m_window.setVerticalSyncEnabled(enabled);
}

std::vector<Resolution> Window::GetSupportedResolutions()
{
    std::vector<Resolution> resolutions;
    std::vector<sf::VideoMode> modes = sf::VideoMode::getFullscreenModes();
    
    for (const auto& mode : modes)
    {
        if (mode.bitsPerPixel != 32) continue;
        
        bool duplicate = false;
        for (const auto& r : resolutions)
        {
            if (r.Width == mode.size.x && r.Height == mode.size.y)
            {
                duplicate = true;
                break;
            }
        }
        
        if (!duplicate)
        {
            resolutions.push_back(Resolution{mode.size.x, mode.size.y});
        }
    }
    
    return resolutions;
}
