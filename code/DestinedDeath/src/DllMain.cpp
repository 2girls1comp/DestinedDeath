//---------------------------------------------------------
// INCLUDES & MACROS
//---------------------------------------------------------
#include <Windows.h>
#include "DirectXHook.h"
#include "Logger.h"
#include "MemoryUtils.h"
#include "DestinedDeath/FadeOutDelete.h"
#include "DestinedDeath/EldenRingMemory.h"

//---------------------------------------------------------
// DINPUT8 PROXY - Forward DirectInput calls to real DLL
//---------------------------------------------------------
HMODULE g_hOriginalDinput8 = NULL;

// Function pointer type for DirectInput8Create
typedef HRESULT(WINAPI* DirectInput8Create_t)(HINSTANCE, DWORD, REFIID, LPVOID*, LPUNKNOWN);
DirectInput8Create_t pDirectInput8Create = nullptr;

// Export DirectInput8Create - this is what the game calls
extern "C" __declspec(dllexport) HRESULT WINAPI DirectInput8Create(
    HINSTANCE hinst,
    DWORD dwVersion,
    REFIID riidltf,
    LPVOID * ppvOut,
    LPUNKNOWN punkOuter)
{
    // Load the real dinput8.dll from System32 if not already loaded
    if (!g_hOriginalDinput8) {
        char systemPath[MAX_PATH];
        GetSystemDirectoryA(systemPath, MAX_PATH);
        strcat_s(systemPath, "\\dinput8.dll");

        g_hOriginalDinput8 = LoadLibraryA(systemPath);

        if (g_hOriginalDinput8) {
            pDirectInput8Create = (DirectInput8Create_t)GetProcAddress(
                g_hOriginalDinput8, "DirectInput8Create");
        }
    }

    // Forward the call to the real DirectInput8Create
    if (pDirectInput8Create) {
        return pDirectInput8Create(hinst, dwVersion, riidltf, ppvOut, punkOuter);
    }

    return E_FAIL;
}

//---------------------------------------------------------
// GLOBAL VARIABLES
//---------------------------------------------------------
static Logger logger{ "DllMain" };  // DirectX library logger
bool g_Running = true;
HMODULE g_hModule = NULL;

// Global pointers to framework objects
DirectXHook* g_dxHook = nullptr;
Renderer* g_renderer = nullptr;

// Elden Ring Memory globals
ERLogger* g_ERLogger = nullptr;
EldenRingMemory g_Memory;

//---------------------------------------------------------
// DEBUGGING TOOLS
//---------------------------------------------------------
void OpenDebugTerminal()
{
    std::fstream terminalEnableFile;
    terminalEnableFile.open("hook_enable_terminal.txt", std::fstream::in);

    if (terminalEnableFile.is_open())
    {
        if (AllocConsole())
        {
            freopen_s((FILE**)stdout, "CONOUT$", "w", stdout);
            SetWindowText(GetConsoleWindow(), "Elden Ring Overlay - Debug");
        }
        terminalEnableFile.close();
    }
}

//---------------------------------------------------------
// ELDEN RING MEMORY THREAD
//---------------------------------------------------------
DWORD WINAPI EldenRingMemoryThread(LPVOID lpParam)
{
    if (g_ERLogger) {
        g_ERLogger->Log("Elden Ring Memory thread started");
    }

    Sleep(3000);

    int updateCount = 0;
    bool wasLoaded = false;

    while (g_Running) {
        if (!g_Memory.IsInitialized()) {
            Sleep(1000);
            continue;
        }

        bool isLoaded = g_Memory.IsGameLoaded();

        if (isLoaded && !wasLoaded) {
            if (g_ERLogger) {
                g_ERLogger->Log("Game loaded!");
            }
            wasLoaded = true;
        }
        else if (!isLoaded && wasLoaded) {
            if (g_ERLogger) {
                g_ERLogger->Log("Game unloaded");
            }
            wasLoaded = false;
        }

        if (!isLoaded) {
            Sleep(1000);
            continue;
        }

        updateCount++;
        Sleep(100);
    }

    if (g_ERLogger) {
        g_ERLogger->Log("Elden Ring Memory thread exiting");
    }
    return 0;
}

