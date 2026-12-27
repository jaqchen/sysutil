# `sysutil` tests

Each test is an executable Lua 5.1-compatible script. The test runner
starts every file in a separate interpreter so process-wide changes (umask,
environment variables, current directory, signal dispositions) cannot leak
between tests, and a child process cannot terminate the whole run.

Run everything from the repository root:

```sh
make tests
```

Run one file directly:

```sh
LUA=lua5.1 lua5.1 tests/run.lua tests/test_call.lua
```

Test layout:

- one `test_<function>.lua` file for each of the 95 functions exported by
  `sysutil`;
- one `test_cgroup_<function>.lua` file for each of the six functions in
  `sysutil.cgroup`;
- `test_module.lua` for option flags, important constants, and the cgroup
  module surface;
- `testlib.lua` and `run.lua` for the shared helper code and the runner.

Each test uses the `sysutil.so` in the repository root. The small preamble
in every file puts the repository on `package.cpath`, so no installation is
required.

Use the printed assertions as examples: complex functions such as `call`,
`sendto`, `recvfrom`, `poll`, `inotify`, and `zipstdio` have more than one
assertion and cover their option flags and failure paths.

## Conventions

- A successful test prints `PASS: <name> (<n> checks)` and exits `0`.
- A failed assertion raises a Lua error; the runner reports the file and
  the traceback and exits non-zero.
- A test that cannot run on the current system calls `t.skip(reason)`. The
  runner reports `SKIP` and exits successfully. Skipped tests use status
  77. Ordinary environments do not skip; privileged operations are tested
  through validation and error paths instead of being skipped wholesale.
- Temporary files are created under the system temporary directory and
  removed by the helper when the test finishes.

## Requirements

The suite is intended for Linux. It uses `/bin/sh`, `/bin/cat`, and standard
coreutils, plus `/proc`. The interactive part of `test_readpass.lua` also
uses util-linux `script` when available; without it, that single sub-check
is skipped. The cgroup tests exercise argument validation and file-backed
paths, so they do not require root. They additionally perform real cgroup
operations when the cgroup v2 hierarchy is writable.

The tests do not require root. `mount`, `umount`, `chroot`, and
`pivot_root` are only tested for argument and error behavior, never by
performing a real mount or root switch.
