// pch.cpp: source file corresponding to the pre-compiled header

#include "EldenRingMemory.h"
#include <Psapi.h>
#include <ctime>
#include <algorithm>
#include <bitset>

#pragma comment(lib, "psapi.lib")

// ============================================================================
// ELDEN RING LOGGER IMPLEMENTATION
// ============================================================================

ERLogger::ERLogger() {
    logFile = new std::ofstream();
    logMutex = new std::mutex();
    logFilePath = GetLogPath();
    logFile->open(logFilePath, std::ios::out | std::ios::app);
    if (logFile->is_open()) {
        *logFile << "\n========================================\n";
        *logFile << "Session started: " << GetTimestamp() << "\n";
        *logFile << "========================================\n";
        logFile->flush();
    }
}

ERLogger::~ERLogger() {
    if (logFile && logFile->is_open()) {
        *logFile << "========================================\n";
        *logFile << "Session ended: " << GetTimestamp() << "\n";
        *logFile << "========================================\n\n";
        logFile->close();
    }
    delete logFile;
    delete logMutex;
}

std::string ERLogger::GetTimestamp() {
    time_t now = time(nullptr);
    char buffer[26];
    ctime_s(buffer, sizeof(buffer), &now);
    buffer[24] = '\0';
    return std::string(buffer);
}

std::string ERLogger::GetLogPath() {
    char path[MAX_PATH];
    GetModuleFileNameA(NULL, path, MAX_PATH);
    std::string exePath(path);
    size_t pos = exePath.find_last_of("\\/");
    std::string directory = exePath.substr(0, pos);
    return directory + "\\EldenRingPositionMod.log";
}

void ERLogger::Log(const std::string& message) {
    std::lock_guard<std::mutex> lock(*logMutex);
    if (logFile->is_open()) {
        *logFile << "[" << GetTimestamp() << "] " << message;
        if (message.back() != '\n') {
            *logFile << "\n";
        }
        logFile->flush();
    }
    OutputDebugStringA(message.c_str());
}

void ERLogger::LogFormat(const char* format, ...) {
    char buffer[1024];
    va_list args;
    va_start(args, format);
    vsnprintf_s(buffer, sizeof(buffer), _TRUNCATE, format, args);
    va_end(args);
    Log(std::string(buffer));
}

std::string ERLogger::GetLogFilePath() const {
    return logFilePath;
}

// ============================================================================
// AOB SCANNER IMPLEMENTATION
// ============================================================================

AOBScanner::AOBScanner() : processHandle(nullptr), baseAddress(0), moduleSize(0),
textSectionAddr(0), textSectionSize(0) {}

std::vector<uint8_t> AOBScanner::HexStringToBytes(const std::string& hex) {
    std::vector<uint8_t> bytes;
    std::string cleanHex = hex;
    cleanHex.erase(std::remove(cleanHex.begin(), cleanHex.end(), ' '), cleanHex.end());

    for (size_t i = 0; i < cleanHex.length(); i += 2) {
        if (cleanHex[i] == '?' && cleanHex[i + 1] == '?') {
            bytes.push_back(0);
            continue;
        }
        std::string byteString = cleanHex.substr(i, 2);
        uint8_t byte = (uint8_t)strtol(byteString.c_str(), nullptr, 16);
        bytes.push_back(byte);
    }
    return bytes;
}

std::vector<bool> AOBScanner::HexStringToMask(const std::string& hex) {
    std::vector<bool> mask;
    std::string cleanHex = hex;
    cleanHex.erase(std::remove(cleanHex.begin(), cleanHex.end(), ' '), cleanHex.end());

    for (size_t i = 0; i < cleanHex.length(); i += 2) {
        mask.push_back(!(cleanHex[i] == '?' && cleanHex[i + 1] == '?'));
    }
    return mask;
}

int AOBScanner::FindPattern(const std::vector<uint8_t>& buffer, const std::vector<uint8_t>& pattern,
    const std::vector<bool>& mask, int startIndex) {
    for (size_t i = startIndex; i <= buffer.size() - pattern.size(); i++) {
        bool found = true;
        for (size_t j = 0; j < pattern.size(); j++) {
            if (mask[j] && buffer[i + j] != pattern[j]) {
                found = false;
                break;
            }
        }
        if (found) return (int)i;
    }
    return -1;
}

