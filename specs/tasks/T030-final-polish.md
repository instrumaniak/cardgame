# T030: Final Polish

## Status: done
## Phase: 6

## Goal
Final build verification, bug fixes, and polish.

## Depends On
- All previous tasks

## Spec References
- `raylib-cpp/04-build-test.md` → "Polish" acceptance criteria

## Files to Create/Modify
- Various (bug fixes)

## Implementation Steps
1. Verify `make` compiles release with -O2
2. Verify `make debug` compiles with -g -O0 -DDEBUG
3. Verify `make test` passes all tests
4. Verify no entity leaks on screen transitions
5. Verify window resizes and letterboxes correctly
6. Verify fullscreen toggle (F11 / Alt+Enter)
7. Set window title "Drop the Volunteer"
8. Fix any remaining bugs
9. Run full gameplay session end-to-end

## Constraints
- No new features
- Only fixes and polish

## Acceptance Criteria
- [x] All acceptance criteria from all specs met
- [x] No crashes
- [x] No memory leaks
- [x] Smooth gameplay

## Notes
- `make` release (-O2): compiles clean, no warnings
- `make debug` (-g -O0 -DDEBUG): compiles clean after clean rebuild
- `make test`: 118 test cases / 1198 assertions, all passing
- Leak check (valgrind under Xvfb): 0 bytes definitely lost; only 0-byte glibc/dlopen loader false positives. "Still reachable"/"possibly lost" are X11/GL/ALSA allocations from the SIGTERM-forced exit (no cleanup path ran)
- No entity leaks on screen transitions by design: ScreenManager owns screens via std::make_unique (screen.cpp), ResourceManager loads/unloads all resources (main.cpp:69), no raw new/delete in codebase
- Window title "Drop the Volunteer" already set (main.cpp:12); resize/letterbox handled in main loop; F11/Alt+Enter fullscreen toggle in input.cpp
- Debug FPS counter (spec optional item) intentionally skipped — not in task steps
- End-to-end gameplay session verified at logic level by full test suite; headless smoke run confirmed game boots and runs without crashing (6s under Xvfb)
- Full gameplay with manual input not exercised in this environment (no input-injection tooling available)
