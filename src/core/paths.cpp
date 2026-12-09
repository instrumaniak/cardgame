// src/core/paths.cpp — portable asset roots and savedata location
#include "core/paths.h"

#include <cerrno>
#include <climits>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <sys/stat.h>
#include <utility>
#include <vector>

#ifdef _WIN32
#include <direct.h>
#include <windows.h>
#else
#include <unistd.h>
#endif

#ifdef PLATFORM_ANDROID
#include <android_native_app_glue.h>
#include <linux/limits.h>

extern "C" android_app* GetAndroidApp(void); // verified pinned raylib 6.0
#endif

namespace game {

namespace {

const std::string kAssetRootString = std::string(kAssetRoot);
const std::string kAssetRootPrefix = kAssetRootString + "/";
const std::string kSaveFileNameString = std::string(kSaveFileName);

bool directoryExists(const std::string& path) {
  if (path.empty()) {
    return false;
  }

#ifdef _WIN32
  struct _stat info{};
  if (::_stat(path.c_str(), &info) != 0) {
    return false;
  }
  return (info.st_mode & _S_IFDIR) != 0;
#else
  struct stat info{};
  if (::stat(path.c_str(), &info) != 0) {
    return false;
  }
  return S_ISDIR(info.st_mode);
#endif
}

std::string currentDirectory() {
#ifdef _WIN32
  char* raw = ::_getcwd(nullptr, 0);
  if (raw == nullptr) {
    return ".";
  }
  std::string result(raw);
  std::free(raw);
  return result;
#else
  char buffer[PATH_MAX];
  if (::getcwd(buffer, sizeof(buffer)) == nullptr) {
    return ".";
  }
  return buffer;
#endif
}

std::string joinPath(const std::string& left, const std::string& right) {
  if (left.empty()) {
    return right;
  }
  if (right.empty()) {
    return left;
  }

  const char last = left.back();
  if (last == '/' || last == '\\') {
    return left + right;
  }
  return left + "/" + right;
}

std::string trimTrailingSlashes(std::string path) {
  while (path.size() > 1 && (path.back() == '/' || path.back() == '\\')) {
    path.pop_back();
  }
  return path;
}

std::string executableDirectory() {
#if defined(PLATFORM_ANDROID)
  return currentDirectory();
#elif defined(_WIN32)
  char buffer[MAX_PATH];
  DWORD len = ::GetModuleFileNameA(nullptr, buffer, MAX_PATH);
  if (len == 0 || len >= MAX_PATH) {
    return currentDirectory();
  }
  std::string path(buffer, len);
  const std::size_t slash = path.find_last_of("\\/");
  return slash == std::string::npos ? currentDirectory() : path.substr(0, slash);
#elif defined(__linux__)
  char buffer[PATH_MAX];
  const ssize_t len = ::readlink("/proc/self/exe", buffer, sizeof(buffer) - 1);
  if (len <= 0) {
    return currentDirectory();
  }
  buffer[len] = '\0';
  std::string path(buffer);
  const std::size_t slash = path.find_last_of('/');
  return slash == std::string::npos ? currentDirectory() : path.substr(0, slash);
#else
  return currentDirectory();
#endif
}

std::string appendParent(std::string path) {
  path = trimTrailingSlashes(std::move(path));
  const std::size_t slash = path.find_last_of("\\/");
  if (slash == std::string::npos) {
    return ".";
  }
  if (slash == 0) {
    return path.substr(0, 1);
  }
  return path.substr(0, slash);
}

bool hasParentReference(const std::string& relative) {
  std::size_t start = 0;
  while (start <= relative.size()) {
    const std::size_t end = relative.find('/', start);
    const std::string part = relative.substr(start, end == std::string::npos ? end : end - start);
    if (part == "..") {
      return true;
    }
    if (end == std::string::npos) {
      break;
    }
    start = end + 1;
  }
  return false;
}

bool isAbsolutePath(const std::string& path) {
  if (path.empty()) {
    return false;
  }
  if (path[0] == '/' || path[0] == '\\') {
    return true;
  }
  return path.size() > 1 && path[1] == ':';
}

} // anonymous namespace

std::string assetRoot() {
#ifdef PLATFORM_ANDROID
  return kAssetRootString;
#else
  std::vector<std::string> candidates;
  const std::string cwd = currentDirectory();
  const std::string exeDir = executableDirectory();

  candidates.push_back(joinPath(cwd, kAssetRootString));
  candidates.push_back(joinPath(exeDir, kAssetRootString));
  candidates.push_back(joinPath(appendParent(exeDir), kAssetRootString));
  candidates.push_back(joinPath(appendParent(cwd), kAssetRootString));

  for (const std::string& candidate : candidates) {
    if (directoryExists(candidate)) {
      return trimTrailingSlashes(candidate);
    }
  }

  return kAssetRootString;
#endif
}

std::string assetPath(const std::string& relative) {
  if (relative.empty()) {
    return assetRoot();
  }

  std::string normalized = relative;
  for (char& c : normalized) {
    if (c == '\\') {
      c = '/';
    }
  }

  while (normalized.rfind("./", 0) == 0) {
    normalized.erase(0, 2);
  }

  if (normalized == kAssetRootString) {
    return assetRoot();
  }
  // Parent references are rejected before any idempotent absolute return, so
  // "<root>/../save.json" can never pass through.
  if (hasParentReference(normalized)) {
    return "";
  }
#ifndef PLATFORM_ANDROID
  // Idempotent: assetPath(assetPath(x)) stays valid when callers + readFile
  // both map. Only absolute paths already under the resolved root pass.
  {
    const std::string root = assetRoot();
    if (isAbsolutePath(root) && normalized.rfind(root, 0) == 0) {
      const std::size_t boundary = root.size();
      if (normalized.size() == boundary || normalized[boundary] == '/') {
        return normalized;
      }
    }
  }
#endif
  if (isAbsolutePath(normalized) || hasParentReference(normalized)) {
    return "";
  }

#ifdef PLATFORM_ANDROID
  // AAssetManager_open() takes paths relative to the APK assets/ root
  // ("img/cards.png"), NOT zip paths ("assets/img/cards.png") — verified on
  // device (Galaxy A10): prefixed paths fail every fopen. Strip the prefix.
  if (normalized.rfind(kAssetRootPrefix, 0) == 0) {
    return normalized.substr(kAssetRootPrefix.size());
  }
  return normalized;
#else
  std::string suffix;
  if (normalized.rfind(kAssetRootPrefix, 0) == 0) {
    suffix = normalized.substr(kAssetRootPrefix.size());
  } else {
    suffix = normalized;
  }

  if (suffix.empty()) {
    return assetRoot();
  }
  return joinPath(assetRoot(), suffix);
#endif
}

std::string saveFilePath() {
#ifndef PLATFORM_ANDROID
  return kSaveFileNameString;
#else
  android_app* app = GetAndroidApp();
  if (app == nullptr || app->activity == nullptr || app->activity->internalDataPath == nullptr) {
    return "";
  }

  const char* internalDataPath = app->activity->internalDataPath;
  if (internalDataPath[0] == '\0') {
    return "";
  }

  std::string root = internalDataPath;
  if (::mkdir(root.c_str(), 0700) != 0 && errno != EEXIST) {
    return "";
  }

  char resolvedRoot[PATH_MAX];
  if (::realpath(root.c_str(), resolvedRoot) == nullptr) {
    return "";
  }

  const std::string canonicalRoot = trimTrailingSlashes(resolvedRoot);
  if (canonicalRoot.empty() || canonicalRoot == "/") {
    return "";
  }

  const std::string target = canonicalRoot + "/" + kSaveFileNameString;
  struct stat targetInfo{};
  if (::lstat(target.c_str(), &targetInfo) == 0) {
    if (!S_ISREG(targetInfo.st_mode)) {
      return ""; // directory/FIFO/device named save.json: refuse to touch it
    }
    char resolvedTarget[PATH_MAX];
    if (::realpath(target.c_str(), resolvedTarget) == nullptr) {
      return "";
    }
    if (target != resolvedTarget) {
      return "";
    }
  } else if (errno != ENOENT) {
    return "";
  }

  return target;
#endif
}

} // namespace game