int32_t AOBScanner::ReadInt32FromBuffer(const std::vector<uint8_t>& buffer, size_t offset) {
    if (offset + 4 > buffer.size()) return 0;
    return *(int32_t*)(&buffer[offset]);
}

bool AOBScanner::FindTextSection() {
    IMAGE_DOS_HEADER dosHeader;
    SIZE_T bytesRead;
    if (!ReadProcessMemory(processHandle, (LPCVOID)baseAddress,
        &dosHeader, sizeof(dosHeader), &bytesRead)) {
        return false;
    }

    IMAGE_NT_HEADERS64 ntHeaders;
    if (!ReadProcessMemory(processHandle, (LPCVOID)(baseAddress + dosHeader.e_lfanew),
        &ntHeaders, sizeof(ntHeaders), &bytesRead)) {
        return false;
    }

    uintptr_t sectionHeaderAddr = baseAddress + dosHeader.e_lfanew + sizeof(IMAGE_NT_HEADERS64);

    for (int i = 0; i < ntHeaders.FileHeader.NumberOfSections; i++) {
        IMAGE_SECTION_HEADER sectionHeader;
        if (!ReadProcessMemory(processHandle, (LPCVOID)sectionHeaderAddr,
            &sectionHeader, sizeof(sectionHeader), &bytesRead)) {
            continue;
        }

        char sectionName[9] = { 0 };
        memcpy(sectionName, sectionHeader.Name, 8);

        if (strcmp(sectionName, ".text") == 0) {
            textSectionAddr = baseAddress + sectionHeader.VirtualAddress;
            textSectionSize = sectionHeader.Misc.VirtualSize;
            return true;
        }

        sectionHeaderAddr += sizeof(IMAGE_SECTION_HEADER);
    }
    return false;
}

bool AOBScanner::Initialize() {
    HMODULE hModule = GetModuleHandle(TEXT("eldenring.exe"));
    if (!hModule) return false;

    baseAddress = (uintptr_t)hModule;
    processHandle = GetCurrentProcess();

    MODULEINFO modInfo = {};
    if (!GetModuleInformation(processHandle, hModule, &modInfo, sizeof(MODULEINFO))) {
        return false;
    }

    moduleSize = modInfo.SizeOfImage;

    if (!FindTextSection()) return false;

    textSectionData.resize(textSectionSize);
    SIZE_T bytesRead;
    if (!ReadProcessMemory(processHandle, (LPCVOID)textSectionAddr,
        textSectionData.data(), textSectionSize, &bytesRead)) {
        return false;
    }

    return true;
}

int AOBScanner::ScanPattern(const std::string& pattern, const std::string& description,
    int readOffset, int nextInstOffset, int startIndex) {

    auto bytes = HexStringToBytes(pattern);
    auto mask = HexStringToMask(pattern);

    int index = FindPattern(textSectionData, bytes, mask, startIndex);

    if (index < 0) {
        if (g_ERLogger) {
            g_ERLogger->LogFormat("Pattern not found: %s", description.c_str());
        }
        return -1;
    }

    int rva = index + (int)(textSectionAddr - baseAddress);

    if (g_ERLogger) {
        g_ERLogger->LogFormat("%s found at RVA: 0x%X", description.c_str(), rva);
    }

    if (readOffset >= 0) {
        int32_t value = ReadInt32FromBuffer(textSectionData, index + readOffset);

        if (nextInstOffset >= 0) {
            int finalOffset = rva + nextInstOffset + value;
            if (g_ERLogger) {
                g_ERLogger->LogFormat("  -> Final offset: 0x%X", finalOffset);
            }
            return finalOffset;
        }
        return value;
    }

    return rva;
}

uintptr_t AOBScanner::GetBaseAddress() const {
    return baseAddress;
}

// ============================================================================
// ELDEN RING MEMORY IMPLEMENTATION
// ============================================================================

EldenRingMemory::EldenRingMemory() : baseAddress(0), processHandle(nullptr),
worldChrManOff(-1), worldChrManPlayerOff(0),
mapIDinPlayerIns(0), pgDataOffset(0),
chrSetOffset(0), noDeathOffset(0), godModeEnabled(false) {}


template<typename T>
T EldenRingMemory::ReadMemory(uintptr_t address) {
    T value = {};
    SIZE_T bytesRead = 0;

    // CRITICAL FIX: Check if ReadProcessMemory succeeded
    // This prevents crashes when reading invalid memory during game initialization
    if (!ReadProcessMemory(processHandle, (LPCVOID)address, &value, sizeof(T), &bytesRead) ||
        bytesRead != sizeof(T)) {
        // Return zero-initialized value on failure (silent failure like ER Tool)
        return T{};
    }

    return value;
}

