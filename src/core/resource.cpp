// src/core/resource.cpp — ResourceManager implementation
// Precondition: InitAudioDevice() must be called before loadAll()
#include "core/resource.h"

#include "core/paths.h"
#include "raylib.h"

#include <array>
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
  return font.texture.id != 0 && font.glyphCount > 0;
}

bool validSound(const Sound& snd) {
  return snd.stream.buffer != nullptr && snd.frameCount > 0;
}

void warnAsset(const char* kind, const std::string& path, const char* detail) {
  TraceLog(LOG_WARNING, "RESOURCE: %s %s asset [%s]", detail, kind, path.c_str());
}

#ifdef PLATFORM_ANDROID
// Checked-in explicit manifest (option 1 in T036). The packaging script
// verifies every entry exists in the APK, probes for unlisted assets, and
// rejects duplicate basenames. Paths use the identity APK mapping.
constexpr std::array<const char*, 20> kAndroidTextures = {
  "assets/img/biome-frame.png",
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
};

constexpr std::array<const char*, 8> kAndroidSounds = {
  "assets/audio/chest.mp3",
  "assets/audio/coins.mp3",
  "assets/audio/deal-card.mp3",
  "assets/audio/equip.mp3",
  "assets/audio/hit.mp3",
  "assets/audio/lose.mp3",
  "assets/audio/shield.mp3",
  "assets/audio/win.mp3",
};

constexpr std::array<const char*, 2> kAndroidFonts = {
  "assets/fonts/PearSoda.ttf",
  "assets/fonts/Zepto-Regular.ttf",
};
#endif

} // anonymous namespace

void ResourceManager::loadAll() {
#ifdef PLATFORM_ANDROID
  // APK assets are not real directories: never LoadDirectoryFiles on Android.
  for (const char* rawPath : kAndroidTextures) {
    const std::string path = assetPath(rawPath);
    const std::string key = keyFromPath(path);
    if (_textures.count(key) != 0) {
      warnAsset("texture", path, "duplicate key for");
      continue;
    }
    Texture2D tex = LoadTexture(path.c_str());
    if (!validTexture(tex)) {
      warnAsset("texture", path, "failed to load");
      continue;
    }
    _textures[key] = tex;
  }

  for (const char* rawPath : kAndroidSounds) {
    const std::string path = assetPath(rawPath);
    const std::string key = keyFromPath(path);
    if (_sounds.count(key) != 0) {
      warnAsset("sound", path, "duplicate key for");
      continue;
    }
    Sound snd = LoadSound(path.c_str());
    if (!validSound(snd)) {
      warnAsset("sound", path, "failed to load");
      continue;
    }
    _sounds[key] = snd;
  }

  for (const char* rawPath : kAndroidFonts) {
    const std::string path = assetPath(rawPath);
    const std::string key = keyFromPath(path);
    if (_fonts.count(key) != 0) {
      warnAsset("font", path, "duplicate key for");
      continue;
    }
    Font font = LoadFont(path.c_str());
    if (!validFont(font)) {
      warnAsset("font", path, "failed to load");
      continue;
    }
    _fonts[key] = font;
  }
  return;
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
      continue;
    }
    Texture2D tex = LoadTexture(path.c_str());
    if (!validTexture(tex)) {
      warnAsset("texture", path, "failed to load");
      continue;
    }
    _textures[key] = tex;
  }
  UnloadDirectoryFiles(imgFiles);

  const std::string sndDir = assetPath("assets/audio");
  FilePathList sndFiles = LoadDirectoryFiles(sndDir.c_str());
  for (unsigned int i = 0; i < sndFiles.count; i++) {
    std::string path = sndFiles.paths[i];
    if (extFromPath(path) != "mp3") {
      continue;
    }
    std::string key = keyFromPath(path);
    if (_sounds.count(key) != 0) {
      warnAsset("sound", path, "duplicate key for");
      continue;
    }
    Sound snd = LoadSound(path.c_str());
    if (!validSound(snd)) {
      warnAsset("sound", path, "failed to load");
      continue;
    }
    _sounds[key] = snd;
  }
  UnloadDirectoryFiles(sndFiles);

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
      continue;
    }
    Font font = LoadFont(path.c_str());
    if (!validFont(font)) {
      warnAsset("font", path, "failed to load");
      continue;
    }
    _fonts[key] = font;
  }
  UnloadDirectoryFiles(fntFiles);
#endif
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
    TraceLog(LOG_WARNING, "RESOURCE: missing texture key [%s]", key.c_str());
    static const Texture2D empty{};
    return empty;
  }
  return it->second;
}

const Sound& ResourceManager::snd(const std::string& key) const {
  auto it = _sounds.find(key);
  if (it == _sounds.end()) {
    TraceLog(LOG_WARNING, "RESOURCE: missing sound key [%s]", key.c_str());
    static const Sound empty{};
    return empty;
  }
  return it->second;
}

const Font& ResourceManager::fnt(const std::string& key) const {
  auto it = _fonts.find(key);
  if (it == _fonts.end()) {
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

} // namespace game
