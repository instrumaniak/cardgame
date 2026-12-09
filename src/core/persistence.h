// src/core/persistence.h — checked app-private savedata persistence
#pragma once

#include "core/types.h"

#include <string>

namespace game {

enum class SaveFileState {
  Missing,
  Valid,
  Empty,
  Invalid,
  Partial,
  ReadError,
};

struct CheckedLoadResult {
  SaveFileState state = SaveFileState::Missing;
  Account account; // always initialized; non-Valid states must not overwrite original
  std::string error;
};

// Checked read of kSaveFileName at saveFilePath().
CheckedLoadResult checkedLoadAccount();

// Missing → createDefaultAccount; Valid → saved account; any other state is
// session-only + reported, and checkedSaveAccount will refuse to overwrite it.
Account loadOrCreateAccount();

// Serialize + validate fully, refuse Empty/Invalid/Partial/ReadError originals,
// checked write, read back + verify. No original is touched unless serialization
// succeeds; checkedSaveAccount uses a temporary + atomic rename where supported.
// Returns false and reports; callers revert in-memory changes or mark session-only.
bool checkedSaveAccount(const Account& account);

} // namespace game
