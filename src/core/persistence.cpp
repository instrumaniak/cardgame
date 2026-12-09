// src/core/persistence.cpp — checked savedata reads + verified checkpoint writes
#include "core/persistence.h"

#include "core/paths.h"
#include "logic/account.h"
#include "raylib.h"

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#ifdef PLATFORM_ANDROID
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#endif

#if !defined(PLATFORM_ANDROID) && !defined(_WIN32)
#include <fcntl.h>
#include <unistd.h>
#endif

#ifdef _WIN32
#include <windows.h>
#endif

namespace game {

namespace {

using json = nlohmann::json;

enum class RawReadState { Ok, Missing, Error };

struct RawRead {
  RawReadState state = RawReadState::Error;
  std::string content;
  std::string error;
};

void reportSaveError(const std::string& message) {
  TraceLog(LOG_ERROR, "SAVE: %s", message.c_str());
}

std::string errnoMessage() {
  const int savedErrno = errno;
  if (savedErrno == 0) {
    return "unknown filesystem error";
  }
  return std::strerror(savedErrno);
}

RawRead readEntireFile(const std::string& path) {
  RawRead result;
  if (path.empty()) {
    result.error = "empty path";
    return result;
  }

#ifdef PLATFORM_ANDROID
  errno = 0;
  int fd = ::open(path.c_str(), O_RDONLY);
  if (fd < 0) {
    result.state = errno == ENOENT ? RawReadState::Missing : RawReadState::Error;
    result.error = errnoMessage();
    return result;
  }

  char buffer[4096];
  for (;;) {
    ssize_t count = ::read(fd, buffer, sizeof(buffer));
    if (count < 0) {
      if (errno == EINTR) {
        continue;
      }
      result.state = RawReadState::Error;
      result.error = errnoMessage();
      ::close(fd);
      return result;
    }
    if (count == 0) {
      break;
    }
    result.content.append(buffer, static_cast<std::size_t>(count));
  }

  if (::close(fd) != 0) {
    result.state = RawReadState::Error;
    result.error = errnoMessage();
    return result;
  }

  result.state = RawReadState::Ok;
  return result;
#else
  errno = 0;
  FILE* file = std::fopen(path.c_str(), "rb");
  if (file == nullptr) {
    const int savedErrno = errno;
    result.state = savedErrno == ENOENT ? RawReadState::Missing : RawReadState::Error;
    result.error = errnoMessage();
    return result;
  }

  char buffer[4096];
  for (;;) {
    const std::size_t count = std::fread(buffer, 1, sizeof(buffer), file);
    if (count > 0) {
      result.content.append(buffer, count);
    }
    if (count < sizeof(buffer)) {
      if (std::ferror(file)) {
        result.state = RawReadState::Error;
        result.error = errnoMessage();
        std::fclose(file);
        return result;
      }
      break;
    }
  }

  if (std::fclose(file) != 0) {
    result.state = RawReadState::Error;
    result.error = errnoMessage();
    return result;
  }

  result.state = RawReadState::Ok;
  return result;
#endif
}

bool jsonContentEquals(const std::string& left, const std::string& right) {
  const json leftJson = json::parse(left, nullptr, false);
  const json rightJson = json::parse(right, nullptr, false);
  return !leftJson.is_discarded() && !rightJson.is_discarded() && leftJson == rightJson;
}

CheckedLoadResult checkedLoadAccountAt(const std::string& savePath, bool logErrors = true) {
  CheckedLoadResult result;
  result.account = logic::createDefaultAccount();

  if (savePath.empty()) {
    result.state = SaveFileState::ReadError;
    result.error = "app-private save root unavailable";
    if (logErrors) {
      reportSaveError(result.error);
    }
    return result;
  }

  const RawRead raw = readEntireFile(savePath);
  if (raw.state == RawReadState::Missing) {
    result.state = SaveFileState::Missing;
    return result;
  }
  if (raw.state == RawReadState::Error) {
    result.state = SaveFileState::ReadError;
    result.error = raw.error;
    if (logErrors) {
      reportSaveError("read error; original preserved: " + raw.error);
    }
    return result;
  }

  if (raw.content.empty()) {
    result.state = SaveFileState::Empty;
    result.error = "save file is empty; original preserved";
    if (logErrors) {
      reportSaveError(result.error);
    }
    return result;
  }

  const logic::AccountJsonStatus jsonStatus = logic::classifyAccountJson(raw.content);
  if (jsonStatus == logic::AccountJsonStatus::Invalid) {
    result.state = SaveFileState::Invalid;
    result.error = "invalid or truncated JSON; original preserved";
    if (logErrors) {
      reportSaveError(result.error);
    }
    return result;
  }
  if (jsonStatus == logic::AccountJsonStatus::Partial) {
    result.state = SaveFileState::Partial;
    result.error = "incomplete or invalidly typed save; original preserved";
    if (logErrors) {
      reportSaveError(result.error);
    }
    return result;
  }

  result.state = SaveFileState::Valid;
  result.account = logic::loadAccount(raw.content);
  return result;
}

bool writeTemporaryFile(
  const std::string& tempPath, const std::string& serialized, std::string& error
) {
#ifdef PLATFORM_ANDROID
  errno = 0;
  int fd = ::open(tempPath.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_NOFOLLOW, 0600);
  if (fd < 0) {
    error = errnoMessage();
    return false;
  }

  std::size_t totalWritten = 0;
  while (totalWritten < serialized.size()) {
    ssize_t count = ::write(fd, serialized.data() + totalWritten, serialized.size() - totalWritten);
    if (count < 0) {
      if (errno == EINTR) {
        continue;
      }
      error = errnoMessage();
      ::close(fd);
      return false;
    }
    if (count == 0) {
      error = "short write";
      ::close(fd);
      return false;
    }
    totalWritten += static_cast<std::size_t>(count);
  }

  if (::fsync(fd) != 0) {
    error = errnoMessage();
    ::close(fd);
    return false;
  }

  if (::close(fd) != 0) {
    error = errnoMessage();
    return false;
  }

  return true;
#else
  errno = 0;
  // Version-neutral named lvalue + mutable contiguous data; never a temporary.
  bool saved = SaveFileText(tempPath.c_str(), serialized.data());
  // serialized remains NUL-terminated and contains no embedded NUL; read-back
  // below proves no short output or truncated serialization reached original.
  if (!saved) {
    error = errnoMessage();
    return false;
  }
  return true;
#endif
}

void removeTemporaryFile(const std::string& tempPath) {
  if (!tempPath.empty()) {
    (void)std::remove(tempPath.c_str());
  }
}

bool renameReplace(const std::string& tempPath, const std::string& targetPath, std::string& error) {
  errno = 0;
#ifdef _WIN32
  if (
    ::MoveFileExA(
      tempPath.c_str(), targetPath.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH
    )
  ) {
    return true;
  }
  error = "atomic replace failed";
  return false;
#else
  if (::rename(tempPath.c_str(), targetPath.c_str()) != 0) {
    error = errnoMessage();
    return false;
  }
  // fsync the parent directory so the rename itself is durable (power loss
  // must not resurrect the old save). Best-effort: temp was verified pre-rename.
  {
    std::string dir = targetPath;
    const std::size_t slash = dir.find_last_of('/');
    dir = slash == std::string::npos ? std::string(".") : dir.substr(0, slash == 0 ? 1 : slash);
    int dirFd = ::open(dir.c_str(), O_RDONLY);
    if (dirFd >= 0) {
      (void)::fsync(dirFd);
      ::close(dirFd);
    }
  }
  return true;
#endif
}

bool accountContainsEmbeddedNul(const Account& account) {
  if (account.language.find('\0') != std::string::npos) {
    return true;
  }
  for (const HeroSave& hero : account.heroes) {
    if (hero.slug.find('\0') != std::string::npos) {
      return true;
    }
    for (const std::string& item : hero.bag) {
      if (item.find('\0') != std::string::npos) {
        return true;
      }
    }
  }
  return false;
}

} // anonymous namespace

CheckedLoadResult checkedLoadAccount() {
  return checkedLoadAccountAt(saveFilePath());
}

Account loadOrCreateAccount() {
  CheckedLoadResult result = checkedLoadAccount();
  if (result.state == SaveFileState::Valid) {
    return result.account;
  }
  if (result.state == SaveFileState::Missing) {
    return logic::createDefaultAccount();
  }

  // Session-only default keeps rendering initialized. checkedSaveAccount checks
  // the on-disk original independently and refuses Empty/Invalid/Partial/ReadError.
  return logic::createDefaultAccount();
}

bool checkedSaveAccount(const Account& account) {
  if (accountContainsEmbeddedNul(account)) {
    reportSaveError("serialization rejected embedded NUL; original preserved");
    return false;
  }

  const std::string serialized = logic::saveAccount(account); // named, checked output
  if (
    serialized.empty() || serialized.find('\0') != std::string::npos ||
    logic::classifyAccountJson(serialized) != logic::AccountJsonStatus::Valid
  ) {
    reportSaveError("serialization + schema validation failed; original preserved");
    return false;
  }

  const std::string targetPath = saveFilePath();
  if (targetPath.empty()) {
    reportSaveError("app-private output path unavailable; not saved");
    return false;
  }

  const CheckedLoadResult current = checkedLoadAccountAt(targetPath, false);
  if (current.state != SaveFileState::Missing && current.state != SaveFileState::Valid) {
    reportSaveError("existing original is not known-valid; not saved (" + current.error + ")");
    return false;
  }

  const std::string tempPath = targetPath + ".tmp";
  // Temporary is rejected by packaging; rename source/destination share one dir.
  std::string error;

  if (!writeTemporaryFile(tempPath, serialized, error)) {
    reportSaveError("not saved; temporary write failed: " + error);
    removeTemporaryFile(tempPath); // remove only our derived temporary
    return false;
  }

  const RawRead tempRead = readEntireFile(tempPath);
  if (
    tempRead.state != RawReadState::Ok ||
    logic::classifyAccountJson(tempRead.content) != logic::AccountJsonStatus::Valid ||
    !jsonContentEquals(tempRead.content, serialized)
  ) {
    reportSaveError("not saved; temporary read-back verification failed");
    removeTemporaryFile(tempPath);
    return false;
  }

  if (!renameReplace(tempPath, targetPath, error)) {
    reportSaveError("not saved; atomic replace failed; original preserved: " + error);
    removeTemporaryFile(tempPath);
    return false;
  }

  // Past this point the rename has replaced the original (temp was fully
  // verified pre-rename, so failure here is near-unreachable). Report
  // honestly: callers must reload from disk rather than trust a snapshot.
  const CheckedLoadResult verify = checkedLoadAccountAt(targetPath, false);
  if (verify.state != SaveFileState::Valid) {
    reportSaveError(
      "rename succeeded but final verification failed; on-disk save was replaced — reload required"
    );
    return false;
  }

  const RawRead finalRead = readEntireFile(targetPath);
  if (finalRead.state != RawReadState::Ok || !jsonContentEquals(finalRead.content, serialized)) {
    reportSaveError(
      "rename succeeded but final read-back mismatch; on-disk save was replaced — reload required"
    );
    return false;
  }

  return true;
}

} // namespace game
