/**
 * @file ResourceManager.h
 * @brief Thread-safe synchronous and asynchronous asset cache for textures, shaders, fonts, audio, and text files.
 */
#pragma once
#include <cstdint>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include <memory>
#include <future>
#include <functional>
#include <shared_mutex>
#include <mutex>
#include <SFML/Graphics.hpp>
#include <SFML/Audio.hpp>

class ThreadPool;

/**
 * @class ResourceManager
 * @ingroup Core
 * @brief Central handle-based asset manager supporting background decoding and main-thread GPU upload.
 *
 * Resources are identified by deterministic 32-bit IDs derived from their file path via @ref GetResourceId.
 * Disk I/O and CPU image/audio decoding can run asynchronously on the internal @ref ThreadPool, while
 * OpenGL texture and shader uploads are deferred to @ref ProcessPendingUploads on the main thread.
 *
 * @code{.cpp}
 * ResourceManager resources;
 * uint32_t texId = resources.LoadResource("Resources/sprite/ball.png");
 * sf::Texture* tex = resources.Get<sf::Texture>(texId);
 * @endcode
 */
class ResourceManager
{
public:
    /// @brief Constructs the resource manager, initializes its worker thread pool, and creates fallback assets.
    ResourceManager();

    /// @brief Stops background worker threads and releases all cached resources.
    ~ResourceManager();

    /// @brief Non-copyable.
    ResourceManager(const ResourceManager&) = delete;
    /// @brief Non-copy-assignable.
    ResourceManager& operator=(const ResourceManager&) = delete;
    /// @brief Move constructor.
    ResourceManager(ResourceManager&&) noexcept;
    /** @brief Move assignment operator. @return Reference to this resource manager. */
    ResourceManager& operator=(ResourceManager&&) noexcept;

    /**
     * @brief Synchronously loads (or returns the cached handle for) an asset based on its file extension.
     * @param filepath Relative or absolute path to the resource file.
     * @return Deterministic 32-bit resource handle, or 0 if loading failed.
     * @note Supported extensions: `.png/.jpg/.jpeg/.bmp/.tga` (textures), `.frag/.vert/.glsl` (shaders),
     *       `.ttf/.otf` (fonts), `.wav/.ogg/.flac/.mp3` (sound buffers), `.txt/.json/.csv` (text).
     */
    uint32_t                                        LoadResource(const std::string& filepath);

    /**
     * @brief Asynchronously decodes an asset on the background thread pool.
     * @param filepath Relative or absolute path to the resource file.
     * @param onLoaded Optional callback invoked with the resource handle once the asset is ready.
     * @return Future resolving to the resource handle once fully loaded (including GPU upload if applicable).
     * @note Call @ref ProcessPendingUploads each frame on the main thread so textures and shaders finish uploading.
     */
    std::future<uint32_t>                           LoadResourceAsync(
        const std::string& filepath, 
        std::function<void(uint32_t)> onLoaded = nullptr
    );

    /**
     * @brief Checks whether a resource handle is fully loaded and ready for immediate use.
     * @param id Resource handle returned by @ref LoadResource or @ref GetResourceId.
     * @return `true` if the asset resides in memory/GPU, `false` otherwise.
     */
    [[nodiscard]] bool                              IsResourceLoaded(uint32_t id) const;

    /**
     * @brief Uploads asynchronously decoded textures and shaders onto the OpenGL context on the main thread.
     * @param maxUploadsPerFrame Maximum number of assets to upload during this call (`0` = upload all pending).
     */
    void                                            ProcessPendingUploads(size_t maxUploadsPerFrame = 0);

    /**
     * @brief Returns a reference to the internal background @ref ThreadPool.
     * @return Reference to the worker thread pool.
     */
    [[nodiscard]] ThreadPool&                       GetThreadPool() noexcept;

    /**
     * @brief Retrieves a typed pointer to a loaded resource by handle.
     * @tparam T Asset type (`sf::Texture`, `sf::Shader`, `sf::Font`, `sf::SoundBuffer`, or `std::string`).
     * @param id Resource handle.
     * @return Pointer to the loaded asset, fallback asset (for textures/sounds), or `nullptr` if missing.
     */
    template <typename T> T*                        Get(uint32_t id) const;

