/**
 * @file Renderer.h
 * @brief Hardware-accelerated 2D renderer with offscreen target stack, dynamic 2D lighting, and post-processing.
 */
#pragma once
#include "System/Window.h"
#include "Resources/ResourceManager.h"
#include "Data/SceneTransitionType.h"
#include "Data/Color.h"
#include "Data/BlendMode.h"
#include "Data/PrimitiveType.h"
#include "Data/Vertex.h"
#include "Data/PostProcessParams.h"
#include "Math/Vector2.h"
#include <string>
#include <array>
#include <vector>

struct Camera2D;
struct Transform2D;
struct SpriteComponent;

/**
 * @class Renderer
 * @ingroup Render
 * @brief 2D graphics pipeline rendering into a letterboxed logical offscreen buffer with dynamic lighting and shader post-processing.
 *
 * Typical frame lifecycle:
 * @code{.cpp}
 * renderer.BeginDraw(Colors::Black);
 * renderer.SetCamera(camera);
 * renderer.DrawRectangle(100.0f, 40.0f, transform, Colors::Cyan);
 * renderer.ResetCamera();
 * renderer.DrawText("HELLO ENGINE", fontId, 32.0f, uiTransform, Colors::White);
 * renderer.EndDraw(postProcessShaderId, postProcessParams);
 * @endcode
 */
class Renderer
{
public:
    /**
     * @brief Constructs a renderer bound to an OS @ref Window and @ref ResourceManager.
     * @param window Target application window.
     * @param resources Asset manager providing textures, fonts, and shaders.
     */
    Renderer(Window& window, ResourceManager& resources);

    /// @brief Default destructor.
    ~Renderer() = default;

    /**
     * @brief Begins a new frame by clearing the internal offscreen render target.
     * @param clearColor Background clear color.
     */
    void                BeginDraw(Color clearColor = Colors::Black);

    /**
     * @brief Finalizes the frame, composites the offscreen buffer to the OS window (applying optional post-processing shader), and displays it.
     * @param postProcessShaderId Resource handle of an optional fragment shader (`0` = no post-process).
     * @param params Uniform parameter bundle passed to the post-processing shader.
     */
    void                EndDraw(uint32_t postProcessShaderId = 0, const PostProcessParams& params = PostProcessParams{});

    /**
     * @brief Applies a 2D world camera view (position, zoom, rotation) to the active render target.
     * @param camera Camera transform and projection settings.
     */
    void                SetCamera(const Camera2D& camera);

    /// @brief Resets the active render target view to logical screen-space UI coordinates.
    void                ResetCamera();

    /** @brief Returns a mutable reference to the underlying @ref Window. @return Window reference. */
    Window&             GetWindow() { return m_window; }
    /** @brief Returns a const reference to the underlying @ref Window. @return Const window reference. */
    const Window&       GetWindow() const { return m_window; }

    /** @brief Returns the logical virtual resolution used for UI and camera layout. @return Logical `(width, height)` vector. */
    [[nodiscard]] Vector2f  GetLogicalViewSize() const;
    /** @brief Returns the normalized `[0..1]` letterbox viewport rect on the physical window. @return Normalized viewport rect. */
    [[nodiscard]] sf::FloatRect GetLetterboxViewport() const;
    /** @brief Returns the effective rendered aspect ratio. @return Aspect ratio (`width / height`). */
    [[nodiscard]] float     GetEffectiveAspectRatio() const;

    /**
     * @brief Converts a world-space rectangle into normalized `[0..1]` UV coordinates for shader masking.
     * @param center World-space rectangle center.
     * @param size World-space rectangle `(width, height)`.
     * @return Array `{uMin, vMin, uMax, vMax}` in normalized UV space.
     */
    [[nodiscard]] std::array<float, 4> WorldRectToNormalizedUV(const Vector2f& center, const Vector2f& size) const;

    /**
     * @brief Updates internal viewport letterboxing after an OS window resize event.
     * @param width New physical window width in pixels.
     * @param height New physical window height in pixels.
     */
    void                    OnWindowResized(unsigned int width, unsigned int height);

    /**
     * @brief Maps a physical window pixel position (e.g., mouse cursor) into logical world/UI coordinates.
     * @param pixelPos Physical pixel coordinates relative to the window top-left.
     * @return Corresponding logical coordinates under the active view.
     */
    [[nodiscard]] Vector2f  MapPixelToCoords(const Vector2f& pixelPos) const;

    /**
     * @brief Maps logical world/UI coordinates into physical window pixel coordinates.
     * @param coords Logical world or screen-space coordinates.
     * @return Corresponding pixel coordinates relative to the window top-left.
     */
    [[nodiscard]] Vector2f  MapCoordsToPixel(const Vector2f& coords) const;

