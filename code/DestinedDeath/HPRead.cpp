/*#include "HPRead.h"
#include "Memory.h" // pattern scanner here
#include <Windows.h>

bool HPReader::IsPlayerLoaded() {
    // 1. Ensure our pattern-based pointer is resolved
    if (!ResolveChrGameData()) return false;

    // 2. Get WorldChrMan base (Note: You may need to update this offset for v1.17!)
    uintptr_t baseAddr = GetModuleBase("eldenring.exe");
    uintptr_t worldChrManPtr = 0;

    // Use SafeRead to avoid crashing if the offset is wrong
    if (!SafeRead<uintptr_t>(baseAddr + 0x3C69D38, worldChrManPtr) || !worldChrManPtr) {
        return false;
    }

    // 3. Check for LocalPlayer (Usually at +0x10850)
    uintptr_t localPlayer = 0;
    if (!SafeRead<uintptr_t>(worldChrManPtr + 0x10850, localPlayer) || !localPlayer) {
        return false;
    }

    // 4. Verify HP is not zero (helps detect if character is dying/respawning)
    uint32_t currentHP = 0;
    if (!SafeRead<uint32_t>(g_ChrGameData + 0x10, currentHP)) return false;

    return (currentHP > 0);
}

bool HPReader::ResolveChrGameData() {
    if (g_ChrGameData) return true;

    // Pattern for GameDataMan
    const char* pattern = "\x48\x8B\x05\x00\x00\x00\x00\x48\x85\xC0\x74\x05\x48\x8B\x40\x58\xC3\xC3";
    const char* mask = "xxx????xxxxxxxxxx";

    uintptr_t addr = PatternScan("eldenring.exe", pattern, mask);
    if (!addr) return false;

    // Resolve the RIP-relative address
    uintptr_t gameDataManBase = addr + *reinterpret_cast<int32_t*>(addr + 3) + 7;
    uintptr_t gameDataManPtr = *reinterpret_cast<uintptr_t*>(gameDataManBase);

    if (gameDataManPtr) {
        // ChrGameData is at +0x8
        g_ChrGameData = *reinterpret_cast<uintptr_t*>(gameDataManPtr + 0x8);
    }

    return g_ChrGameData != 0;
}

PlayerStats HPReader::GetStats() {
    PlayerStats stats;

    if (!ResolveChrGameData()) return stats;

    // Wrap in a basic SEH block to prevent game crashes if memory shifts
    __try {
        stats.currentHP = *reinterpret_cast<uint32_t*>(g_ChrGameData + 0x10);
        stats.isValid = true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        stats.isValid = false;
        g_ChrGameData = 0; // Force re-scan on next frame
    }

    return stats;
}*/