// src/debug/hot_reload.h — Main-thread polling file watcher (T039)
// Desktop development only. Polls watched files (~250 ms): mtime+size first,
// then a content hash; a change is reported only after the new hash is
// stable across two consecutive polls, and applies at a frame boundary.
// Android ships without a watcher (this class is never instantiated there).
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace game::debug {

struct WatchedFile {
  std::string path;
  uint64_t mtimeTicks = 0;
  uint64_t size = 0;
  uint64_t hash = 0;
  uint64_t pendingHash = 0;
  int pendingPolls = 0;
  bool initialized = false;
};

class PollingWatcher {
  std::vector<WatchedFile> _files;
  double _lastPollSeconds = -1.0;
  double _intervalSeconds = 0.25;

public:
  void setIntervalSeconds(double seconds) {
    _intervalSeconds = seconds;
  }
  void watch(const std::string& path);
  size_t watchedCount() const {
    return _files.size();
  }
  // Returns paths whose content changed and stayed stable across two polls.
  // `nowSeconds` is a monotonic clock (GetTime on desktop).
  std::vector<std::string> poll(double nowSeconds);
};

uint64_t hashFileContents(const std::string& path);

} // namespace game::debug