//---------------------------------------------------------
// MAIN THREAD LOGIC
//---------------------------------------------------------
DWORD WINAPI HookThread(LPVOID lpParam)
{
    // Wait for Elden Ring to fully initialize its DX12 device
    Sleep(3000);

    // Initialize the rendering framework
    g_renderer = new Renderer();
    g_dxHook = new DirectXHook(g_renderer);

    // Add our Example class for rendering
    static Example example;
    g_dxHook->AddRenderCallback(&example);

    // Hook the game's Present() function
    g_dxHook->Hook();

    // Keep the DLL active
    while (g_Running)
    {
        Sleep(100);
    }

    //-----------------------------------------------------
    // CLEANUP & SHUTDOWN
    //-----------------------------------------------------
    logger.Log("Shutdown signal received. Cleaning up hooks...");

    if (g_dxHook) {
        delete g_dxHook;
        g_dxHook = nullptr;
    }

    if (g_renderer) {
        delete g_renderer;
        g_renderer = nullptr;
    }

    if (GetConsoleWindow()) {
        FreeConsole();
    }

    FreeLibraryAndExitThread(g_hModule, 0);
    return 0;
}

//---------------------------------------------------------
// DLL ENTRY POINT
//---------------------------------------------------------
BOOL WINAPI DllMain(HMODULE module, DWORD reason, LPVOID lpReserved)
{
    switch (reason)
    {
    case DLL_PROCESS_ATTACH:
    {
        g_hModule = module;
        DisableThreadLibraryCalls(module);

        OpenDebugTerminal();

        //-----------------------------------------------------
        // Initialize Elden Ring Memory System
        //-----------------------------------------------------
        g_ERLogger = new ERLogger();

        g_ERLogger->Log("======================================");
        g_ERLogger->Log("Elden Ring Overlay Mod Loading...");
        g_ERLogger->Log("(Running as dinput8.dll proxy)");
        g_ERLogger->Log("======================================");
        g_ERLogger->LogFormat("Log file: %s", g_ERLogger->GetLogFilePath().c_str());

        if (!g_Memory.Initialize()) {
            g_ERLogger->Log("ERROR: Failed to initialize Elden Ring memory");
            delete g_ERLogger;
            g_ERLogger = nullptr;
            // Continue anyway - overlay will still work
        }
        else {
            g_ERLogger->Log("Memory initialized, starting AOB scan...");

            if (!g_Memory.ScanOffsets()) {
                g_ERLogger->Log("ERROR: Failed to scan offsets");
                delete g_ERLogger;
                g_ERLogger = nullptr;
                // Continue anyway - overlay will still work
            }
            else {
                g_ERLogger->Log("AOB scan complete!");

                // Launch Elden Ring memory monitoring thread
                CreateThread(nullptr, 0, EldenRingMemoryThread, nullptr, 0, nullptr);
            }
        }

        //-----------------------------------------------------
        // Launch DirectX Hook Thread
        //-----------------------------------------------------
        CreateThread(0, 0, (LPTHREAD_START_ROUTINE)HookThread, 0, 0, NULL);
        break;
    }

    case DLL_PROCESS_DETACH:
    {
        g_Running = false;
        Sleep(200);

        if (g_ERLogger) {
            g_ERLogger->Log("Elden Ring Memory system unloading...");
            delete g_ERLogger;
            g_ERLogger = nullptr;
        }

        // Unload the real dinput8.dll
        if (g_hOriginalDinput8) {
            FreeLibrary(g_hOriginalDinput8);
            g_hOriginalDinput8 = NULL;
        }
        break;
    }
    }

    return TRUE;
}

//---------------------------------------------------------
// EXPORTED FUNCTIONS (for external tools if needed)
//---------------------------------------------------------


extern "C" __declspec(dllexport) bool IsGameLoaded() {
    return g_Memory.IsGameLoaded();
}