template<typename T>
void EldenRingMemory::WriteMemory(uintptr_t address, T value) {
    SIZE_T bytesWritten;
    WriteProcessMemory(processHandle, (LPVOID)address, &value, sizeof(T), &bytesWritten);
}
uintptr_t EldenRingMemory::GetPlayerInsPtr() {
    if (worldChrManOff < 0) return 0;

    uintptr_t worldChrManPtr = ReadMemory<uintptr_t>(baseAddress + worldChrManOff);
    if (!worldChrManPtr) return 0;

    uintptr_t playerInsPtr = ReadMemory<uintptr_t>(worldChrManPtr + worldChrManPlayerOff);
    return playerInsPtr;
}

bool EldenRingMemory::Initialize() {
    baseAddress = (uintptr_t)GetModuleHandle(TEXT("eldenring.exe"));
    if (!baseAddress) return false;

    processHandle = GetCurrentProcess();
    return true;
}

bool EldenRingMemory::ScanOffsets() {
    if (g_ERLogger) {
        g_ERLogger->Log("Starting AOB scan...");
    }

    AOBScanner scanner;
    if (!scanner.Initialize()) {
        if (g_ERLogger) {
            g_ERLogger->Log("Failed to initialize AOB scanner");
        }
        return false;
    }

    // Scan for WorldChrMan
    worldChrManOff = scanner.ScanPattern(
        "E8 ?? ?? ?? ?? 48 8B 05 ?? ?? ?? ?? 4C 8B A8 ?? ?? ?? ?? 4D 85 ED 0F 84 ?? ?? ?? ??",
        "WorldChrMan (CS::WorldChrManImp)",
        5 + 3, 5 + 3 + 4, 1800000
    );

    // Scan for WorldChrMan Player Offset
    int playerOffResult = scanner.ScanPattern(
        "E8 ?? ?? ?? ?? 48 8B 05 ?? ?? ?? ?? 4C 8B A8 ?? ?? ?? ?? 4D 85 ED 0F 84 ?? ?? ?? ??",
        "WorldChrMan Player Offset",
        5 + 7 + 3, -1, 1800000
    );
    if (playerOffResult > 0) {
        worldChrManPlayerOff = (uint32_t)playerOffResult;
    }

    // Scan for Map ID offset
    int mapIDResult = scanner.ScanPattern(
        "C7 83 ?? ?? 00 00 FF FF FF FF 0F 28 0D ?? ?? ?? ?? 66 0F 7F 4D ?? F2 0F 11 8B ?? ?? 00 00",
        "Map ID in PlayerIns",
        2, -1, 6300000
    );
    if (mapIDResult > 0) {
        mapIDinPlayerIns = (uint32_t)mapIDResult;
    }

    // Scan for PGData offset
    int pgDataResult = scanner.ScanPattern(
        "48 8B 81 ?? ?? 00 00 48 C7 02 FF FF FF FF 48 85 C0 74 0A 48 8B 80 ?? ?? 00 00 48 89 02 48 8B C2",
        "PGData Offset",
        3, -1, 6400000
    );
    if (pgDataResult > 0) {
        pgDataOffset = (uint32_t)pgDataResult;
    }

    // Scan for ChrSet offset
    int chrSetResult = scanner.ScanPattern(
        "48 8B 8C FE ?? ?? ?? 00 48 85 C9 74 ?? 4C 8B 01 8B D0 41 FF 50 ?? 48 8B 7C 24 ?? 48 8B 5C 24 ?? 48 83 C4 ??",
        "ChrSet Offset",
        4, -1, 5000000
    );
    if (chrSetResult > 0) {
        chrSetOffset = (uint32_t)chrSetResult;
    }

    // Scan for No Death offset
    int noDeathResult = scanner.ScanPattern(
        "48 83 EC 20 F6 81 ?? ?? 00 00 01 48 8B D9 74 08",
        "No Death Offset",
        4 + 2, -1, 4200000
    );
    if (noDeathResult > 0) {
        noDeathOffset = (uint32_t)noDeathResult;
    }

    if (g_ERLogger) {
        g_ERLogger->Log("\nAOB Scan Results:");
        g_ERLogger->LogFormat("  worldChrManOff:       0x%X", worldChrManOff);
        g_ERLogger->LogFormat("  worldChrManPlayerOff: 0x%X", worldChrManPlayerOff);
        g_ERLogger->LogFormat("  mapIDinPlayerIns:     0x%X", mapIDinPlayerIns);
        g_ERLogger->LogFormat("  pgDataOffset:         0x%X", pgDataOffset);
        g_ERLogger->LogFormat("  chrSetOffset:         0x%X", chrSetOffset);
        g_ERLogger->LogFormat("  noDeathOffset:        0x%X\n", noDeathOffset);
    }

    return (worldChrManOff > 0);
}


