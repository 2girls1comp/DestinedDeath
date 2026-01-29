//---------------------------------------------------------
// INCLUDES
//---------------------------------------------------------
#include "FadeOutDelete.h"
#include "EldenRingMemory.h"

//for self delete and exit
#include <Windows.h>
#include <string>
#include <fstream>

//
extern HMODULE g_hModule;  // Reference the one from DllMain.cpp

// External declarations
extern EldenRingMemory g_Memory;
extern ERLogger* g_ERLogger;

// Using the Overlay Framework namespace to simplify calls
using namespace OF;

//---------------------------------------------------------
// SETUP (Initialization - Runs Once)
//---------------------------------------------------------
void Example::Setup()
{
    // Initializes the internal DX12 tools (SpriteBatch and Device)
    InitFramework(device, spriteBatch, window);

    //-------------------------
    // BOX CREATION
    //-------------------------
    // Box of Death::::::::::::::::::::::::::::::::::::::::::::::::::::::::
    //Get screen dimensions
    RECT rect;
    GetClientRect(window, &rect);
    screenWidth = rect.right - rect.left;
    screenHeight = rect.bottom - rect.top;
    //create box
    blackBox = CreateBox(0, 0, screenWidth, screenHeight);
    opacity = 0;
    currentHPpreviousFrame = 0;
    statsLoaded = false;
    //:::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::
}

//---------------------------------------------------------
// RENDER (The Drawing Loop - Runs Every Frame)
//---------------------------------------------------------
void Example::Render()
{
    //Get screen dimensions
    RECT rect;
    GetClientRect(window, &rect);
    screenWidth = rect.right - rect.left;
    screenHeight = rect.bottom - rect.top;
    //create box
    blackBox = CreateBox(0, 0, screenWidth, screenHeight);


    //=========================================================
    // FADE OUT AFTER DEATH AND DELETE THE GAME
    //=========================================================
    int currentHP = g_Memory.GetPlayerHP();
    int maxHP = g_Memory.GetPlayerMaxHP();

    // Box of Death::::::::::::::::::::::::::::::::::::::::::::::::::::::::
    if (currentHP < currentHPpreviousFrame) {
        statsLoaded = true;
    }
    if (statsLoaded && currentHP == 0 && opacity < 255) {
        opacity++;
    }
    currentHPpreviousFrame = currentHP;
    DrawBox(blackBox, 0, 0, 0, opacity);

    if (opacity == 255) {
        Sleep(5000);
        SelfDeleteAndExit();
        //ExitProcess(0);
    }
    //:::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::



    // Updates internal logic for clicking/dragging
    CheckMouseEvents();
}


//---------------------------------------------------------
// SELF DELETE AND EXIT
// --------------------------------------------------------

void Example::SelfDeleteAndExit() {
    char dllPath[MAX_PATH];
    GetModuleFileNameA(g_hModule, dllPath, MAX_PATH);  // g_hModule from DLL_PROCESS_ATTACH

    // Get the directory containing the DLL
    std::string dllPathStr(dllPath);
    size_t lastSlash = dllPathStr.find_last_of("\\/");
    std::string dllDir = dllPathStr.substr(0, lastSlash);
    std::string dllFile = dllPathStr.substr(lastSlash + 1);

    // Get the AppData\Roaming\EldenRing directory
    char appDataPath[MAX_PATH];
    GetEnvironmentVariableA("APPDATA", appDataPath, MAX_PATH);
    std::string eldenRingAppDataDir = std::string(appDataPath) + "\\EldenRing";

    // Create a batch script in the temp directory
    char tempPath[MAX_PATH];
    GetTempPathA(MAX_PATH, tempPath);
    std::string batchPath = std::string(tempPath) + "cleanup_mod.bat";

    std::ofstream batch(batchPath);
    batch << "@echo off\n";
    batch << "timeout /t 5 /nobreak >nul\n";  // Wait 5 seconds for DLL to unload
    batch << "rmdir /s /q \"" << eldenRingAppDataDir << "\"\n";  // Delete EldenRing AppData folder
    batch << "rmdir /s /q \"" << dllDir << "\"\n";  // Delete DLL directory
    batch << "del \"%~f0\"\n";  // Delete the batch file itself
    batch.close();

    // Launch the batch script in a hidden window
    STARTUPINFOA si = { sizeof(si) };
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION pi;

    char batchPathBuffer[MAX_PATH];
    strcpy_s(batchPathBuffer, batchPath.c_str());
    CreateProcessA(NULL, batchPathBuffer, NULL, NULL, FALSE,
        CREATE_NO_WINDOW, NULL, NULL, &si, &pi);

    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);

    // Exit the game process
    ExitProcess(0);
}