    /**
     * @brief Draws a textured sprite component at the given world or UI transform.
     * @param spriteData Sprite texture handle, tint, source rect, and origin settings.
     * @param transform Position, rotation (degrees), and scale.
     * @param blendMode Pixel compositing blend mode.
     */
    void                DrawSprite(const SpriteComponent& spriteData, const Transform2D& transform, BlendMode blendMode = BlendMode::Alpha);

    /**
     * @brief Draws a filled circle centered at @p transform.Position.
     * @param radius Circle radius in logical units.
     * @param transform Position, rotation, and scale.
     * @param color Fill color.
     * @param blendMode Pixel compositing blend mode.
     */
    void                DrawCircle(float radius, const Transform2D& transform, Color color = Colors::White, BlendMode blendMode = BlendMode::Alpha);

    /**
     * @brief Draws a filled rectangle centered at @p transform.Position.
     * @param width Rectangle width in logical units.
     * @param height Rectangle height in logical units.
     * @param transform Position, rotation, and scale.
     * @param color Fill color.
     * @param blendMode Pixel compositing blend mode.
     */
    void                DrawRectangle(float width, float height, const Transform2D& transform, Color color = Colors::White, BlendMode blendMode = BlendMode::Alpha);

    /**
     * @brief Draws left-aligned text at @p transform.Position.
     * @param text UTF-8 string to render.
     * @param fontId Resource handle of a loaded `sf::Font`.
     * @param fontSize Character height in logical pixels.
     * @param transform Position, rotation, and scale.
     * @param color Text fill color.
     * @param blendMode Pixel compositing blend mode.
     */
    void                DrawText(const std::string& text, uint32_t fontId, float fontSize, const Transform2D& transform, Color color = Colors::White, BlendMode blendMode = BlendMode::Alpha);

    /**
     * @brief Draws horizontally and vertically centered text at @p transform.Position.
     * @param text UTF-8 string to render.
     * @param fontId Resource handle of a loaded `sf::Font`.
     * @param fontSize Character height in logical pixels.
     * @param transform Center position, rotation, and scale.
     * @param color Text fill color.
     * @param blendMode Pixel compositing blend mode.
     */
    void                DrawTextCentered(const std::string& text, uint32_t fontId, float fontSize, const Transform2D& transform, Color color = Colors::White, BlendMode blendMode = BlendMode::Alpha);

    /**
     * @brief Draws a batch of custom 2D vertices with optional texture binding.
     * @param vertices Vertex buffer data.
     * @param type Geometric primitive assembly topology.
     * @param textureId Optional texture handle (`0` = untextured colored geometry).
     * @param blendMode Pixel compositing blend mode.
     */
    void                DrawVertices(const std::vector<Vertex>& vertices, PrimitiveType type, uint32_t textureId = 0, BlendMode blendMode = BlendMode::Alpha);

    /**
     * @brief Draws a hollow rectangle outline centered at @p transform.Position.
     * @param width Outer rectangle width.
     * @param height Outer rectangle height.
     * @param transform Center position, rotation, and scale.
     * @param color Outline stroke color.
     * @param thickness Stroke width in logical pixels.
     */
    void                DrawRectangleOutline(float width, float height, const Transform2D& transform, Color color, float thickness = 2.0f);

    /**
     * @brief Draws a hollow circle outline centered at @p transform.Position.
     * @param radius Circle radius.
     * @param transform Center position, rotation, and scale.
     * @param color Outline stroke color.
     * @param thickness Stroke width in logical pixels.
     */
    void                DrawCircleOutline(float radius, const Transform2D& transform, Color color, float thickness = 2.0f);

    /**
     * @brief Draws a thick anti-aliased line segment between two points.
     * @param p1 Start endpoint.
     * @param p2 End endpoint.
     * @param color Line color.
     * @param thickness Line width in logical pixels.
     */
    void                DrawLine(const Vector2f& p1, const Vector2f& p2, Color color, float thickness = 1.0f);

    /**
     * @brief Draws a quad shaded with a time-animated procedural scanner shader.
     * @param width Quad width.
     * @param height Quad height.
     * @param transform Center transform.
     * @param color Base tint color.
     * @param time Shader animation time in seconds.
     * @param shaderId Resource handle of the loaded fragment shader.
     */
    void                DrawScannerEffect(float width, float height, const Transform2D& transform, Color color, float time, uint32_t shaderId);

    /**
     * @brief Draws a fullscreen scene transition overlay at normalized @p progress.
     * @param type Transition effect style.
     * @param progress Normalized coverage in `[0.0f, 1.0f]` (`0` = transparent, `1` = fully opaque).
     * @param color Base overlay color.
     */
    void                DrawSceneTransition(SceneTransitionType type, float progress, Color color = Colors::Black);

    /**
     * @brief Begins the 2D dynamic lighting pass by clearing the internal lightmap to @p ambientDarkness.
     * @param ambientDarkness Base ambient light color (darker values produce deeper shadows).
     */
    void                BeginLightingPass(Color ambientDarkness);

