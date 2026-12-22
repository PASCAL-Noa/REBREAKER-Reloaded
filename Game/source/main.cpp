#include "Core/PlayerPrefs.h"
#include "Core/ProfileManager.h"
#include "Core/Debug.h"
#include "Core/InputRemapManager.h"
#include "Application.h"
#include <SFML/Window/VideoMode.hpp>
#include <iostream>
#include <fstream>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <dbghelp.h>

extern "C" {
__declspec(dllexport) unsigned long NvOptimusEnablement = 1;
__declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;
}

static LONG WINAPI CustomCrashHandler(EXCEPTION_POINTERS* pEx)
{
    if (!pEx || !pEx->ExceptionRecord) return EXCEPTION_CONTINUE_SEARCH;

    DWORD code = pEx->ExceptionRecord->ExceptionCode;
    if (code != EXCEPTION_ACCESS_VIOLATION &&
        code != 0xC0000374 /* STATUS_HEAP_CORRUPTION */ &&
        code != 0xC0000008 /* STATUS_INVALID_HANDLE */)
    {
        return EXCEPTION_CONTINUE_SEARCH;
    }

    std::ofstream file("crash.log", std::ios::app);
    file << "\n================ CRASH DETECTED ================\n";
    file << "Exception Code: 0x" << std::hex << code << "\n";
    file << "Exception Address: 0x" << std::hex << (uintptr_t)pEx->ExceptionRecord->ExceptionAddress << "\n";

    if (code == EXCEPTION_ACCESS_VIOLATION &&
        pEx->ExceptionRecord->NumberParameters >= 2)
    {
        file << "Access Violation: tried to "
             << (pEx->ExceptionRecord->ExceptionInformation[0] ? "write" : "read")
             << " address 0x" << std::hex << pEx->ExceptionRecord->ExceptionInformation[1] << "\n";
    }

    SymSetOptions(SYMOPT_LOAD_LINES | SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS);
    HANDLE process = GetCurrentProcess();
    SymInitialize(process, ".;out\\build\\x64-Debug\\bin", TRUE);

    CONTEXT ctx = *pEx->ContextRecord;
    file << "--- STACK TRACE ---\n";
    for (int frame = 0; frame < 64; ++frame)
    {
        DWORD64 ip = ctx.Rip;
        if (ip == 0) break;

        HMODULE hMod = NULL;
        char modName[MAX_PATH] = "Unknown";
        DWORD64 rva = 0;
        if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                               (LPCSTR)ip, &hMod) && hMod)
        {
            GetModuleFileNameA(hMod, modName, sizeof(modName));
            char* lastSlash = strrchr(modName, '\\');
            if (lastSlash) memmove(modName, lastSlash + 1, strlen(lastSlash));
            rva = ip - (DWORD64)hMod;
        }

        char buffer[sizeof(SYMBOL_INFO) + MAX_SYM_NAME * sizeof(TCHAR)]{};
        PSYMBOL_INFO symbol = (PSYMBOL_INFO)buffer;
        symbol->SizeOfStruct = sizeof(SYMBOL_INFO);
        symbol->MaxNameLen = MAX_SYM_NAME;

        DWORD64 displacement = 0;
        if (SymFromAddr(process, ip, &displacement, symbol))
        {
            IMAGEHLP_LINE64 line{};
            line.SizeOfStruct = sizeof(IMAGEHLP_LINE64);
            DWORD lineDisplacement = 0;
            if (SymGetLineFromAddr64(process, ip, &lineDisplacement, &line))
            {
                file << "#" << frame << " [" << modName << " + 0x" << std::hex << rva << "] "
                     << symbol->Name << " at " << line.FileName << ":" << std::dec << line.LineNumber << "\n";
            }
            else
            {
                file << "#" << frame << " [" << modName << " + 0x" << std::hex << rva << "] "
                     << symbol->Name << " + 0x" << std::hex << displacement << "\n";
            }
        }
        else
        {
            file << "#" << frame << " [" << modName << " + 0x" << std::hex << rva << "] 0x" << std::hex << ip << "\n";
        }

        DWORD64 imageBase = 0;
        PRUNTIME_FUNCTION fn = RtlLookupFunctionEntry(ctx.Rip, &imageBase, NULL);
        if (!fn)
        {
            ctx.Rip = (ctx.Rsp != 0) ? *(DWORD64*)ctx.Rsp : 0;
            ctx.Rsp += 8;
        }
        else
        {
            PVOID handlerData = NULL;
            DWORD64 establisherFrame = 0;
            RtlVirtualUnwind(UNW_FLAG_NHANDLER, imageBase, ctx.Rip, fn, &ctx, &handlerData, &establisherFrame, NULL);
        }
    }
    file << "================================================\n" << std::flush;
    file.close();

    return EXCEPTION_CONTINUE_SEARCH;
}
#endif

#include <exception>
#include <fstream>

