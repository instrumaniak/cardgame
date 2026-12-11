// src/core/resource.cpp — ResourceManager implementation
// Precondition: InitAudioDevice() must be called before loadAll()
#include "core/resource.h"

#include "core/paths.h"
#include "logic/sfx_synth.h"
#include "raylib.h"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <cstring>
#include <string>

namespace game {

namespace {

std::string keyFromPath(const std::string& path) {
  // "assets/img/cards.png" → "cards"
  const char* name = GetFileNameWithoutExt(path.c_str());
  return name ? std::string(name) : "";
}

#ifndef PLATFORM_ANDROID
std::string extFromPath(const std::string& path) {
  // "assets/img/cards.png" → "png"
  const char* ext = GetFileExtension(path.c_str());
  return ext ? std::string(ext + 1) : "";
}
#endif

bool validTexture(const Texture2D& tex) {
  return tex.id != 0 && tex.width > 0 && tex.height > 0;
}

bool validFont(const Font& font) {
  if (font.texture.id == 0 || font.glyphCount <= 0 || font.recs == nullptr) {
    return false;
  }
  // raylib's LoadFont falls back to the built-in default font on failure;
  // that must never pass as a successful (re)load of a real font file.
  Font fallback = GetFontDefault();
  return fallback.texture.id == 0 || font.texture.id != fallback.texture.id;
}

bool validSound(const Sound& snd) {
  return snd.stream.buffer != nullptr && snd.frameCount > 0;
}

// Synthesizes one stem and converts it to a raylib Sound via
// LoadSoundFromWave (T046). The Wave buffer must be malloc-owned
// (raylib's Wave ownership is malloc/free — the one sanctioned use of
// malloc here) and is freed with UnloadWave immediately after the
// call, which copies/converts it into the device-format Sound.
// Precondition: InitAudioDevice() has run (see the file header),
// because the conversion targets the audio device format.
Sound loadSynthesizedSound(const std::string& stem) {
  const std::vector<std::int16_t> pcm = logic::synthesizeSfx(stem);
  if (pcm.empty()) {
    return Sound{};
  }
  void* data = std::malloc(pcm.size() * sizeof(std::int16_t));
  if (data == nullptr) {
    return Sound{};
  }
  std::memcpy(data, pcm.data(), pcm.size() * sizeof(std::int16_t));
  // Positional init in raylib's declaration order (frameCount,
  // sampleRate, sampleSize, channels, data): designated initializers
  // would be a C++20 extension under this project's C++17 setting.
  Wave wave{
    static_cast<unsigned int>(pcm.size()),
    static_cast<unsigned int>(logic::kSynthSampleRate),
    16u,
    1u,
    data,
  };
  Sound snd = LoadSoundFromWave(wave);
  UnloadWave(wave);
  if (!validSound(snd)) {
    // A failed conversion can still own an audio buffer (buffer
    // allocated, frame count zero): release it here so neither caller
    // leaks it. UnloadSound on a zero Sound is a no-op in raylib.
    UnloadSound(snd);
    return Sound{};
  }
  return snd;
}

void warnAsset(const char* kind, const std::string& path, const char* detail) {
  TraceLog(LOG_WARNING, "RESOURCE: %s %s asset [%s]", detail, kind, path.c_str());
}

void recordMissingLookup(std::vector<std::string>& lookups, const std::string& kindKey) {
  if (lookups.size() < 256 && std::find(lookups.begin(), lookups.end(), kindKey) == lookups.end()) {
    lookups.push_back(kindKey);
  }
}

#ifdef PLATFORM_ANDROID
// Checked-in explicit manifest (option 1 in T036). The packaging script
// verifies every entry exists in the APK, probes for unlisted assets, and
// rejects duplicate basenames. Paths use the identity APK mapping.
constexpr std::array<const char*, 22> kAndroidTextures = {
  "assets/img/biome-frame.png",
  "assets/img/bubble.png",
  "assets/img/card-back.png",
  "assets/img/card-bg-deco-no-value-dark.png",
  "assets/img/card-bg-deco-no-value.png",
  "assets/img/card-bg-deco.png",
  "assets/img/card-frame-brown.png",
  "assets/img/card-frame-gray.png",
  "assets/img/card-frame-orange.png",
  "assets/img/card-frame-purple.png",
  "assets/img/card-frame-red.png",
  "assets/img/card-frame-yellow.png",
  "assets/img/cards.png",
  "assets/img/chest-frame.png",
  "assets/img/click.png",
  "assets/img/hero-frame.png",
  "assets/img/hit.png",
  "assets/img/icons.png",
  "assets/img/light-frame.png",
  "assets/img/pointer.png",
  "assets/img/shards.png",
  "assets/img/shield-stat.png",
};

constexpr std::array<const char*, 2> kAndroidFonts = {
  "assets/fonts/PearSoda.ttf",
  "assets/fonts/Zepto-Regular.ttf",
};
#endif

} // anonymous namespace

void ResourceManager::recordFailure(
  const std::string& kind, const std::string& path, const std::string& detail
) {
  ResourceFailure failure{kind, keyFromPath(path), path, detail};
  // Dedupe exact repeats and cap growth (repeated F8 on a corrupt asset
  // must not grow this list without bound in a long lab session).
  for (const auto& existing : _failures) {
    if (
      existing.kind == failure.kind && existing.key == failure.key &&
      existing.path == failure.path && existing.detail == failure.detail
    ) {
      return;
    }
  }
  if (_failures.size() >= 512) {
    _failures.erase(_failures.begin());
  }
  _failures.push_back(failure);
}

void ResourceManager::loadAll() {
#ifdef PLATFORM_ANDROID
  // APK assets are not real directories: never LoadDirectoryFiles on Android.
  for (const char* rawPath : kAndroidTextures) {
    const std::string path = assetPath(rawPath);
    const std::string key = keyFromPath(path);
    if (_textures.count(key) != 0) {
      warnAsset("texture", path, "duplicate key for");
      recordFailure("texture", path, "duplicate key for");
      continue;
    }
    Texture2D tex = LoadTexture(path.c_str());
    if (!validTexture(tex)) {
      warnAsset("texture", path, "failed to load");
      recordFailure("texture", path, "failed to load");
      continue;
    }
    _textures[key] = tex;
#ifdef CARDGAME_DEBUG_TOOLS
    _texturePaths[key] = path;
#endif
  }

  for (const char* rawPath : kAndroidFonts) {
    const std::string path = assetPath(rawPath);
    const std::string key = keyFromPath(path);
    if (_fonts.count(key) != 0) {
      warnAsset("font", path, "duplicate key for");
      recordFailure("font", path, "duplicate key for");
      continue;
    }
    Font font = LoadFont(path.c_str());
    if (!validFont(font)) {
      warnAsset("font", path, "failed to load");
      recordFailure("font", path, "failed to load");
      continue;
    }
    _fonts[key] = font;
#ifdef CARDGAME_DEBUG_TOOLS
    _fontPaths[key] = path;
#endif
  }
#else
  const std::string imgDir = assetPath("assets/img");
  FilePathList imgFiles = LoadDirectoryFiles(imgDir.c_str());
  for (unsigned int i = 0; i < imgFiles.count; i++) {
    std::string path = imgFiles.paths[i];
    if (extFromPath(path) != "png") {
      continue;
    }
    std::string key = keyFromPath(path);
    if (_textures.count(key) != 0) {
      warnAsset("texture", path, "duplicate key for");
      recordFailure("texture", path, "duplicate key for");
      continue;
    }
    Texture2D tex = LoadTexture(path.c_str());
    if (!validTexture(tex)) {
      warnAsset("texture", path, "failed to load");
      recordFailure("texture", path, "failed to load");
      continue;
    }
    _textures[key] = tex;
#ifdef CARDGAME_DEBUG_TOOLS
    _texturePaths[key] = path;
#endif
  }
  UnloadDirectoryFiles(imgFiles);

  const std::string fntDir = assetPath("assets/fonts");
  FilePathList fntFiles = LoadDirectoryFiles(fntDir.c_str());
  for (unsigned int i = 0; i < fntFiles.count; i++) {
    std::string path = fntFiles.paths[i];
    if (extFromPath(path) != "ttf") {
      continue;
    }
    std::string key = keyFromPath(path);
    if (_fonts.count(key) != 0) {
      warnAsset("font", path, "duplicate key for");
      recordFailure("font", path, "duplicate key for");
      continue;
    }
    Font font = LoadFont(path.c_str());
    if (!validFont(font)) {
      warnAsset("font", path, "failed to load");
      recordFailure("font", path, "failed to load");
      continue;
    }
    _fonts[key] = font;
#ifdef CARDGAME_DEBUG_TOOLS
    _fontPaths[key] = path;
#endif
  }
  UnloadDirectoryFiles(fntFiles);
#endif

  // Sounds are synthesized in-process (T046): one platform-independent
  // loop for desktop and Android, no audio files are shipped or read.
  // The stem doubles as the failure-record path/key (recordFailure
  // derives the key from it via keyFromPath).
  for (const logic::SynthInfo& info : logic::synthInfos()) {
    const std::string key = info.stem;
    if (_sounds.count(key) != 0) {
      warnAsset("sound", key, "duplicate key for");
      recordFailure("sound", key, "duplicate key for");
      continue;
    }
    Sound snd = loadSynthesizedSound(key);
    if (!validSound(snd)) {
      warnAsset("sound", key, "failed to load");
      recordFailure("sound", key, "failed to load");
      continue;
    }
    _sounds[key] = snd;
  }
}

void ResourceManager::unloadAll() {
  for (auto& [key, tex] : _textures) {
    UnloadTexture(tex);
  }
  _textures.clear();

  for (auto& [key, snd] : _sounds) {
    UnloadSound(snd);
  }
  _sounds.clear();

  for (auto& [key, font] : _fonts) {
    UnloadFont(font);
  }
  _fonts.clear();
}

const Texture2D& ResourceManager::tex(const std::string& key) const {
  auto it = _textures.find(key);
  if (it == _textures.end()) {
    recordMissingLookup(_missingLookups, "texture:" + key);
    TraceLog(LOG_WARNING, "RESOURCE: missing texture key [%s]", key.c_str());
    static const Texture2D empty{};
    return empty;
  }
  return it->second;
}

const Sound& ResourceManager::snd(const std::string& key) const {
  auto it = _sounds.find(key);
  if (it == _sounds.end()) {
    recordMissingLookup(_missingLookups, "sound:" + key);
    TraceLog(LOG_WARNING, "RESOURCE: missing sound key [%s]", key.c_str());
    static const Sound empty{};
    return empty;
  }
  return it->second;
}

const Font& ResourceManager::fnt(const std::string& key) const {
  auto it = _fonts.find(key);
  if (it == _fonts.end()) {
    recordMissingLookup(_missingLookups, "font:" + key);
    TraceLog(LOG_WARNING, "RESOURCE: missing font key [%s]", key.c_str());
    static const Font empty{};
    return empty;
  }
  return it->second;
}

bool ResourceManager::hasTex(const std::string& key) const {
  return _textures.find(key) != _textures.end();
}

bool ResourceManager::hasSnd(const std::string& key) const {
  return _sounds.find(key) != _sounds.end();
}

bool ResourceManager::hasFnt(const std::string& key) const {
  return _fonts.find(key) != _fonts.end();
}

#ifdef CARDGAME_DEBUG_TOOLS
namespace {

std::vector<std::string> sortedKeys(const std::vector<std::string>& keys) {
  std::vector<std::string> result = keys;
  std::sort(result.begin(), result.end());
  return result;
}

template <typename T>
std::vector<std::string> keysOf(const std::unordered_map<std::string, T>& map) {
  std::vector<std::string> keys;
  keys.reserve(map.size());
  for (const auto& [key, value] : map) {
    (void)value;
    keys.push_back(key);
  }
  return sortedKeys(keys);
}

} // anonymous namespace

std::vector<std::string> ResourceManager::textureKeys() const {
  return keysOf(_textures);
}

std::vector<std::string> ResourceManager::soundKeys() const {
  return keysOf(_sounds);
}

std::vector<std::string> ResourceManager::fontKeys() const {
  return keysOf(_fonts);
}

bool ResourceManager::reloadTexture(const std::string& key) {
#ifdef PLATFORM_ANDROID
  (void)key;
  return false; // APK assets are not reloadable files
#else
  auto pathIt = _texturePaths.find(key);
  auto texIt = _textures.find(key);
  if (pathIt == _texturePaths.end() || texIt == _textures.end()) {
    return false;
  }
  Texture2D fresh = LoadTexture(pathIt->second.c_str());
  if (!validTexture(fresh)) {
    warnAsset("texture", pathIt->second, "failed to reload");
    recordFailure("texture", pathIt->second, "failed to reload (kept last good)");
    return false;
  }
  Texture2D old = texIt->second;
  texIt->second = fresh;
  UnloadTexture(old);
  return true;
#endif
}

bool ResourceManager::reloadSound(const std::string& key) {
  // Synthesized sounds have no source file: a reload re-renders the
  // stem (deterministic, so this swaps in an identical buffer). This
  // block is compiled only into desktop lab builds (CARDGAME_DEBUG_TOOLS
  // is fatal on Android). Keep-last-good on failure, as with file
  // reloads. The key doubles as the failure-record path (keyFromPath
  // recovers the stem). Note: raylib's StopSound is a hard cut with no
  // fade, so a reload during playback truncates the old sound — the
  // same behavior as the pre-T046 file reload (debug-only path).
  auto sndIt = _sounds.find(key);
  if (sndIt == _sounds.end()) {
    return false;
  }
  Sound fresh = loadSynthesizedSound(key);
  if (!validSound(fresh)) {
    warnAsset("sound", key, "failed to reload");
    recordFailure("sound", key, "failed to reload (kept last good)");
    return false;
  }
  Sound old = sndIt->second;
  sndIt->second = fresh;
  StopSound(old);
  UnloadSound(old);
  return true;
}

bool ResourceManager::reloadFont(const std::string& key) {
#ifdef PLATFORM_ANDROID
  (void)key;
  return false;
#else
  auto pathIt = _fontPaths.find(key);
  auto fntIt = _fonts.find(key);
  if (pathIt == _fontPaths.end() || fntIt == _fonts.end()) {
    return false;
  }
  Font fresh = LoadFont(pathIt->second.c_str());
  if (!validFont(fresh)) {
    warnAsset("font", pathIt->second, "failed to reload");
    recordFailure("font", pathIt->second, "failed to reload (kept last good)");
    return false;
  }
  Font old = fntIt->second;
  fntIt->second = fresh;
  UnloadFont(old);
  return true;
#endif
}

bool ResourceManager::reloadByPath(const std::string& path) {
#ifdef PLATFORM_ANDROID
  (void)path;
  return false;
#else
  std::string ext = extFromPath(path);
  std::string key = keyFromPath(path);
  if (ext == "png") {
    return reloadTexture(key);
  }
  // No ".mp3" branch: audio is re-rendered by stem via reloadSound,
  // never watched or loaded from a file path.
  if (ext == "ttf") {
    return reloadFont(key);
  }
  return false;
#endif
}

#endif // CARDGAME_DEBUG_TOOLS

} // namespace game