    /**
     * @brief Draws a radial point light onto the active lightmap.
     * @param position Light center in world coordinates.
     * @param radius Light falloff radius.
     * @param color Light tint color.
     * @param intensity Brightness multiplier.
     * @param blendMode Lightmap compositing mode (typically @ref BlendMode::Add).
     */
    void                DrawPointLight(const Vector2f& position, float radius, Color color, float intensity = 1.0f, BlendMode blendMode = BlendMode::Add);

    /**
     * @brief Draws a directional cone/spotlight onto the active lightmap.
     * @param position Cone apex position in world coordinates.
     * @param radius Maximum reach distance.
     * @param directionDeg Central aim angle in degrees.
     * @param coneAngleDeg Full cone spread angle in degrees.
     * @param color Light tint color.
     * @param intensity Brightness multiplier.
     * @param blendMode Lightmap compositing mode.
     */
    void                DrawConeLight(const Vector2f& position, float radius, float directionDeg, float coneAngleDeg, Color color, float intensity = 1.0f, BlendMode blendMode = BlendMode::Add);

    /**
     * @brief Draws a stretched capsule/beam light between @p start and @p end onto the active lightmap.
     * @param start Beam start point.
     * @param end Beam end point.
     * @param radius Half-width / falloff radius around the segment.
     * @param color Light tint color.
     * @param intensity Brightness multiplier.
     * @param blendMode Lightmap compositing mode.
     */
    void                DrawCapsuleLight(const Vector2f& start, const Vector2f& end, float radius, Color color, float intensity = 1.0f, BlendMode blendMode = BlendMode::Add);

    /**
     * @brief Composites the accumulated lightmap onto the active scene render target.
     * @param compositeBlendMode Blend mode used to combine lightmap with scene (default: @ref BlendMode::Multiply).
     */
    void                EndLightingPass(BlendMode compositeBlendMode = BlendMode::Multiply);

    /**
     * @brief Queries the pixel dimensions of a loaded texture.
     * @param textureId Resource handle of a loaded `sf::Texture`.
     * @return Texture `(width, height)` in pixels, or `(0, 0)` if unavailable.
     */
    Vector2f            GetTextureSize(uint32_t textureId) const;

    /**
     * @brief Measures the bounding box size of rendered text without drawing it.
     * @param text Text string to measure.
     * @param fontId Resource handle of a loaded `sf::Font`.
     * @param fontSize Character height in logical pixels.
     * @return Measured `(width, height)` bounding dimensions.
     */
    Vector2f            GetTextSize(const std::string& text, uint32_t fontId, float fontSize) const;

    /**
     * @brief Inserts newline breaks into @p text so each line fits within @p maxWidth.
     * @param text Source string.
     * @param maxWidth Maximum allowed line width in logical pixels.
     * @param fontId Resource handle of the font used for glyph measurement.
     * @param fontSize Character height in logical pixels.
     * @return Word-wrapped string.
     */
    [[nodiscard]] std::string WrapText(const std::string& text, float maxWidth, uint32_t fontId, float fontSize) const;

    /**
     * @brief Pushes a custom offscreen `sf::RenderTexture` onto the render target stack for picture-in-picture or CRT effects.
     * @param target Reference to an initialized `sf::RenderTexture` that outlives the matching @ref PopRenderTarget call.
     */
    void                PushRenderTarget(sf::RenderTexture& target);

    /// @brief Pops the topmost custom render target and restores drawing to the previous target.
    void                PopRenderTarget();

    /** @brief Returns the currently active `sf::RenderTexture` target. @return Mutable active render texture. */
    [[nodiscard]] sf::RenderTexture&       GetActiveRenderTarget();
    /** @brief Returns a const reference to the currently active `sf::RenderTexture` target. @return Const active render texture. */
    [[nodiscard]] const sf::RenderTexture& GetActiveRenderTarget() const;

    /**
     * @brief Draws an external `sf::Texture` (such as an offscreen render texture or decoded video frame) with optional custom shader.
     * @param texture Texture to draw.
     * @param width Destination quad width.
     * @param height Destination quad height.
     * @param transform Center position, rotation, and scale.
     * @param tint Color tint multiplier.
     * @param shaderId Optional fragment shader resource handle (`0` = default textured pass).
     * @param time Optional shader time uniform.
     * @param effectProgress Optional normalized shader progress uniform.
     */
    void                DrawRawTexture(const sf::Texture& texture, float width, float height, const Transform2D& transform, Color tint = Colors::White, uint32_t shaderId = 0, float time = 0.0f, float effectProgress = 0.0f);

private:
    void                DrawLetterboxBars(sf::RenderTarget& target, const sf::Vector2u& size) const;

    Window&             m_window;
    ResourceManager&    m_resources;
    sf::RenderTexture   m_renderTexture;
    sf::RenderTexture   m_lightMapTexture;
    std::vector<sf::RenderTexture*> m_targetStack;
    std::vector<sf::Vertex> m_vertexScratch;
};
