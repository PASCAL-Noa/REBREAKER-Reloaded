/**
 * @file Debug.h
 * @brief Lightweight C++20 formatted console logger with automatic source file and line tagging.
 */

/**
 * @defgroup EngineCore Engine Core
 * @brief Application context, scene management, input handling, persistence, rules, timing, and logging.
 */
#pragma once
#include <iostream>
#include <format>
#include <source_location>
#include <type_traits>

/**
 * @namespace Debug
 * @ingroup EngineCore
 * @brief Debug-build ANSI colorized logging utilities (`Info`, `Warning`, `Error`) compiled out in Release (`NDEBUG`).
 */
namespace Debug
{
    /// @brief Initializes platform console output (e.g., enables ANSI virtual terminal colors on Windows).
    void Init();

    /**
     * @brief Extracts the trailing filename component from a compile-time source path string.
     * @param path Null-terminated full or relative file path.
     * @return Pointer to the filename portion after the last path separator.
     */
    constexpr const char* GetFileName(const char* path)
    {
        const char* file = path;
        while (*path)
        {
            if (*path == '/' || *path == '\\') file = path + 1;
            path++;
        }
        return file;
    }

    /**
     * @brief Bundles a compile-time checked `std::format_string` with the caller's `std::source_location`.
     * @tparam Args Format argument types.
     */
    template <typename... Args>
    struct LogContext
    {
        std::format_string<Args...> fmt; ///< Compile-time validated format string.
        std::source_location loc;        ///< Captured call-site file and line number.

        /**
         * @brief Implicit consteval constructor capturing the caller's source location.
         * @tparam String Format string literal type.
         * @param s Format string literal.
         * @param location Automatically populated call-site location.
         */
        template <typename String>
        consteval LogContext(const String& s, std::source_location location = std::source_location::current())
            : fmt(s), loc(location) {}
    };

    /**
     * @brief Emits an informational log line in Debug builds.
     * @tparam Args Format argument types.
     * @param ctx Format string and captured source location.
     * @param args Values interpolated into the format string.
     */
    template <typename... Args>
    void Info(LogContext<std::type_identity_t<Args>...> ctx, Args&&... args)
    {
#ifndef NDEBUG
        std::cout << "\033[32m[INFO]\033[0m "
                  << std::format(ctx.fmt, std::forward<Args>(args)...)
                  << " \033[90m(" << GetFileName(ctx.loc.file_name()) << ":" << ctx.loc.line() << ")\033[0m\n";
#else
        (void)ctx;
        ((void)args, ...);
#endif
    }

    /**
     * @brief Emits a warning log line in Debug builds.
     * @tparam Args Format argument types.
     * @param ctx Format string and captured source location.
     * @param args Values interpolated into the format string.
     */
    template <typename... Args>
    void Warning(LogContext<std::type_identity_t<Args>...> ctx, Args&&... args)
    {
#ifndef NDEBUG
        std::cout << "\033[33m[WARN]\033[0m "
                  << std::format(ctx.fmt, std::forward<Args>(args)...)
                  << " \033[90m(" << GetFileName(ctx.loc.file_name()) << ":" << ctx.loc.line() << ")\033[0m\n";
#else
        (void)ctx;
        ((void)args, ...);
#endif
    }

    /**
     * @brief Emits an error log line to `std::cerr` in Debug builds.
     * @tparam Args Format argument types.
     * @param ctx Format string and captured source location.
     * @param args Values interpolated into the format string.
     */
    template <typename... Args>
    void Error(LogContext<std::type_identity_t<Args>...> ctx, Args&&... args)
    {
#ifndef NDEBUG
        std::cerr << "\033[31m[ERROR]\033[0m "
                  << std::format(ctx.fmt, std::forward<Args>(args)...)
                  << " \033[90m(" << GetFileName(ctx.loc.file_name()) << ":" << ctx.loc.line() << ")\033[0m\n";
#else
        (void)ctx;
        ((void)args, ...);
#endif
    }
}
