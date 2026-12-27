# Changelog

## 1.0.2 — 2026-12-27

This is the first public release of `sysutil`. It collects the accumulated
Linux system bindings with complete documentation, a per-function test
suite, and package metadata for GitHub and LuaRocks.

### Documentation

- Rewrote `README.md` with an overview, build and installation instructions,
  quick-start examples, testing instructions, migration notes, packaging
  information, credits, and troubleshooting.
- Added a detailed guide to the `call` command executor in the README:
  process model, command forms, all `OPT_*` flags, input/output handling,
  return values, child exit codes, capture limits, examples, and pitfalls.
- Added `doc/api.md`, documenting all 95 exported functions (signatures,
  parameters, return values, notes, and error conventions).
- Added `doc/constants.md`, documenting all 345 exported numeric constants
  and option flags.
- Added `doc/cgroup.md` for the `sysutil.cgroup` module.
- Added `tests/README.md` describing the test layout and conventions.

### Tests

- Added a dependency-free test harness (`tests/run.lua` and
  `tests/testlib.lua`) that runs every test in a fresh Lua interpreter and
  distinguishes pass/fail/skip.
- Added one test script for every exported function (95 files), broader
  tests for complex functions such as `call`, `sendto`, `recvfrom`, `poll`,
  `inotify`, and `zipstdio`, six cgroup tests, and a module-surface test:
  102 test scripts in total.
- Added a `make tests` target that uses the locally built `sysutil.so`.
- Tests for privileged operations (`mount`, `umount`, `chroot`,
  `pivot_root`) exercise validation and error paths and require no root.

### Build and installation

- Added real `install` and `uninstall` targets to the Makefile. The module
  and `sysutil/cgroup.lua` are now installed with `make install`.
- Added a `dist` target and `scripts/make-release.sh` to produce the source
  tarball and a SHA-256 checksum from the committed tree.
- Preserved caller-supplied `CFLAGS` while still adding the flags the module
  requires, so LuaRocks and Makefile-driven builds behave consistently.
- Added LuaRocks installation mapping and a corrected rockspec:
  `sysutil-1.0.2-0.rockspec` now points at the release source archive and
  installs the C module and cgroup Lua file.
- Removed the obsolete `doc/examples` directory, the old interactive demo
  tests, and the standalone `test-readpass.lua`; the test suite is now the
  maintained example set.

### Fixed

- `sysutil.cgroup` no longer requires the removed `sysutil.syscon` module;
  it loads its constants from the main `sysutil` table.
- `execvp` table form now reads the argument table from the correct stack
  index instead of treating it as an empty command.
- `tcpcheck` now returns an integer status consistently for both literal
  addresses and hostname resolution. Previously a direct-address attempt
  returned `nil, errno`, while a hostname result returned an integer.
- `lseek(fd, offset)` now defaults the omitted `whence` to `SEEK_SET`
  instead of failing with `EINVAL`.
- `waitpid` rejects a non-numeric `pid` argument with `EINVAL` instead of
  silently treating it as `-1` and waiting for any child.
- `setname` with the pthread variant now reports the error returned by
  `pthread_setname_np` rather than reading a stale `errno`.
- AF_UNIX address results from `accept`, `getpeername`, `getsockname`, and
  `recvfrom` now use the actual sockaddr length returned by the kernel.
  Bound Unix-domain peers now report their path.
- `nslookup` now copies resolved address strings with explicit
  null-termination, avoiding a potential truncated result and a compiler
  warning.
- Exported the previously missing `F_OK`, `R_OK`, `W_OK`, and `X_OK`
  constants for `access`, and the `RLIMIT_*` selectors for
  `getrlimit`/`setrlimit`.

### Removed

- The obsolete `sysutil.syscon` module is not provided. Its constants are
  fields of the main `sysutil` table. Update old code with:

  ```lua
  local C = require "sysutil"    -- was: require "sysutil.syscon"
  ```

### Known limitations

- `call` returns the raw `waitpid(2)` status, not the decoded exit code.
  Use `sysutil.exitval` to decode it.
- Synchronous output capture in `call` is limited to 8192 bytes by default
  and is read after the child exits. Large-output commands need a larger
  capture size (bits 16-30 of the options word) or should redirect to a
  file; very large output can otherwise block the child.
- The module is Linux-only. Windows and macOS are not supported.

### Credits

- The original C and Lua implementation was written and contributed by
  yejq and contributors including Honbo He and other authors visible in
  the git history.
- Release documentation, the test suite, and small fixes in this version
  were prepared with assistance from DeepSeek.
- Base64 and SHA-256 code includes third-party/adapted work; see
  [NOTICE](NOTICE).