int main(int argc, char* argv[])
{
#ifdef _WIN32
    SetUnhandledExceptionFilter(CustomCrashHandler);
    AddVectoredExceptionHandler(1, CustomCrashHandler);
#endif
#ifdef _WIN32
    // Protect against defective/dead 8th logical core (index 7, 0-based)
    {
        HANDLE hProcess = GetCurrentProcess();
        DWORD_PTR procMask = 0;
        DWORD_PTR sysMask = 0;
        if (GetProcessAffinityMask(hProcess, &procMask, &sysMask))
        {
            DWORD_PTR safeMask = procMask & ~(static_cast<DWORD_PTR>(1) << 7);
            if (safeMask != 0)
            {
                SetProcessAffinityMask(hProcess, safeMask);
            }
        }
    }
#endif

    std::set_terminate([]() {
        try
        {
            auto ex = std::current_exception();
            if (ex) std::rethrow_exception(ex);
        }
        catch (const std::exception& e)
        {
            std::ofstream errLog("crash.log", std::ios::app);
            errLog << "[FATAL] Unhandled exception: " << e.what() << std::endl;
            std::cerr << "[FATAL] Unhandled exception: " << e.what() << std::endl;
        }
        catch (...)
        {
            std::ofstream errLog("crash.log", std::ios::app);
            errLog << "[FATAL] Unknown unhandled exception caught in terminate handler." << std::endl;
            std::cerr << "[FATAL] Unknown unhandled exception caught in terminate handler." << std::endl;
        }
        std::abort();
    });

    try
    {
        Debug::Init();
        PlayerPrefs::Load();
        ProfileManager::Get().LoadProfile();
        ProfileManager::Get().EvaluateAchievementUnlocks();
        Debug::Info("Engine initialized successfully.");

        // First-launch hardware auto-detection: keyboard layout (AZERTY/QWERTY) & native max Borderless resolution
        if (!PlayerPrefs::HasKey("FirstLaunchInitialized"))
        {
            const auto detectedLayout = InputRemapManager::DetectSystemKeyboardLayout();
            const char* layoutName = InputRemapManager::KeyboardLayoutToString(detectedLayout);
            PlayerPrefs::SetString("KeyboardLayout", layoutName);
            InputRemapManager::Get().LoadDefaults();
            InputRemapManager::Get().SaveToPrefs();

            const sf::VideoMode desktop = sf::VideoMode::getDesktopMode();
            const int maxW = (desktop.size.x > 0) ? static_cast<int>(desktop.size.x) : 1920;
            const int maxH = (desktop.size.y > 0) ? static_cast<int>(desktop.size.y) : 1080;

            if (!PlayerPrefs::HasKey("ResolutionWidth"))
            {
                PlayerPrefs::SetInt("ResolutionWidth", maxW);
            }
            if (!PlayerPrefs::HasKey("ResolutionHeight"))
            {
                PlayerPrefs::SetInt("ResolutionHeight", maxH);
            }
            if (!PlayerPrefs::HasKey("DisplayMode") && !PlayerPrefs::HasKey("Fullscreen"))
            {
                PlayerPrefs::SetString("DisplayMode", "Borderless");
            }
            PlayerPrefs::SetBool("FirstLaunchInitialized", true);
            PlayerPrefs::Save();
            Debug::Info("First launch detected: layout={}, display={}x{} Borderless", layoutName, maxW, maxH);
        }

        WindowConfig config{};
        const sf::VideoMode desktopFallback = sf::VideoMode::getDesktopMode();
        const int defaultW = (desktopFallback.size.x > 0) ? static_cast<int>(desktopFallback.size.x) : 1920;
        const int defaultH = (desktopFallback.size.y > 0) ? static_cast<int>(desktopFallback.size.y) : 1080;

        int resW = PlayerPrefs::GetInt("ResolutionWidth", 0);
        if (resW <= 0) resW = PlayerPrefs::GetInt("WindowWidth", defaultW);
        if (resW <= 0) resW = defaultW;
        config.Width = resW;

        int resH = PlayerPrefs::GetInt("ResolutionHeight", 0);
        if (resH <= 0) resH = PlayerPrefs::GetInt("WindowHeight", defaultH);
        if (resH <= 0) resH = defaultH;
        config.Height = resH;

        bool isSmokeTest = false;
        for (int i = 1; i < argc; ++i)
        {
            if (std::string(argv[i]) == "--smoke-test")
            {
                isSmokeTest = true;
                break;
            }
        }

        if (isSmokeTest)
        {
            config.Width = 1280;
            config.Height = 720;
            config.Mode = WindowMode::Windowed;
            Application app(config);
            bool success = app.RunSmokeTest();
            return success ? 0 : 1;
        }

        config.VSync = PlayerPrefs::GetBool("VSync", false);

        const std::string displayMode = PlayerPrefs::GetString("DisplayMode", "");
        if (displayMode == "Exclusive")
        {
            config.Mode = WindowMode::Fullscreen;
        }
        else if (displayMode == "Borderless")
        {
            config.Mode = WindowMode::Borderless;
        }
        else if (displayMode == "Windowed")
        {
            config.Mode = WindowMode::Windowed;
        }
        else
        {
            const bool fs = PlayerPrefs::GetBool("Fullscreen", true);
            config.Mode = fs ? WindowMode::Borderless : WindowMode::Windowed;
        }

        Application app(config);
        app.Run();

        ProfileManager::Get().SaveProfile();
        PlayerPrefs::Save();
        return 0;
    }
    catch (const std::exception& e)
    {
        std::ofstream errLog("crash.log", std::ios::app);
        errLog << "[FATAL] Unhandled exception in main: " << e.what() << std::endl;
        Debug::Error("Unhandled exception in main: {}", e.what());
        return -1;
    }
    catch (...)
    {
        std::ofstream errLog("crash.log", std::ios::app);
        errLog << "[FATAL] Unhandled unknown exception caught in main." << std::endl;
        Debug::Error("Unhandled unknown exception caught in main.");
        return -1;
    }
}