    /**
     * @brief Returns the built-in magenta/black checkerboard fallback texture used when an image is missing.
     * @return Pointer to the fallback `sf::Texture`.
     */
    [[nodiscard]] sf::Texture*                      GetFallbackTexture() const;

    /**
     * @brief Returns the built-in silent fallback sound buffer used when an audio file fails to load.
     * @return Pointer to the fallback `sf::SoundBuffer`.
     */
    [[nodiscard]] sf::SoundBuffer*                  GetFallbackSoundBuffer() const;

    /// @brief Releases all loaded resources from the cache.
    void                                            Clear();

    /**
     * @brief Computes the deterministic 32-bit resource handle for a file path.
     * @param filepath Asset path string.
     * @return Hashed 32-bit resource identifier.
     */
    [[nodiscard]] static uint32_t                   GetResourceId(const std::string& filepath);

    /**
     * @brief Extracts the lowercase file extension (without leading dot) from a path.
     * @param filepath Asset path string.
     * @return Lowercase extension string, or empty string if none is present.
     */
    [[nodiscard]] static std::string                GetExtension(const std::string& filepath);

    /**
     * @brief Resolves a relative asset path across the working directory, executable directory, macOS bundle Resources, and parent directories.
     * @param filepath Input relative or absolute path.
     * @return Resolved existing file path, or @p filepath unchanged if not found.
     */
    [[nodiscard]] static std::string                ResolveFilePath(const std::string& filepath);

    /**
     * @brief Returns the global mutex serializing non-reentrant audio file decoding across threads.
     * @return Reference to the shared audio decode mutex.
     */
    [[nodiscard]] static std::mutex&                GetAudioDecodeMutex();

    /**
     * @brief Returns the global mutex serializing FreeType font decoding across threads.
     * @return Reference to the shared font decode mutex.
     */
    [[nodiscard]] static std::mutex&                GetFontDecodeMutex();

private:
    void                                            InitFallbacks();

    bool                                            LoadTexture(uint32_t id, const std::string& filepath);
    bool                                            LoadShader(uint32_t id, const std::string& filepath);
    bool                                            LoadFont(uint32_t id, const std::string& filepath);
    bool                                            LoadSoundBuffer(uint32_t id, const std::string& filepath);
    bool                                            LoadText(uint32_t id, const std::string& filepath);

    struct PendingTexture
    {
        uint32_t id = 0;
        std::string filepath;
        std::unique_ptr<sf::Image> image;
        bool success = false;
    };

    struct PendingShader
    {
        uint32_t id = 0;
        std::string filepath;
        std::string source;
        bool isFragment = true;
        bool success = false;
    };

    std::unique_ptr<ThreadPool>                     m_threadPool;

    mutable std::unique_ptr<std::shared_mutex>      m_mutex;
    mutable std::unique_ptr<std::mutex>             m_pendingMutex;

    std::unordered_map<uint32_t, std::unique_ptr<sf::Texture>>      m_textures;
    std::unordered_map<uint32_t, std::unique_ptr<sf::Shader>>       m_shaders;
    std::unordered_map<uint32_t, std::unique_ptr<sf::Font>>         m_fonts;
    std::unordered_map<uint32_t, std::unique_ptr<sf::SoundBuffer>>  m_soundBuffers;
    std::unordered_map<uint32_t, std::string>                       m_textFiles;

    std::vector<PendingTexture>                     m_pendingTextures;
    std::vector<PendingShader>                      m_pendingShaders;

    std::unordered_set<uint32_t>                    m_loadingIds;
    std::unordered_map<uint32_t, std::vector<std::function<void(uint32_t)>>>            m_inFlightCallbacks;
    std::unordered_map<uint32_t, std::vector<std::shared_ptr<std::promise<uint32_t>>>> m_inFlightPromises;

    mutable std::unique_ptr<sf::Texture>            m_fallbackTexture;
    std::unique_ptr<sf::SoundBuffer>                m_fallbackSoundBuffer;

};

#include "ResourceManager.inl"
