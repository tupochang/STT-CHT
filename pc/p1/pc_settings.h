#pragma once

#include <atomic>
#include <algorithm>
#include <filesystem>
#include <windows.h>

namespace stt_pc {
inline const std::filesystem::path& settings_path() {
    static const auto path = [] {
        wchar_t exe[MAX_PATH]{};
        GetModuleFileNameW(nullptr, exe, MAX_PATH);
        return std::filesystem::path(exe).parent_path() / L"stt2001-settings.ini";
    }();
    return path;
}

inline int read_setting(const wchar_t* name, int fallback) {
    return static_cast<int>(GetPrivateProfileIntW(L"STT2001", name, fallback, settings_path().c_str()));
}

inline bool write_setting(const wchar_t* name, int value) {
    return WritePrivateProfileStringW(L"STT2001", name, std::to_wstring(value).c_str(), settings_path().c_str()) != 0;
}

inline std::atomic<bool>& chinese_dialogue() {
    static std::atomic<bool> value{read_setting(L"ChineseDialogue", 1) != 0};
    return value;
}

inline std::atomic<int>& dialogue_size() {
    static std::atomic<int> value{std::clamp(read_setting(L"DialogueSize", 100), 80, 110)};
    return value;
}
}
