#pragma once

#include <Windows.h>
#include <string>
#include <vector>
#include <fstream>
#include <mutex>



// ============================================================================
// ELDEN RING LOGGER CLASS
// ============================================================================

class ERLogger {
private:
    std::ofstream* logFile;
    std::mutex* logMutex;
    std::string logFilePath;

    std::string GetTimestamp();
    std::string GetLogPath();

public:
    ERLogger();
    ~ERLogger();

    void Log(const std::string& message);
    void LogFormat(const char* format, ...);
    std::string GetLogFilePath() const;
};

// ============================================================================
// AOB SCANNER CLASS
// ============================================================================

class AOBScanner {
private:
    HANDLE processHandle;
    uintptr_t baseAddress;
    size_t moduleSize;

    uintptr_t textSectionAddr;
    size_t textSectionSize;
    std::vector<uint8_t> textSectionData;

    std::vector<uint8_t> HexStringToBytes(const std::string& hex);
    std::vector<bool> HexStringToMask(const std::string& hex);
    int FindPattern(const std::vector<uint8_t>& buffer, const std::vector<uint8_t>& pattern,
        const std::vector<bool>& mask, int startIndex = 0);
    int32_t ReadInt32FromBuffer(const std::vector<uint8_t>& buffer, size_t offset);
    bool FindTextSection();

public:
    AOBScanner();
    bool Initialize();
    int ScanPattern(const std::string& pattern, const std::string& description,
        int readOffset = -1, int nextInstOffset = -1, int startIndex = 0);
    uintptr_t GetBaseAddress() const;
};

// ============================================================================
// ELDEN RING MEMORY CLASS
// ============================================================================

class EldenRingMemory {
private:
    uintptr_t baseAddress;
    HANDLE processHandle;

    // Scanned offsets
    int worldChrManOff;
    uint32_t worldChrManPlayerOff;
    uint32_t mapIDinPlayerIns;
    uint32_t pgDataOffset;
    uint32_t chrSetOffset;
    uint32_t noDeathOffset;

    // God mode flag - simple boolean approach
    bool godModeEnabled;

    // Static offsets (stable across patches)
    static const uint32_t modulesOffset = 0x190;
    static const uint32_t physicsModuleOffset = 0x68;
    

    template<typename T>
    T ReadMemory(uintptr_t address);

    template<typename T>
    void WriteMemory(uintptr_t address, T value);

    uintptr_t GetPlayerInsPtr();

public:
    EldenRingMemory();
    bool Initialize();
    bool ScanOffsets();


    bool IsGameLoaded();
    bool IsInitialized() const;


    // Player stats functions
    int GetPlayerHP();
    int GetPlayerMaxHP();

    void DebugPlayerHPAddress(); // Debug function to verify address
};

// ============================================================================
// GLOBAL EXPORTS
// ============================================================================

extern ERLogger* g_ERLogger;
extern EldenRingMemory g_Memory;