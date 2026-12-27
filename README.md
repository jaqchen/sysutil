# System Utility for Lua

![Lua 5.1–5.4](https://img.shields.io/badge/Lua-5.1%20%7C%205.2%20%7C%205.3%20%7C%205.4-2C2D72?style=flat-square)
![Platform Linux](https://img.shields.io/badge/platform-Linux-lightgrey?style=flat-square)
[![License Apache-2.0](https://img.shields.io/badge/license-Apache--2.0-blue?style=flat-square)](LICENSE)

`sysutil` is a compiled [Lua](https://lua.org) module for Linux system
programming. It gives Lua scripts direct access to processes, signals,
files, sockets, timers, inotify, mounts, and other system calls without
pulling in a large library. It is designed for embedded Linux, but it works
equally well on a desktop or in a container.

> A car or a spacecraft travels enormously faster than a person on foot.
> Yet people continue to enjoy running and walking. `sysutil` follows that
> spirit: it is not the largest Lua system library, but it is small,
> direct, and pleasant to use when you want the system close at hand.

## Contents

- [Overview](#overview)
- [Requirements and compatibility](#requirements-and-compatibility)
- [Building and installing](#building-and-installing)
- [Quick start](#quick-start)
- [The call method](#the-call-method)
- [API documentation](#api-documentation)
- [Running the tests](#running-the-tests)
- [Migrating from sysutil.syscon](#migrating-from-sysutilsyscon)
- [Release and packaging](#release-and-packaging)
- [Roadmap](#roadmap)
- [Contributing](#contributing)
- [Troubleshooting](#troubleshooting)
- [Credits and acknowledgements](#credits-and-acknowledgements)
- [License](#license)
- [Related projects](#related-projects)

## Overview

- **Small and dependency-free.** The module is plain C plus Lua headers; it
  uses only libc, Linux kernel interfaces, and pthreads. There is no
  userdata, no Lua callback machinery, and no generated binding layer to
  keep in sync with the Lua version.
- **Complete system surface.** 95 functions cover process creation and
  waiting, signals, files and directories, descriptors, pipes, sockets,
  inotify, resource limits, mounts, time, Base64, SHA-256, and secure
  random data. More than 300 system constants are exported from the same
  table.
- **Correct constants per architecture.** `O_*`, `AF_*`, `SOCK_*`, `E*`,
  signal numbers, `RLIMIT_*`, and the other constants come from the C
  headers used to compile the module. They are not hard-coded for one CPU
  architecture. Always refer to `sysutil.O_CLOEXEC`, `sysutil.ENOENT`, and
  friends by name.
- **Lua 5.1 through 5.4.** The source uses only the public Lua C API, with
  the small compatibility branches needed for Lua 5.1 and Lua 5.2+.
- **Easy to embed.** Load `sysutil.so` as a normal C module, or compile it
  into the embedding application and call `luaopen_sysutil` directly.
- **Tested and documented.** Every exported function has a test script in
  [`tests/`](tests), and the [API reference](doc/api.md) describes every
  function, its arguments, and its return values.

Compared with [luaposix](https://github.com/luaposix/luaposix) or
[LuaSocket](https://lunarmodules.github.io/luasocket/), `sysutil` covers a
smaller, deliberately Linux-focused API. It is a good fit when a device
needs a handful of reliable system operations and you do not want to ship a
large module or a C binding generator. It is not a replacement for the
breadth of those projects.

## Requirements and compatibility

- Linux (x86_64, ARM, and other Linux architectures).
- A C compiler supported by the system headers, such as GCC.
- GNU Make.
- Lua 5.1, 5.2, 5.3, or 5.4 development headers and a matching Lua
  interpreter for running the tests.
- POSIX threads (`libpthread`, provided by glibc on modern systems).
- Optional: LuaRocks (for `luarocks make` and the published package).

The module targets Linux system calls and is not supported on Windows or
macOS. Some functions need a newer kernel or C library (`getrandom`,
`accept4`, `pipe2`, `tee`, `inotify`, and so on); the build fails clearly
if a required interface is not available in the headers.

## Building and installing

### Build

On Debian or Ubuntu, install the compiler and Lua development package
first:

```sh
sudo apt-get install build-essential liblua5.1-0-dev
```

Then build in the repository root:

```sh
make CC=gcc LUA_INCDIR=/usr/include/lua5.1
```

`CC` defaults to `gcc` and `LUA_INCDIR` is optional if the Lua headers are
already on the compiler's default include path. The command produces
`sysutil.so` (and the small `zsha256` development utility) in the current
directory.

For other Lua versions, point `LUA_INCDIR` at the matching headers:

| Lua | Typical header directory |
| --- | --- |
| 5.1 | `/usr/include/lua5.1` |
| 5.2 | `/usr/include/lua5.2` |
| 5.3 | `/usr/include/lua5.3` |
| 5.4 | `/usr/include/lua5.4` |

The ABI differs between Lua versions, so build a separate `sysutil.so` for
each interpreter you support.

### Install

The Makefile now has a real `install` target. This replaces the older
manual procedure of building `sysutil.so` and moving it into place:

```sh
sudo make install LUA_VERSION=5.1
```

By default this installs:

- `sysutil.so` to `/usr/local/lib/lua/5.1/sysutil.so`;
- `sysutil/cgroup.lua` to `/usr/local/share/lua/5.1/sysutil/cgroup.lua`.

The previous manual command is no longer needed. Running the following after
the build above has the same result:

```sh
sudo make install LUA_VERSION=5.1 LUA_LIBDIR=/usr/local/lib/lua/5.1
```

On distributions that keep Lua files in `/usr/lib/x86_64-linux-gnu` (or a
similar multiarch directory), override the directories:

```sh
sudo make install LUA_VERSION=5.1 \
    LUA_LIBDIR=/usr/lib/x86_64-linux-gnu/lua/5.1 \
    LUA_SHAREDIR=/usr/share/lua/5.1
```

Useful Makefile variables:

| Variable | Default | Meaning |
| --- | --- | --- |
| `CC` | `gcc` | C compiler. |
| `LUA_INCDIR` | empty | Directory containing `lua.h`. |
| `LUA` | `lua5.1` | Interpreter used by `make tests`. |
| `LUA_VERSION` | `5.1` | Version component of the install path. |
| `PREFIX` | `/usr/local` | Installation prefix. |
| `LUA_LIBDIR` | `$(PREFIX)/lib/lua/$(LUA_VERSION)` | Directory for `sysutil.so`. |
| `LUA_SHAREDIR` | `$(PREFIX)/share/lua/$(LUA_VERSION)` | Directory for Lua modules. |
| `DESTDIR` | empty | Staging directory for package builds. |
| `EXTRA_CFLAGS` | empty | Extra compiler flags. |

To remove the installed files:

```sh
sudo make uninstall LUA_VERSION=5.1
```

### Verify the installation

```sh
lua5.1 -e 'local s = require "sysutil"; print(s.uname().sysname, s.getpid())'
```

The call should print `Linux` followed by a process ID. To use a build
without installing it, put the repository directory on `LUA_CPATH`:

```sh
LUA_CPATH="./?.so;;" lua5.1 -e 'print(require("sysutil").getcwd())'
```

### LuaRocks

The repository ships a rockspec that builds with the same Makefile. From a
source checkout:

```sh
luarocks make sysutil-1.0.2-0.rockspec
```

After the package is published, installation is the usual one-liner:

```sh
luarocks install sysutil
```

For a specific Lua version, use LuaRocks' version option
(`luarocks --lua-version=5.1 make sysutil-1.0.2-0.rockspec`). See
[RELEASING.md](RELEASING.md) for publishing instructions.

## Quick start

```lua
local sysutil = require "sysutil"

-- System information
local uts = sysutil.uname()
print(uts.sysname, uts.release, uts.machine)

-- Constants are fields of the same table, never hard-code them
print(sysutil.getpid(), sysutil.O_CLOEXEC, sysutil.ENOENT)

-- Read a file and hash it
local text = sysutil.read("/etc/hostname")
print(text)
if sysutil.access("/etc/hostname", sysutil.R_OK) == 0 then
    local hex = sysutil.sha256("/etc/hostname", true, true)
    print(hex)
end

-- Run a command and collect its output
local status, output = sysutil.call(
    sysutil.OPT_OUTPUT + sysutil.OPT_RSTRIP,
    "uname", "-s")
print(output)                    -- Linux
local ok, code = sysutil.exitval(status)
print(ok, code)                  -- true, 0
```

Every function in this README has a corresponding executable example in
[`tests/`](tests); they are intentionally short and runnable.

## The call method

`call` is the command executor and the most useful function in the module.
It forks a child, optionally connects its standard input/output to pipes,
executes a program, optionally waits, and returns the child's wait status
and (if requested) its captured output. It is the portable replacement for
a hand-written `fork`/`exec`/`waitpid` dance, and it is the closest thing in
this module to a safe `system(3)` or `popen(3)` replacement.

### Signatures

```lua
sysutil.call(options, command [, arg1, arg2, ...])
sysutil.call(options, { command, arg1, arg2, ... } [, input])
```

- `options` is an integer bit mask made from the `OPT_*` constants below.
- `command` is the executable name or path.
- The first form takes arguments as separate strings. It has no way to pass
  standard input.
- The second form takes the program and its arguments as a table. An
  optional string in the third argument is sent to the child's standard
  input. Entries are read until the first non-string value; up to 64 words
  (including the program) are used.
- If `command` begins with `/`, the module calls `execv(2)`. Otherwise it
  uses `execvp(2)`, so a bare name such as `"sh"` is looked up in `PATH`.
- `call` does not run a shell. Shell syntax such as pipes, wildcards, or
  redirection must be invoked explicitly through `/bin/sh -c "..."` (or
  another shell).

### Process model

1. The module records the command line and, if requested, prepares pipes.
   In the table form, a non-empty input string is written to the child's
   input pipe before the child starts.
2. It forks, unless `OPT_EXEC` is set. The child arranges its standard
   descriptors according to `OPT_NULLIO`, `OPT_INPUT`, `OPT_OUTPUT`, and
   `OPT_OUTALL`, optionally lowers its priority, optionally closes inherited
   descriptors, and then calls `execv` or `execvp`.
3. The parent either returns immediately (`OPT_NOWAIT`) or waits for the
   child. If output capture was requested, it reads the captured output
   after the child exits and returns it alongside the wait status.

A failure to execute the program is reported by the **child**, not by
`call`: the child prints a diagnostic to its standard error and exits with
code 94. The parent therefore sees a normal wait status for exit code 94.
Other setup failures in the child use codes 90-93:

| Child exit code | Meaning |
| --- | --- |
| 90 | Redirecting standard streams for `OPT_NULLIO` failed. |
| 91 | Redirecting standard input failed. |
| 92 | Redirecting standard output failed. |
| 93 | Redirecting standard error failed. |
| 94 | `exec` failed (command missing, permission denied, and so on). |

### Options

| Option | Value | Effect |
| --- | --- | --- |
| `OPT_NULLIO` | `0x01` | Redirect the child's stdin, stdout, and stderr to `/dev/null` before applying other stream options. |
| `OPT_INPUT` | `0x02` | Create a stdin pipe. The write end is returned to the caller; this option requires `OPT_NOWAIT`. |
| `OPT_OUTPUT` | `0x04` | Capture stdout through a pipe and return the captured text. |
| `OPT_OUTALL` | `0x08` | Capture stdout and stderr together (stderr is redirected to the same pipe as stdout). |
| `OPT_NOWAIT` | `0x10` | Return immediately with a PID and any requested pipe descriptors. |
| `OPT_CLOSER` | `0x20` | Close inherited descriptors above stderr in the child before `exec`. |
| `OPT_LOWPRI` | `0x40` | Set niceness 19 and the `SCHED_IDLE` scheduler in the child (best effort). |
| `OPT_EXEC` | `0x80` | Do not fork; replace the current process by `exec`. Never returns if the program starts. |
| `OPT_SYMLINK` | `0x100` | Treat the second command word as `argv[0]` (BusyBox/applet style). |
| `OPT_RSTRIP` | `0x200` | Strip trailing spaces, tabs, CR, LF, and NUL bytes from captured output. |

`OPT_EXEC` clears the input/output capture options because there is no
parent process left to manage pipes. If `exec` fails, the current process
terminates with code 94. Use it only in a forked child, or when replacing
the Lua interpreter is exactly what you want.

With `OPT_SYMLINK`, the command table is `{ program, argv0, arg1, ... }`:
`program` is executed, but `argv[0]` seen by the program is `argv0`. For
example:

```lua
sysutil.call(sysutil.OPT_OUTPUT + sysutil.OPT_SYMLINK + sysutil.OPT_RSTRIP,
    "/bin/sh", "sh", "-c", "echo applet style")
```

### Standard input

Without an input string and without `OPT_INPUT`, the child inherits the
parent's standard input. The table form can send a string synchronously:

```lua
local status, output = sysutil.call(
    sysutil.OPT_OUTPUT + sysutil.OPT_RSTRIP,
    { "/bin/cat" }, "hello from Lua\n")
-- status is 0, output is "hello from Lua"
```

For a long-lived child, use `OPT_INPUT + OPT_NOWAIT`. `call` then returns
the child's PID and the write end of the child's stdin:

```lua
local pid, stdin_fd, stdout_fd = sysutil.call(
    sysutil.OPT_INPUT + sysutil.OPT_OUTPUT + sysutil.OPT_NOWAIT,
    { "/bin/cat" })

sysutil.write(stdin_fd, "ping\n")
sysutil.close(stdin_fd)              -- EOF for cat
local output = sysutil.read(stdout_fd, 64)
sysutil.close(stdout_fd)
local alive, status, waited_pid = sysutil.waitpid(pid)
```

Using `OPT_INPUT` without `OPT_NOWAIT` is an error: `call` returns
`nil, EFAULT` (and writes a diagnostic to stderr), because a synchronous
call has no way to hand the write end back to Lua.

### Standard output and capture limits

Without capture options, the child inherits the parent's stdout and stderr.
`OPT_OUTPUT` captures stdout; `OPT_OUTALL` also captures stderr by pointing
it at the stdout pipe. If the child writes nothing and capture was
requested, only the wait status is returned (an absent second return
value), not an empty string.

The captured text is read once, **after the child exits**, with a limit of
8192 bytes by default. If the child writes more than the pipe capacity
(typically 64 KiB on Linux) before the parent starts reading, the child can
block and the call can deadlock. This is the most important limitation of
`call`:

- For commands whose output may be larger than a few kilobytes, select a
  larger capture size, or redirect output to a file and read the file with
  `sysutil.read`/`sysutil.open`.
- A larger capture size is encoded in bits 16-30 of the options word. The
  value must be a multiple of 65536 bytes and is used both as the requested
  pipe capacity and as the maximum number of captured bytes:

  ```lua
  local status, output = sysutil.call(
      sysutil.OPT_OUTPUT + 0x10000,   -- 64 KiB
      "/bin/sh", "-c", "head -c 20000 /dev/zero | tr '\\0' x")
  assert(#output == 20000)
  ```

  Use `0x100000` for 1 MiB, and so on. If the kernel refuses the requested
  pipe size, the read limit still applies but the pipe may remain smaller.
- Do not use the `OPT_OUTPUT`/`OPT_OUTALL` capture options for unbounded
  producers. A background process that keeps the pipe open is another
  reason to redirect to a file instead.

`OPT_RSTRIP` is applied to the captured string after reading, so it only
removes trailing whitespace from the bytes that were captured.

### Return values

For a synchronous call (`OPT_NOWAIT` not set):

- `status` is the raw wait status from `waitpid(2)`.
- `output` is returned as a second value if output capture was requested
  and the child produced at least one byte.
- Use `sysutil.exitval(status)` to decode the status:

  ```lua
  local status, output = sysutil.call(
      sysutil.OPT_OUTPUT + sysutil.OPT_RSTRIP,
      "/bin/sh", "-c", "echo failed >&2; exit 3")
  -- status is 768 (3 * 256), output is "failed"
  local normal, code = sysutil.exitval(status)
  -- normal is true, code is 3
  ```

For an asynchronous call (`OPT_NOWAIT` set), `call` returns three values:

```lua
local pid, stdin_fd, stdout_fd = sysutil.call(...)
```

`stdin_fd` is a descriptor only when `OPT_INPUT` was requested; otherwise
it is `-1`. `stdout_fd` is a descriptor only when `OPT_OUTPUT` or
`OPT_OUTALL` was requested; otherwise it is `-1`. The caller owns these
descriptors: close them, then reap the child with `waitpid`. A child that
is never reaped becomes a zombie.

On argument or setup errors, `call` returns `nil, errno` (for example
`EINVAL` for an invalid command argument or `EFAULT` for a failed pipe/fork
setup). Runtime diagnostics from the child or from the argument setup may
also appear on stderr.

### Examples

Run a command and check success:

```lua
local status = sysutil.call(sysutil.OPT_NULLIO, "true")
local ok, code = sysutil.exitval(status)
assert(ok and code == 0)
```

Capture output and remove the trailing newline:

```lua
local status, text = sysutil.call(
    sysutil.OPT_OUTPUT + sysutil.OPT_RSTRIP, "uname", "-s")
assert(status == 0)
print(text)   -- Linux
```

Run a shell pipeline (the shell is explicit, not implicit):

```lua
local status, text = sysutil.call(
    sysutil.OPT_OUTPUT + sysutil.OPT_RSTRIP,
    "/bin/sh", "-c", "printf 'a\\nb\\n' | wc -l")
print(text)   -- 2
```

Close inherited descriptors in the child:

```lua
local fd = sysutil.open("/dev/null")      -- sample inherited descriptor
sysutil.dup(fd, 42)                       -- make sure fd 42 exists
local status, out = sysutil.call(
    sysutil.OPT_OUTPUT + sysutil.OPT_CLOSER,
    "/bin/sh", "-c",
    "test -e /proc/$$/fd/42 && echo open || echo closed")
print(out)    -- closed
sysutil.close(fd, 42)
```

Lower the child's priority:

```lua
local status, nice = sysutil.call(
    sysutil.OPT_OUTPUT + sysutil.OPT_LOWPRI + sysutil.OPT_RSTRIP,
    "/usr/bin/nice")
print(nice)   -- 19
```

Replace the current process (only safe in a child):

```lua
local pid = sysutil.fork()
if pid == 0 then
    sysutil.call(sysutil.OPT_EXEC, "/bin/sh", "-c", "exit 42")
    -- exec failure exits with code 94, so this point is unreachable
end
local alive, status, waited = sysutil.waitpid(pid)
local ok, code = sysutil.exitval(status)
assert(not alive and waited == pid and ok and code == 42)
```

### Pitfalls

- **Raw status, not exit code.** A child that exits with code 3 produces
  status 768. Always use `exitval` (or compare with `code * 256`).
- **No shell.** Wildcards and pipelines are the shell's job.
- **Capture limits.** Default capture is 8192 bytes and is read after the
  child exits; large output needs a larger capture size or a file.
- **`OPT_INPUT` needs `OPT_NOWAIT`.** In synchronous mode use the table form's
  input string instead.
- **Reap children.** `OPT_NOWAIT` leaves a child running; call `waitpid` and
  close the returned descriptors.
- **`OPT_EXEC` replaces the process.** It is not a fork; use it in a child
  unless you truly want the Lua interpreter to disappear.
- **No timeout.** `call` waits forever for a synchronous child. Implement a
  timeout with `OPT_NOWAIT` plus `poll`/`waitpid`, or use another layer.
- **Signals are not managed.** The child inherits the parent's signal
  dispositions. Use `signal` before forking if you need to change them.

## API documentation

Full documentation is split by topic:

- [API reference](doc/api.md) — every function except `call`: description,
  parameters, return values, and notes.
- [Constants reference](doc/constants.md) — all exported system constants,
  option flags, and error numbers.
- [`sysutil.cgroup` reference](doc/cgroup.md) — the cgroup v2 companion
  module.

A quick view of the function surface:

| Area | Functions |
| --- | --- |
| Process and identity | `call`, `execvp`, `exit`, `exitval`, `fork`, `getid`, `getpid`, `getppid`, `getsid`, `kill`, `killid`, `killpg`, `setname`, `setsid`, `signal`, `waitpid` |
| Environment and resources | `chdir`, `getcwd`, `getenv`, `setenv`, `getrlimit`, `setrlimit`, `umask` |
| Files and metadata | `access`, `basename`, `chmod`, `cmpfile`, `copyfile`, `dirname`, `glob`, `inotify`, `mkdir`, `mkfifo`, `readlink`, `realpath`, `rename`, `rmdir`, `stat`, `statvfs`, `symlink`, `truncate`, `unlink` |
| Descriptors and I/O | `close`, `dup`, `fcntl`, `cloexec`, `ioctl`, `lseek`, `nonblock`, `open`, `pipe`, `poll`, `read`, `sendfile`, `sync`, `tee`, `write`, `lockfile` |
| Sockets and networking | `accept`, `bind`, `bindto`, `checkip`, `checkmask`, `connect`, `getpeername`, `getsockname`, `getsockopt`, `listen`, `multicast`, `nslookup`, `recvfrom`, `sendto`, `setsockopt`, `socket`, `socketpair`, `socktime`, `tcpcheck` |
| Time | `delay`, `mdelay`, `timedur`, `timestr`, `upmsec`, `uptime` |
| Encoding and randomness | `base64`, `getrandom`, `sha256` |
| Console and system | `readpass`, `zipstdio`, `strerror`, `uname` |
| Mounts and root | `chroot`, `mount`, `umount`, `pivot_root`, `mountpoint` |
| cgroup v2 (separate module) | `sysutil.cgroup.create`, `attach`, `detach`, `set`, `get`, `destroy` |

## Running the tests

The test suite is self-contained and uses the `sysutil.so` in the repository
root, so the module does not need to be installed first:

```sh
make tests
```

The default interpreter is `lua5.1`; override it with `LUA`:

```sh
LUA=lua5.4 make tests
```

`make tests` runs each `tests/test_*.lua` file in a fresh interpreter and
prints a summary such as:

```text
102 passed, 0 failed, 0 skipped
```

There is one test file for each exported function (`tests/test_call.lua`,
`tests/test_socket.lua`, and so on), six for `sysutil.cgroup`, plus a
module-surface test. Each file can also be run directly:

```sh
LUA=lua5.1 lua5.1 tests/run.lua tests/test_call.lua
```

Tests that need a terminal, such as the interactive part of `readpass`,
skip that part automatically when util-linux `script` is unavailable. Tests
for privileged operations (`mount`, `chroot`, `pivot_root`, and so on) only
exercise validation and error paths, so the suite does not require root.
The cgroup tests automatically use less-privileged checks when the cgroup
filesystem is not writable.

## Migrating from sysutil.syscon

Early versions of `sysutil` supplied system constants through a separate
module, `sysutil.syscon`, and some old examples contained:

```lua
local C = require "sysutil.syscon"
```

That module was removed. Every constant is now a field of the main module,
so replace the line with:

```lua
local C = require "sysutil"
```

The cgroup module has been updated accordingly. The old `doc/examples`
directory has been removed; the scripts in [`tests/`](tests) are the
maintained examples. For the detailed migration note, see
[CHANGELOG.md](CHANGELOG.md).

## Release and packaging

The first public release is version **1.0.2**. The repository includes the
files needed to publish it:

- `sysutil-1.0.2-0.rockspec` — LuaRocks package description;
- `LICENSE` and `NOTICE` — licensing information;
- `CHANGELOG.md` — release notes;
- `RELEASING.md` — step-by-step GitHub and LuaRocks publishing instructions;
- `scripts/make-release.sh` — builds the source tarball and its SHA-256
  checksum.

The source tarball is generated from the committed tree (not from the
working directory) and includes the documentation, tests, Makefile, and
rockspec. See [RELEASING.md](RELEASING.md) for the commands and the
authoritative site links.

## Roadmap

- [x] Compatibility with Lua 5.1, 5.2, 5.3, and 5.4.
- [x] At least one test script for every function, with broader coverage for
  complex functions.
- [x] Complete documentation for every function, constant, and the cgroup
  module.
- [x] Install/uninstall/test Makefile targets and LuaRocks metadata.
- [ ] Publish the first GitHub release and LuaRocks package.
- [ ] Improve synchronous output draining for very large `call` outputs.
- [ ] Windows/macOS support? (Not planned for the 1.x series.)

## Contributing

Bug reports, documentation fixes, and patches are welcome. Please include:

- the `sysutil` version and the output of `uname -a`;
- the Lua version (`lua -v`) and how the module was built;
- a minimal reproduction script;
- for crashes, a backtrace or core dump if available.

When adding or changing a function:

- add or update its single test file under `tests/` (one file per function);
- update the API reference and, if needed, the constants reference;
- keep the module free of third-party dependencies and Lua userdata;
- build with warnings enabled and run `make tests` on every Lua version you
  can test.

The project is maintained by volunteers; clear, small pull requests are
appreciated.

## Troubleshooting

- **`module 'sysutil' not found`** — check that `sysutil.so` is in a
  directory on `LUA_CPATH`, or that `make install` installed it into the
  path for the interpreter you are using.
- **`undefined symbol: luaL_...`** — the module was built against a
  different Lua ABI. Rebuild with that version's `LUA_INCDIR`.
- **Constants have unexpected values** — they come from the build machine's
  headers. Use the constants from the module rather than hard-coded numbers.
- **A command exit code looks too large** — `call` returns the raw wait
  status. Decode it with `exitval` (exit code 3 is status 768).
- **`call` with capture truncates or hangs** — output is read after the
  child exits and defaults to 8192 bytes. Raise the capture size with bits
  16-30 of the options word, or redirect to a file.
- **`OPT_INPUT` returns `nil, EFAULT`** — use it with `OPT_NOWAIT`, or use
  the table form's input string instead.
- **Permission errors from `mount`, `umount`, `chroot`, or `pivot_root`** —
  these operations need root/CAP_SYS_ADMIN or CAP_SYS_CHROOT.
- **`readpass` returns `nil, ENOTTY`** — it needs a terminal on standard
  input.
- **Old code cannot find `sysutil.syscon`** — constants moved into the main
  `sysutil` table; update the require as shown above.

## Credits and acknowledgements

- **Author and maintainer:** yejq (Ye Jiaqiang) <yejq.jiaqiang@gmail.com>.
- **Contributors:** Honbo He, jaqchen, and everyone whose commits appear in
  the repository history. The project began as part of
  [Fighters](https://github.com/jaqchen/fighters), with encouragement from
  colleagues; contributions are visible in git history and any omission here
  is unintentional.
- **Third-party code:** the Base64 implementation in `base64.c` and
  `openwrt_base64.h` is derived from libubox/OpenWrt and carries the ISC-style
  notices of Felix Fietkau, OpenBSD, and the Internet Software Consortium.
  The SHA-256 implementation was adapted from the source credited in
  `zsha256_util.c`. See [NOTICE](NOTICE) for details.
- **Release preparation:** the documentation, test suite, and small fixes in
  version 1.0.2 were prepared with assistance from DeepSeek. The original
  C and Lua implementation and its human contributors are acknowledged
  above.

The project deliberately avoids generated bindings and hidden magic: the
code is small enough to read, and the constants come from the same headers
that the compiler sees.

## License

The `sysutil` project is released under the
[Apache License, Version 2.0](LICENSE). The Base64 files carry their own
permissive ISC-style license as noted in [NOTICE](NOTICE). Lua, LuaRocks,
Fighters, luaposix, and LuaSocket are independent projects with their own
licenses and copyright holders.

## Related projects

- [Fighters](https://github.com/jaqchen/fighters) — the original embedding
  project that motivated `sysutil`.
- [luaposix](https://github.com/luaposix/luaposix) — a broader POSIX
  binding for Lua.
- [LuaSocket](https://lunarmodules.github.io/luasocket/) — networking and
  socket support for Lua.
- [LuaRocks](https://luarocks.org/) — the Lua package manager used for
  distribution.
- [Lua](https://lua.org) — the language and its C API.