bool EldenRingMemory::IsGameLoaded() {
    if (!baseAddress || worldChrManOff < 0) return false;

    uintptr_t playerInsPtr = GetPlayerInsPtr();
    if (!playerInsPtr) return false;

    const uintptr_t SANE_MINIMUM = 0x700000000000;
    const uintptr_t SANE_MAXIMUM = 0x800000000000;

    return (playerInsPtr >= SANE_MINIMUM && playerInsPtr < SANE_MAXIMUM);
}

bool EldenRingMemory::IsInitialized() const {
    return (baseAddress != 0 && worldChrManOff > 0);
}



// ============================================================================
// PLAYER STATS FUNCTIONS
// ============================================================================

int EldenRingMemory::GetPlayerHP() {
    if (!baseAddress || worldChrManOff < 0) return 0;

    uintptr_t playerInsPtr = GetPlayerInsPtr();
    if (!playerInsPtr) return 0;

    // Navigate to CS::CSChrDataModule
    // PlayerIns + 0x190 -> Modules
    // Modules + 0x0 -> CS::CSChrDataModule
    uintptr_t modulesPtr = ReadMemory<uintptr_t>(playerInsPtr + modulesOffset);
    if (!modulesPtr) return 0;

    uintptr_t chrDataModulePtr = ReadMemory<uintptr_t>(modulesPtr + 0x0);
    if (!chrDataModulePtr) return 0;

    // HP is at offset 0x138 in CS::CSChrDataModule
    int hp = ReadMemory<int>(chrDataModulePtr + 0x138);
    return hp;
}

int EldenRingMemory::GetPlayerMaxHP() {
    if (!baseAddress || worldChrManOff < 0) return 0;

    uintptr_t playerInsPtr = GetPlayerInsPtr();
    if (!playerInsPtr) return 0;

    uintptr_t modulesPtr = ReadMemory<uintptr_t>(playerInsPtr + modulesOffset);
    if (!modulesPtr) return 0;

    uintptr_t chrDataModulePtr = ReadMemory<uintptr_t>(modulesPtr + 0x0);
    if (!chrDataModulePtr) return 0;

    // Max HP is at offset 0x13C in CS::CSChrDataModule (right after HP)
    int maxHp = ReadMemory<int>(chrDataModulePtr + 0x13C);
    return maxHp;
}


void EldenRingMemory::DebugPlayerHPAddress() {
    if (!baseAddress || worldChrManOff < 0) return;

    uintptr_t playerInsPtr = GetPlayerInsPtr();
    if (!playerInsPtr) return;

    uintptr_t modulesPtr = ReadMemory<uintptr_t>(playerInsPtr + modulesOffset);
    if (!modulesPtr) return;

    uintptr_t chrDataModulePtr = ReadMemory<uintptr_t>(modulesPtr + 0x0);
    if (!chrDataModulePtr) return;

    int currentHp = ReadMemory<int>(chrDataModulePtr + 0x138);
    int maxHp = ReadMemory<int>(chrDataModulePtr + 0x13C);

    if (g_ERLogger) {
        g_ERLogger->Log("=== HP Debug Info ===");
        g_ERLogger->LogFormat("PlayerIns:        0x%llX", (unsigned long long)playerInsPtr);
        g_ERLogger->LogFormat("Modules:          0x%llX", (unsigned long long)modulesPtr);
        g_ERLogger->LogFormat("ChrDataModule:    0x%llX", (unsigned long long)chrDataModulePtr);
        g_ERLogger->LogFormat("HP Address:       0x%llX", (unsigned long long)(chrDataModulePtr + 0x138));
        g_ERLogger->LogFormat("Current HP:       %d", currentHp);
        g_ERLogger->LogFormat("Max HP:           %d", maxHp);
        g_ERLogger->Log("===================");
    }
}