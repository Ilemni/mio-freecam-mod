// dllmain.cpp : Defines the entry point for the DLL application.
#include "freecam.h"
#include "mio-modding-api.h"

#include "Windows.h"

char* modId;

void LogMessage(const char* message) {
    ModAPI::Util::LogMessage(modId, message);
}

extern "C" __declspec(dllexport) void ModInit(char* id) {
    modId = id;
    CreateThread(nullptr, 0, Freecam, nullptr, 0, nullptr);
}

BOOL APIENTRY DllMain(HMODULE, DWORD, LPVOID) {
    return TRUE;
}
