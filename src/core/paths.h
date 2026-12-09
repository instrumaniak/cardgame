// src/core/paths.h — shipped-asset and savedata path abstractions
#pragma once

#include <array>
#include <string>
#include <string_view>

namespace game {

inline constexpr std::string_view kSaveFileName = "save.json";
inline constexpr std::string_view kAssetRoot = "assets";
inline constexpr std::string_view kAppName = "Drop the Volunteer";
inline constexpr std::string_view kAndroidPackage = "com.dropvolunteer.cardgame";
inline constexpr std::string_view kAndroidLibName = "main";
inline constexpr std::array<std::string_view, 2> kSupportedAbis = {
  "arm64-v8a",
  "armeabi-v7a",
};

// Map a repository asset reference ("assets/img/cards.png") to a readable path.
// Android strips the "assets/" prefix: AAssetManager_open takes paths
// relative to the APK assets root ("img/cards.png") — verified on device.
std::string assetRoot();
std::string assetPath(const std::string& relative);

// Savedata is app-private on Android; desktop keeps compatible CWD save.json.
// Returns an empty string when an Android app-private root cannot be verified.
std::string saveFilePath();

} // namespace game
