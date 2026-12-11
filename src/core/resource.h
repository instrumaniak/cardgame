// src/core/resource.h — Flyweight resource cache for textures, sounds, and fonts
#pragma once

#include "raylib.h"

#include <string>
#include <unordered_map>
#include <vector>

namespace game {

// One failed/duplicate load attempt (T039 diagnostics surface). Failures were
// previously log-only; the debug inspector reads these records instead.
struct ResourceFailure {
  std::string kind;   // texture | sound | font
  std::string key;    // filename stem
  std::string path;   // resolved source path
  std::string detail; // failed to load | duplicate key for
};

class ResourceManager {
  std::unordered_map<std::string, Texture2D> _textures;
  std::unordered_map<std::string, Sound> _sounds;
  std::unordered_map<std::string, Font> _fonts;
#ifdef CARDGAME_DEBUG_TOOLS
  // Source paths are retained only so lab hot-reload can reload by key.
  std::unordered_map<std::string, std::string> _texturePaths;
  // No sound paths: synthesized sounds (T046) have no source file;
  // reloadSound re-renders by stem instead.
  std::unordered_map<std::string, std::string> _fontPaths;
#endif
  std::vector<ResourceFailure> _failures;
  mutable std::vector<std::string> _missingLookups;

  void recordFailure(const std::string& kind, const std::string& path, const std::string& detail);

public:
  void loadAll();
  void unloadAll();

  const Texture2D& tex(const std::string& key) const;
  const Sound& snd(const std::string& key) const;
  const Font& fnt(const std::string& key) const;

  bool hasTex(const std::string& key) const;
  bool hasSnd(const std::string& key) const;
  bool hasFnt(const std::string& key) const;

  // T039 diagnostics + hot reload (development builds call reload; shipping
  // behavior is unchanged — reload is never invoked unless tools request it).
  const std::vector<ResourceFailure>& failures() const {
    return _failures;
  }
  const std::vector<std::string>& missingLookups() const {
    return _missingLookups;
  }

#ifdef CARDGAME_DEBUG_TOOLS
  std::vector<std::string> textureKeys() const;
  std::vector<std::string> soundKeys() const;
  std::vector<std::string> fontKeys() const;

  // Replacement-first reload of one loaded resource by kind+key: the new
  // resource is loaded and validated before the old one is unloaded, so a
  // failed reload keeps the last-good resource. Returns false on Android
  // (no directory assets to reload from) or on any load failure — except
  // reloadSound (desktop lab builds only, like the rest of this block),
  // which re-synthesizes by stem instead of reading a file (T046).
  bool reloadTexture(const std::string& key);
  bool reloadSound(const std::string& key);
  bool reloadFont(const std::string& key);
  // Reload by source path (used by the polling watcher): dispatches by
  // extension and by the key the path was loaded under.
  bool reloadByPath(const std::string& path);
#endif
};

} // namespace game
