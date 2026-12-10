// src/debug/hot_reload.cpp — Main-thread polling file watcher implementation
#include "debug/hot_reload.h"

#include <array>
#include <filesystem>
#include <fstream>

namespace game::debug {

namespace {

uint64_t fnv1a(const unsigned char* data, size_t size, uint64_t hash) {
  for (size_t i = 0; i < size; ++i) {
    hash ^= data[i];
    hash *= 1099511628211ULL;
  }
  return hash;
}

constexpr uint64_t kFnvOffset = 14695981039346656037ULL;

} // anonymous namespace

uint64_t hashFileContents(const std::string& path) {
  std::ifstream file(path, std::ios::binary);
  if (!file.is_open()) {
    return 0;
  }
  // Streamed in fixed chunks: watched files are small today, but a large
  // asset must never force a whole-file allocation.
  uint64_t hash = kFnvOffset;
  std::array<char, 65536> buffer{};
  while (file) {
    file.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));
    std::streamsize read = file.gcount();
    if (read <= 0) {
      break;
    }
    hash =
      fnv1a(reinterpret_cast<const unsigned char*>(buffer.data()), static_cast<size_t>(read), hash);
  }
  return hash;
}

void PollingWatcher::watch(const std::string& path) {
  WatchedFile entry;
  entry.path = path;
  _files.push_back(entry);
}

std::vector<std::string> PollingWatcher::poll(double nowSeconds) {
  std::vector<std::string> changed;
  if (_lastPollSeconds >= 0.0 && (nowSeconds - _lastPollSeconds) < _intervalSeconds) {
    return changed;
  }
  _lastPollSeconds = nowSeconds;

  namespace fs = std::filesystem;
  for (auto& entry : _files) {
    std::error_code ec;
    auto mtime = fs::last_write_time(entry.path, ec);
    uint64_t mtimeTicks = ec ? 0 : static_cast<uint64_t>(mtime.time_since_epoch().count());
    uint64_t size = fs::file_size(entry.path, ec);
    if (ec) {
      size = 0;
    }

    if (!entry.initialized) {
      entry.mtimeTicks = mtimeTicks;
      entry.size = size;
      entry.hash = hashFileContents(entry.path);
      entry.pendingHash = entry.hash;
      entry.pendingPolls = 0;
      entry.initialized = true;
      continue;
    }

    if (mtimeTicks == entry.mtimeTicks && size == entry.size) {
      if (entry.pendingPolls > 0) {
        // Stamps returned to baseline but a change was pending: re-hash to
        // decide (protects against stamp-restoring writes).
        uint64_t hash = hashFileContents(entry.path);
        if (hash == entry.pendingHash && hash != entry.hash) {
          entry.hash = hash;
          entry.pendingHash = hash;
          entry.pendingPolls = 0;
          changed.push_back(entry.path);
        } else {
          entry.pendingPolls = 0;
        }
      }
      continue;
    }

    uint64_t hash = hashFileContents(entry.path);
    if (hash == entry.hash) {
      // Touch only (mtime changed, content identical): refresh stamps.
      entry.mtimeTicks = mtimeTicks;
      entry.size = size;
      entry.pendingPolls = 0;
      continue;
    }
    if (entry.pendingPolls > 0 && hash == entry.pendingHash) {
      // Same new content seen on two consecutive polls while the baseline
      // stamps were deliberately NOT advanced: report and adopt.
      entry.hash = hash;
      entry.mtimeTicks = mtimeTicks;
      entry.size = size;
      entry.pendingHash = hash;
      entry.pendingPolls = 0;
      changed.push_back(entry.path);
    } else {
      // First sighting of new content: remember the hash only. Baseline
      // stamps stay put so the next poll re-enters this branch and can
      // confirm stability (the previous implementation advanced stamps
      // here, making confirmation unreachable for a normal save).
      entry.pendingHash = hash;
      entry.pendingPolls = 1;
    }
  }
  return changed;
}

} // namespace game::debug
