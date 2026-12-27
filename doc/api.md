# `sysutil` API reference

`sysutil` is a single Lua table; `require "sysutil"` returns it. Every
function and constant described here is a field of that table. The most
important function, `call`, has its own detailed guide in the project
[README](../README.md#the-call-method). This file documents every other
function.

## Contents

- [Conventions](#conventions)
- [Process control and identity](#process-control-and-identity)
- [Environment, resources, and working directory](#environment-resources-and-working-directory)
- [Files, directories, and file metadata](#files-directories-and-file-metadata)
- [Descriptors, pipes, and I/O](#descriptors-pipes-and-io)
- [Sockets and networking](#sockets-and-networking)
- [Time and sleeping](#time-and-sleeping)
- [Encoding, hashing, and randomness](#encoding-hashing-and-randomness)
- [Console and miscellaneous](#console-and-miscellaneous)
- [Mounts and the root filesystem](#mounts-and-the-root-filesystem)
- [Related documentation](#related-documentation)

## Conventions

Signatures use brackets for optional arguments, for example
`read(path [, length [, maxlen [, flags]]])`. A comma-separated list after
an ellipsis means that the function accepts a variable number of arguments.
Booleans follow Lua rules: only `nil` and `false` are false.

Most functions signal failure by returning `nil` followed by a positive
`errno` number. Always compare that number with a constant from the module
(for example `sysutil.ENOENT`), never with a hard-coded value: the numeric
values are supplied by the C headers of the system that compiled the module
and can differ between CPU architectures. The handful of functions with a
different convention are listed below.

| Return convention | Functions |
| --- | --- |
| `nil, errno` | Most functions; see each entry. |
| `false, errno` | `fcntl`, `sync` (when called with a descriptor). |
| `success_count, last_errno` | `close`, `rmdir`, `unlink`. These never return `nil`. |
| Raw `waitpid(2)` status | `call`; decode it with `exitval`. |
| Integer status | `tcpcheck`: `0` on success, a positive `errno`, or a negative `getaddrinfo(3)` code. |
| `glob(3)` return code | `glob`; no match is `3`, not an `errno` value. |
| `getaddrinfo(3)` code | `nslookup` and the name-resolution path of `tcpcheck`. These codes are negative. |
| `0` or `-1` | `zipstdio`. |
| Never returns | `exit`. |

Some functions return a varying number of values:

- `accept`, `getpeername`, `getsockname`, and `recvfrom` return an address
  and a port for IPv4/IPv6 sockets, a path (or nothing) for AF_UNIX sockets.
- `sendfile` returns a second value, the new input offset, only when an
  explicit offset was supplied.
- `call` returns an output string only when output capture was requested
  and the output was not empty.
- `waitpid` returns three values when a child has exited, two while it is
  still running, and `nil, errno` on error.

File descriptors returned by `open`, `accept`, `socket`, `pipe`,
`socketpair`, `dup`, and `lockfile` belong to the caller and must be closed
with `close`. Functions that open a file internally (`read` by path,
`sha256` by path, and so on) close it before returning.

`open`, `socket`, and the default form of `accept` set
`FD_CLOEXEC`; check the individual entries for the other descriptor
functions. `fork`, `call`, and `execvp` are the process-spawning functions.
The module contains no Lua callbacks, objects, or userdata: it is a thin,
stateless binding to Linux system calls.

### Privileges and platform

`sysutil` targets Linux. It uses Linux interfaces such as `accept4`,
`pipe2`, `dup3`, `tee`, `sendfile`, `inotify`, and `getrandom`; it does not
support Windows or macOS.

Some operations require Linux capabilities or root privileges:

- `chroot` requires `CAP_SYS_CHROOT`.
- `mount`, `umount`, and `pivot_root` require `CAP_SYS_ADMIN`.
- `bindto` may require `CAP_NET_RAW`.
- Some `ioctl` requests, network administration options, and cgroup
  operations require additional privileges.

When insufficient privileges are available, the affected function returns
the normal failure result (usually `nil, EPERM`).

## Process control and identity

### `call`

The command executor is documented in detail in the
[README](../README.md#the-call-method), including its process model, option
flags, input/output handling, return values, and limits.

### `execvp`

`execvp(program [, arg1, arg2, ...])` or
`execvp({ program, arg1, arg2, ... })`

Replaces the current process image by executing `program`. On success this
function never returns. The non-table form passes all string arguments
after `program` as `argv[1]` onwards. The table form reads string entries
starting at index 1 until the first non-string entry.

Returns only on failure: `nil` and an `errno` value. Invalid arguments
produce `EINVAL`. Up to 64 arguments (including the program name) are
accepted. Use `fork` first if the original Lua process must continue, or
use `call` for the usual fork-exec-wait workflow.

### `exit`

`exit([code [, immediate]])`

Terminates the current process. `code` defaults to `0`. If `immediate` is
true, `_exit(2)` is used and C `atexit` handlers and stdio buffers are not
run; otherwise C `exit(3)` is used. This function never returns.

### `exitval`

`exitval(status)`

Decodes a raw wait status, such as the value returned by `call`, `waitpid`,
or `apputil`-style code. Returns:

- `true, exit_code` when the child exited normally;
- `false, signal` when the child was terminated by a signal;
- `nil, ERANGE` for a status that is neither;
- `nil, EINVAL` if `status` is not an integer.

Use this function instead of comparing raw statuses with small integers. A
normal exit with code 3 has raw status `3 * 256`.

### `fork`

`fork([use_vfork])`

Creates a child process. Returns the child's PID in the parent and `0` in
the child; on failure returns `nil, errno`. With a true second argument,
`vfork(2)` is used. A `vfork` child shares the parent's address space and
must call `exec*` or `_exit(2)` immediately; using it with a Lua interpreter
is dangerous. The normal `fork` is recommended.

### `getid`

`getid()`

Returns two numbers: the kernel thread ID (`gettid(2)`) and the POSIX
thread handle (`pthread_self(3)`). The first is suitable for diagnostics;
the second is an opaque handle for `killid`. On Lua 5.1, numbers are
double-precision values, so very large thread handles should be treated as
opaque.

### `getpid`

`getpid()`

Returns the process ID.

### `getppid`

`getppid()`

Returns the parent process ID.

### `getsid`

`getsid([pid])`

Returns the session ID of process `pid`. A missing argument, `nil`, zero, or
a negative value is treated as the calling process (`pid = 0`), matching
the module's convenience behavior. Returns `nil, errno` if the session
cannot be determined.

### `kill`

`kill(pid [, signal])`

Sends `signal` (default `0`, which only checks for existence) to process
`pid` using `kill(2)`. Returns `0` on success or `nil, errno`. Negative
PIDs have the usual process-group meaning from `kill(2)`.

### `killid`

`killid(thread [, signal])`

Sends a signal to a POSIX thread using `pthread_kill(3)`. The thread handle
must come from `getid`. `signal` defaults to `0`. Returns `0` on success or
`nil, errno` (a pthread error number) on failure.

### `killpg`

`killpg(process_group [, signal])`

Sends `signal` (default `0`) to a process group with `killpg(2)`. Returns
`0` on success or `nil, errno`.

### `setname`

`setname(name [, use_pthread])`

Sets the current thread/process name. By default it uses
`prctl(PR_SET_NAME)`, which truncates the name to 15 bytes plus a NUL. With
a true second argument it uses `pthread_setname_np`, which accepts at most
15 bytes and returns `ERANGE` for 16. The name is truncated to the kernel
limit before either call. Returns `0` on success or `nil, errno`. An empty
or missing name produces `EFAULT`.

### `setsid`

`setsid()`

Creates a new session and process group and returns the new session ID. A
process that is already a process-group leader receives `EPERM`; fork a
child first when detaching from a terminal.

### `signal`

`signal(signo, handler)`

Installs a signal disposition:

- `handler == true` sets `SIG_IGN`;
- `handler == false` sets `SIG_DFL`;
- a string containing a base-0 integer is treated as a raw handler address
  (advanced embedding use; passing an invalid address can crash the
  process).

Returns `0` on success or `nil, errno`. A missing or empty handler produces
`nil, EFAULT`. Lua functions cannot be used as signal handlers; use this
function only for ignore/default or for handlers installed by the embedding
application.

### `waitpid`

`waitpid([pid [, nohang]])`

Waits for a child process. If `pid` is omitted or `nil`, any child is
waited for; otherwise `pid` must be an integer. A true `nohang` uses
`WNOHANG`.

Returns:

- `false, raw_status, child_pid` when a child exited or was terminated;
  decode `raw_status` with `exitval`;
- `true, child_pid` when the child is still running and `nohang` was used;
- `nil, errno` on failure.

With `pid == nil` and `nohang`, the still-running form can report `0` as the
child PID because the request did not name a specific child. Pass a PID
when using `nohang` if you need an unambiguous result.

## Environment, resources, and working directory

### `chdir`

`chdir(path)`

Changes the current working directory. Returns `0` on success or
`nil, errno`. An empty or missing path produces `EINVAL`.

### `getcwd`

`getcwd()`

Returns the absolute path of the current working directory. The internal
buffer is 8192 bytes; a longer path fails with an `errno` value. Returns
`nil, errno` on failure.

### `getenv`

`getenv(name)`

Returns the value of environment variable `name`. If the variable is not
set, returns `nil, ENOENT`; an empty or missing name produces `nil, EINVAL`.

### `setenv`

`setenv(name [, value [, overwrite]])`

Sets or unsets an environment variable. When `value` is absent, `nil`, or
the empty string, the variable is removed with `unsetenv(3)`. Otherwise
`setenv(3)` is used; `overwrite` defaults to true and a false value keeps
an existing variable unchanged. Returns `0` on success or `nil, errno`. An
empty or missing name produces `EINVAL`.

### `getrlimit`

`getrlimit(resource)`

Returns `soft_limit, hard_limit` for a resource selector such as
`sysutil.RLIMIT_NOFILE` or `sysutil.RLIMIT_CPU`. On failure returns
`nil, errno`. The selector must be an integer.

### `setrlimit`

`setrlimit(resource, soft [, hard])`

Sets resource limits. `soft` is required. If `hard` is omitted, the current
hard limit is preserved. Returns `0` on success or `nil, errno`. Lowering
the soft limit below the hard limit is usually permitted; raising either
limit may require privileges.

### `umask`

`umask([mask])`

Returns the previous file-creation mask. If `mask` is an integer, it
becomes the new mask; otherwise the current mask is queried without
changing it. (A non-integer argument is treated as a query.)

## Files, directories, and file metadata

### `access`

`access(path [, mode])`

Checks accessibility of `path`. `mode` defaults to `F_OK`; use `R_OK`,
`W_OK`, and `X_OK` (combined by addition or bitwise OR in a language that
supports it). Returns `0` on success or `nil, errno`.

### `basename`

`basename(path)`

Returns the final path component using the platform's `basename(3)`
semantics. An empty or missing path produces `nil, EFAULT`.

### `chmod`

`chmod(path_or_fd, mode)`

Changes permissions by path or file descriptor. `mode` is required and must
be an integer; construct it with `tonumber("0644", 8)` if you prefer octal
notation. Returns `0` on success or `nil, errno`.

### `cmpfile`

`cmpfile(path1, path2)`

Compares two regular files. Returns `true` if they are the same file
(same device and inode) or have identical contents, and `false` if they
differ. Non-regular files produce `nil, EEXIST`; missing files and other
errors produce `nil, errno`. File contents are compared with `memcmp` in
256 KiB chunks.

### `copyfile`

`copyfile(source, destination)`

Copies a regular file to `destination`, replacing an existing destination.
The destination's mode is set from the source mode. Returns `true` when the
full source size was copied, `false` for a short copy, or `nil, errno` on
failure. Copying a file onto itself returns `nil, EINVAL`; a non-regular
source returns `nil, EEXIST`.

### `dirname`

`dirname(path)`

Returns the directory portion of `path` using `dirname(3)` semantics. An
empty or missing path produces `nil, EFAULT`.

### `glob`

`glob(pattern [, flags])`

Expands `pattern` with `glob(3)` and returns a 1-based array of matching
paths. `flags` is a combination of the module's `GLOB_*` constants. On
failure returns `nil` and the `glob(3)` return code, not an `errno` value,
so no matches are reported as `nil, 3` (`GLOB_NOMATCH`) on glibc. The
`GLOB_NOCHECK`, `GLOB_MARK`, `GLOB_NOSORT`, `GLOB_ERR`, `GLOB_DOOFFS`,
`GLOB_APPEND`, and `GLOB_NOESCAPE` constants are provided.

### `inotify`

`inotify(mask, timeout_ms, path [, path2, ...])`

Watches files or directories for inotify events. It creates a temporary
inotify instance, adds a watch for each path, waits up to `timeout_ms`
milliseconds, and returns a table mapping an event source to its event
mask. For an event on a watched file the key is the watched path; for an
event inside a watched directory the key is the file's base name. On
timeout it returns `nil, ETIMEDOUT`; other failures return `nil, errno`.

`mask` is a combination of `IN_*` flags. If the first argument is not an
integer, the default `IN_MODIFY | IN_MOVE | IN_DELETE_SELF` is used (pass
`nil` as the first argument in that case). The call blocks for up to the
timeout. Up to 509 paths are supported.

Typical use requires another process or thread to modify a watched path
while this function waits. See `tests/test_inotify.lua` for a complete
example.

### `mkdir`

`mkdir(path [, mode [, parents]])`

Creates a directory. `mode` defaults to `0755`. If `parents` is true, missing
parent directories are created as well; existing directories along the way
are accepted, and applying the mode to every newly created component is
the same as `mkdir -p`. Returns `0` on success or `nil, errno`; an existing
final directory without `parents` returns `EEXIST`.

### `mkfifo`

`mkfifo(path [, mode])`

Creates a named pipe. `mode` defaults to `0755`. Returns `0` on success or
`nil, errno`.

### `readlink`

`readlink(path)`

Returns the target of a symbolic link without resolving it. Returns
`nil, errno` for a non-link or missing path. The internal buffer allows
targets up to 4999 bytes.

### `realpath`

`realpath(path)`

Returns the canonical absolute path with all symbolic links and `.`/`..`
components resolved. Returns `nil, errno` if any component does not exist
or access is denied.

### `rename`

`rename(oldpath, newpath)`

Renames or moves a file or directory with `rename(2)`. Renaming a path to
itself returns `nil, EINVAL`. Returns `0` on success or `nil, errno`.

### `rmdir`

`rmdir(path [, path2, ...])`

Removes one or more empty directories. Always returns two values: the
number of directories removed and the last `errno` value encountered (`0`
if no error occurred). Non-empty directories produce `ENOTEMPTY`; missing
directories produce `ENOENT`. It does not recurse.

### `stat`

`stat(path [, lstat])`

Returns a table of metadata for `path`. With a true second argument, uses
`lstat(2)` and reports symbolic links themselves rather than their targets.
The table contains:

`st_dev`, `st_ino`, `st_mode`, `st_nlink`, `st_uid`, `st_gid`, `st_rdev`,
`st_size`, `st_blksize`, `st_blocks`, `st_atime`, `st_mtime`, `st_ctime`,
and exactly one type flag: `isreg`, `isdir`, `issym`, `ischr`, `isblk`,
`isfifo`, `issock`, or `isunk`. Times are whole Unix seconds. Missing
paths and other errors return `nil, errno`.

### `statvfs`

`statvfs(path [, use_statfs])`

Returns filesystem statistics. With a false or omitted second argument it
uses `statvfs(3)` and returns `f_frsize`, `f_bsize`, `f_blocks`, `f_bfree`,
`f_bavail`, `f_files`, `f_ffree`, `f_fsid`, `f_namemax`, and `f_flag`.
With a true second argument it uses `statfs(2)` and returns `f_type`,
`f_bsize`, `f_blocks`, `f_bfree`, `f_bavail`, `f_files`, `f_ffree`,
`f_frsize`, `f_namelen`, and `f_flags`. Errors return `nil, errno`.

### `symlink`

`symlink(target, linkpath [, hardlink])`

Creates a symbolic link named `linkpath` pointing to `target`. With a true
third argument it creates a hard link with `link(2)` instead. Returns `0`
on success or `nil, errno`.

### `truncate`

`truncate(path_or_fd, length)`

Truncates a file to `length` bytes by path or descriptor. Extending a file
fills the new region with NUL bytes. Returns `0` on success or `nil, errno`.

### `unlink`

`unlink(path [, path2, ...])`

Removes one or more files or symbolic links. Always returns two values: the
number removed and the last `errno` value (`0` if no error). Directories
produce `EISDIR`.

## Descriptors, pipes, and I/O

### `close`

`close(fd [, fd2, ...])`

Closes every non-negative numeric descriptor supplied. Always returns two
values: the number successfully closed and the number of failed closes.
Non-numeric and negative values are ignored. It never returns `nil`.

### `dup`

`dup(fd [, newfd [, flags]])`

Duplicates a descriptor. With only `fd`, uses `dup(2)`. With `newfd`, uses
`dup2(2)` unless a third `flags` argument is present, in which case
`dup3(2)` is used (for example with `O_CLOEXEC`). Returns the new
descriptor or `nil, errno`. `dup3` requires `newfd` to differ from `fd`.

### `fcntl`

`fcntl(fd, command [, argument])`

Calls `fcntl(2)`. `argument` defaults to `0`. Returns the integer result on
success, or `false, errno` on failure (deliberately not `nil`). The command
and argument are passed through; use the `F_*` and `FD_*` constants.

### `cloexec`

`cloexec(fd [, enabled])`

Sets or clears `FD_CLOEXEC` on `fd`. A false or omitted `enabled` clears
the flag. Returns `0` on success or `nil, errno`. This is implemented with
`fcntl(F_GETFD/F_SETFD)`.

### `ioctl`

`ioctl(fd, request [, buffer])`

Calls `ioctl(2)`. `request` is the platform-specific request number. When
`buffer` is a string, a writable copy is passed to the kernel and returned
as a new string after the call; this is intended for fixed-size request
structures (for example a terminal `winsize` structure). Without a buffer,
only the integer return value is returned. On failure returns
`nil, errno`. The meaning and size of `buffer` are entirely
request-specific.

### `lseek`

`lseek(fd [, offset [, whence]])`

Repositions the file offset. `offset` defaults to `0`; `whence` defaults to
`SEEK_SET` and may be `SEEK_SET`, `SEEK_CUR`, or `SEEK_END`. Returns the
new offset or `nil, errno`.

### `nonblock`

`nonblock(fd [, enabled])`

Sets or clears `O_NONBLOCK` on `fd`. A false or omitted `enabled` clears
it. Returns `0` on success or `nil, errno`.

### `open`

`open(path [, flags [, mode]])`

Opens a file and returns a descriptor. The default flags are
`O_RDONLY | O_CLOEXEC`; passing flags replaces those defaults, so include
`O_CLOEXEC` yourself if you need it. `mode` defaults to `0644` and is used
only when creating a file. Returns the descriptor or `nil, errno`.

### `pipe`

`pipe([flags])`

Creates a pipe using `pipe2(2)` and returns `read_fd, write_fd` or
`nil, errno`. `flags` may include `O_CLOEXEC` and `O_NONBLOCK`; a false or
omitted value means `0`.

### `poll`

`poll(fd_table, timeout_ms)`

Polls descriptors. `fd_table` is a map from numeric descriptor to event
mask (`POLLIN`, `POLLOUT`, and so on); zero masks and negative descriptors
are ignored. `timeout_ms` is required and is passed to `poll(2)` (`0`
returns immediately, a negative value waits indefinitely).

Returns a table mapping each ready descriptor to its `revents` mask. On
timeout it returns `nil, ETIMEDOUT`; on error it returns `nil, errno`. If
the table contains no usable entries, returns `nil, ERANGE`. At most 128
descriptors are examined.

### `read`

`read(path_or_fd [, length [, maxlen [, flags]]])`

Reads data from a path or an open descriptor. A path is opened, read once,
and closed; for a path, an omitted `length` uses the file size (or 8192 for
an empty file). For a descriptor, the default length is 8192. `maxlen`
caps the number of bytes and defaults to 512 MiB. `flags` may contain
`OPT_RSTRIP`, which strips trailing spaces, tabs, CR, LF, and NUL bytes.

Only one `read(2)` is performed, so a descriptor may return fewer bytes
than requested. At EOF an empty string is returned. Errors return
`nil, errno`.

### `sendfile`

`sendfile(out_fd, in_fd [, offset [, count]])`

Copies data between descriptors with `sendfile(2)`. `count` is required and
must be greater than zero. Without `offset`, copying starts at the current
input offset, that offset advances, and only the copied byte count is
returned. With an explicit `offset`, the input offset is not changed and
the function returns `copied, new_input_offset`. Data is written at the
current output offset. Returns `nil, errno` on failure. The call performs
one `sendfile` operation and may copy fewer than `count` bytes at EOF.

### `sync`

`sync([fd])`

With no argument, calls `sync(2)` to flush all filesystems and returns
`0`. With a descriptor, calls `syncfs(2)` for that descriptor's filesystem
and returns `0` on success. Failure is reported as `false, errno`.

### `tee`

`tee(in_fd, out_fd, length [, flags])`

Duplicates up to `length` bytes from one pipe to another without consuming
the input, using `tee(2)`. Both descriptors must refer to pipes; both must
be non-blocking if the call could block. `length` must be positive. Returns
the number of bytes duplicated or `nil, errno`.

### `write`

`write(path_or_fd, data [, flags])`

Writes `data`, which must be a non-empty string, to a path or descriptor.
For a path, the default flags are
`O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC` and the mode is `0644`; passing
`flags` replaces the defaults. Only one `write(2)` is performed. Returns
the number of bytes written or `nil, errno`. Binary strings, including NUL
bytes, are supported.

### `lockfile`

`lockfile(path [, message [, timeout_ms]])`

Creates `path` with `O_CREAT | O_EXCL` if it does not exist, or opens an
existing file after a short retry, then takes an exclusive advisory
`flock(2)` lock. `message`, if non-empty, replaces the file contents.
`timeout_ms` controls how long to wait for a held lock: a positive value
polls until the timeout (returning `nil, ETIMEDOUT`), while an omitted or
non-positive value waits indefinitely.

Returns the locked descriptor on success, or `nil, errno`. Closing the
descriptor releases the lock. The file itself is not removed.

## Sockets and networking

### `accept`

`accept(listen_fd [, flags])`

Accepts a connection from a listening socket. The default `flags` are
`SOCK_CLOEXEC`; specifying a numeric second argument replaces those flags
(use `0` for a non-CLOEXEC descriptor). Returns:

- `new_fd, address, port` for IPv4 and IPv6 sockets;
- `new_fd, path` for a bound AF_UNIX peer;
- `new_fd` when an AF_UNIX peer has no bound address;
- `nil, errno` on failure.

The returned descriptor belongs to the caller.

### `bind`

`bind(fd, family, address, port)`

Binds a socket. Supported families are `AF_INET`, `AF_INET6`, `AF_UNIX`,
and `AF_NETLINK`. For IPv4/IPv6, `address` is a textual address and `port`
is 0-65535. For AF_UNIX, `address` is a path and `port` is required but
ignored (pass `0`). For AF_NETLINK, `address` is a decimal PID or `0` and
`port` is the multicast group mask. Returns `0` on success or `nil, errno`.

### `bindto`

`bindto(fd, [device])`

Sets or clears `SO_BINDTODEVICE` for a socket. A missing or empty device
clears the binding when permitted. Returns `0` on success or `nil, errno`.
On a fresh unprivileged socket the kernel may reject setting or clearing a
device with `EPERM` or `ENODEV`.

### `checkip`

`checkip(string)`

Checks whether `string` is an IPv4 or IPv6 address literal. Returns two
booleans: `is_ipv4, is_ipv6`. A syntactically invalid string returns
`false, false`; an empty or missing string returns `nil, EINVAL`.

### `checkmask`

`checkmask(string)`

Validates an IPv4 dotted-quad mask. For a contiguous mask it returns the
prefix length and the mask as an integer in host byte order. For a
non-contiguous mask it returns `false` and the mask value. Invalid text
returns `nil, EINVAL`; an empty mask returns `nil, EFAULT`.

### `connect`

`connect(fd, family, address, port [, timeout_ms])`

Connects a socket to an IPv4, IPv6, or AF_UNIX address. AF_UNIX still
requires the `port` argument (pass `0`); it is ignored for that family. If
the socket is non-blocking and `connect(2)` returns `EINPROGRESS`, the
function polls for completion for up to `timeout_ms` milliseconds
(default 2500). Returns `0` on success or `nil, errno`.

### `getpeername`

`getpeername(fd)`

Returns the peer address of a connected socket:

- `address, port` for IPv4/IPv6;
- `path` for a bound AF_UNIX peer;
- no values for an AF_UNIX peer that has no name.

Returns `nil, errno` on failure (for example `ENOTCONN`).

### `getsockname`

`getsockname(fd)`

Returns the local address of a socket: `address, port` for IPv4/IPv6,
`path` for a bound AF_UNIX socket, or no values for an unnamed AF_UNIX
socket. Returns `nil, errno` on failure.

### `getsockopt`

`getsockopt(fd, level, option)`

Reads an integer socket option. Returns `0, value` on success or
`nil, errno` on failure. Options whose values are structures (for example
timeouts) are not supported by this helper.

### `listen`

`listen(fd [, backlog])`

Marks a socket as listening. `backlog` defaults to 128; negative values are
also treated as 128. Returns `0` on success or `nil, errno`.

### `multicast`

`multicast(fd, group, interface [, source_address])`

Joins an IPv4 multicast group and selects the outgoing interface. `group`
is an IPv4 multicast address, `interface` is an interface name such as
`"lo"` or `"eth0"`, and `source_address` optionally selects a local source
address. Only the `IP_MULTICAST_IF` and `IP_ADD_MEMBERSHIP` operations are
performed. Returns `0` on success or `nil, errno`.

### `nslookup`

`nslookup(host [, family_mask])`

Resolves `host` with `getaddrinfo(3)` and returns a 1-based array of unique
address strings (at most 10). `family_mask` uses bit 1 for IPv4 and bit 2
for IPv6; the default is both (`3`).

Failure results use resolver conventions: an empty or missing host gives
`nil, EINVAL`; a `getaddrinfo` failure gives `nil, code` where `code` is
negative; no addresses matching the requested families gives
`nil, ERANGE`.

### `recvfrom`

`recvfrom(fd, length, flags)`

Receives a datagram. `length` is the buffer size; a value outside
1..262144 defaults to 8192. `flags` is required. Returns:

- `data, address, port` for IPv4/IPv6 senders;
- `data, path` for a bound AF_UNIX sender;
- `data` for an unnamed AF_UNIX sender;
- `nil, errno` on failure.

### `sendto`

`sendto(fd, data, flags [, address [, port]])`

With only three arguments, sends `data` on a connected socket with
`send(2)`. With an address, sends a datagram with `sendto(2)`; the address
may be IPv4, IPv6, or an AF_UNIX path, and `port` is used only for IPv4/IPv6.
`data` must be non-empty. Returns the number of bytes sent or `nil, errno`.

### `setsockopt`

`setsockopt(fd, level, option, value)`

Sets an integer socket option. Returns `0, value` on success or
`nil, errno` on failure.

### `socket`

`socket(domain, type, protocol)`

Creates a socket and returns its descriptor. `SOCK_CLOEXEC` is
automatically added to `type`; other type flags such as `SOCK_NONBLOCK` are
preserved. Returns `nil, errno` on failure.

### `socketpair`

`socketpair(domain, type, protocol)`

Creates a pair of connected sockets and returns `fd1, fd2` or `nil, errno`.
Unlike `socket`, no descriptor flags are added automatically; include
`SOCK_CLOEXEC` in `type` if required.

### `socktime`

`socktime(fd, receive, seconds)`

Sets `SO_RCVTIMEO` when `receive` is true and `SO_SNDTIMEO` when false. The
timeout is whole seconds and must be non-negative. Returns `0` on success or
`nil, errno`. The second argument defaults to true when not a boolean.

### `tcpcheck`

`tcpcheck(host, port [, timeout_ms])`

Attempts a TCP connection to `host:port` and immediately closes it. The
timeout defaults to 2500 ms and applies to connection completion. Returns
an integer status:

- `0` when the connection succeeds;
- a positive `errno` value when the attempt fails (for example
  `ECONNREFUSED`);
- a negative `getaddrinfo(3)` code if name resolution fails.

Invalid arguments return `nil, EFAULT` or `nil, EINVAL`. A hostname is
resolved only after a direct address attempt; literal IP addresses avoid
DNS.

## Time and sleeping

### `delay`

`delay(seconds [, align [, mutex_pointer]])`

Suspends the calling thread for whole seconds (fractional values are
truncated). Returns `0` on success, or a positive `nanosleep(2)` error code
such as `EINTR` if interrupted; invalid arguments return `nil, EINVAL`.

Two advanced optional arguments are supported. A true `align` value
shortens the sleep so that it ends on the next wall-clock second boundary
(used for aligned periodic work). A third string containing the decimal
address of a `pthread_mutex_t` unlocks that mutex during the sleep and
locks it again afterward; it exists for embedders such as the original
Fighters application and should be avoided from ordinary Lua code.

### `mdelay`

`mdelay(milliseconds [, align [, mutex_pointer]])`

Like `delay`, but the duration is in milliseconds. Returns `0` on success,
a positive sleep error code if interrupted, or `nil, EINVAL` for invalid
arguments.

### `timedur`

`timedur(duration [, is_milliseconds])`

Formats a non-negative duration as `"N day, HH:MM:SS"` or, with a true
second argument, `"N day, HH:MM:SS.mmm"`. Values are truncated to whole
seconds or milliseconds. The word is singular for 0 or 1 day and plural
otherwise. Negative values return `nil, ERANGE`; non-numbers return
`nil, EINVAL`.

### `timestr`

`timestr([timestamp [, milliseconds [, is_utc]]])`

Formats a time as `"YYYY-MM-DD HH:MM:SS"` or, when milliseconds are
supplied, `"YYYY-MM-DD HH:MM:SS.mmm"`.

- With no arguments, returns the current local time including milliseconds.
- With `timestamp`, formats that Unix timestamp. A numeric second argument
  adds `.mmm` (reduced modulo 1000); otherwise no fraction is included.
  The third argument, when true, selects UTC.
- With `timestamp == nil`, the second argument may be a boolean selecting
  UTC; the current time is formatted with milliseconds.

Use `timestr(ts, nil, true)` for UTC without milliseconds. A non-number,
non-nil first argument returns `nil, EINVAL`.

### `upmsec`

`upmsec()`

Returns milliseconds since boot from `CLOCK_BOOTTIME`, falling back to
`CLOCK_MONOTONIC`. The result is monotonic and unaffected by wall-clock
changes.

### `uptime`

`uptime([1970 [, nanoseconds]])`

With no argument or any first argument other than exactly `1970`, returns
`seconds, milliseconds` since boot. Passing `1970` returns a Unix timestamp
instead. A true second argument returns the fractional part in nanoseconds
instead of milliseconds. The function has no error return; on clock
failure it falls back to a wall-clock value.

## Encoding, hashing, and randomness

### `base64`

`base64(data [, decode])`

Encodes `data` as Base64, or decodes it when the second argument is true.
Returns the resulting string; input may be binary. Empty input returns
`nil, EFAULT`; invalid Base64 text returns `nil, EINVAL`.

### `getrandom`

`getrandom(length [, integer_or_alphabet [, flags]])`

Reads `length` bytes from the Linux `getrandom(2)` system call. Returns a
binary string by default. The optional second argument changes the result:

- `true` interprets the random bytes as a big-endian unsigned integer and
  returns a number; at most 7 bytes are allowed (8 or more returns
  `EFAULT`);
- a non-empty string maps each random byte into that string by taking
  `byte % #alphabet`, returning a same-length string.

The third argument may combine `GRND_NONBLOCK` and `GRND_RANDOM`. Invalid
lengths return `nil, EINVAL`, and system failures return `nil, errno`.

### `sha256`

`sha256(input [, is_file [, hex [, maxbytes]]])`

Computes SHA-256 and returns `digest, bytes_read`. Interpretations of
`input`:

- a number is an open file descriptor; bytes are read from its current
  offset to EOF and the descriptor is not closed;
- a string with a true second argument is a file path; the file is opened,
  hashed, and closed;
- otherwise the string itself is hashed.

With a true third argument the digest is returned as 64 lowercase hex
characters; otherwise it is 32 raw bytes. `maxbytes`, when a positive
number, limits how many bytes are read from a file descriptor or path. It
does not limit an in-memory string. Read errors return `nil, errno`.

## Console and miscellaneous

### `readpass`

`readpass([verbose])`

Reads a password from standard input. Input is read until a NUL, CR, or LF
byte, up to 2048 bytes. Terminal echo, canonical mode, and signal
generation are temporarily disabled, and the terminal is always restored
before returning unless the process is killed. With a true argument, each
typed character is echoed as `*`; the terminating newline is echoed as
CR/LF. The result does not include the line terminator.

Standard input must be a terminal; otherwise returns `nil, ENOTTY`.
Because input is flushed before reading, type the password after the
function starts rather than piping it in advance.

### `zipstdio`

`zipstdio([device])`

Redirects file descriptors 0, 1, and 2 to `device` (default `/dev/null`).
Returns `0` on success or `-1` on failure. This changes the whole process
and cannot be undone through the module; it is normally used immediately
before an `exec` in a forked child.

### `strerror`

`strerror(errno)`

Returns a human-readable message for an `errno` value. It always returns a
string, even for unknown or non-integer values (the message then identifies
the unknown error). The text comes from the C library and may be localized.

### `uname`

`uname()`

Returns a table with `sysname`, `nodename`, `release`, `version`, and
`machine` strings from `uname(2)`. On failure returns `nil, errno`.

## Mounts and the root filesystem

### `chroot`

`chroot(path)`

Changes the process's root directory to `path`. Requires
`CAP_SYS_CHROOT`. Returns `0` on success or `nil, errno`. The current
working directory is not changed automatically.

### `mount`

`mount(source, target [, filesystem_type [, flags [, options]]])`

Mounts a filesystem. `source` may be `nil` for filesystems such as `proc`
that do not use one. `filesystem_type` may be `nil` to let the kernel
decide. `flags` is a combination of the module's `MS_*` constants and
defaults to 0. `options` is an optional comma-separated option string.
Requires `CAP_SYS_ADMIN`. Returns `0` on success or `nil, errno`.

### `umount`

`umount(target [, flags])`

Unmounts `target`. With no flags it uses `umount(2)`; a nonzero flags value
uses `umount2(2)` and may include `MNT_FORCE`, `MNT_DETACH`,
`MNT_EXPIRE`, and `UMOUNT_NOFOLLOW`. Requires `CAP_SYS_ADMIN`. Returns `0`
on success or `nil, errno`.

### `pivot_root`

`pivot_root(new_root, put_old)`

Changes the root mount and moves the old root to `put_old` using
`pivot_root(2)`. Requires the appropriate mount namespace and
`CAP_SYS_ADMIN`. Returns `0` on success or `nil, errno`.

### `mountpoint`

`mountpoint(path)`

Returns `true` if `path` is a mount point and `false` if it is not, or if
`path` is missing or not a directory. (A mount point is detected by
comparing the device and inode of `path` with those of `path/..`.) Only an
empty or missing argument produces an error: `nil, EINVAL`.

## Related documentation

- [Detailed `call` guide](../README.md#the-call-method)
- [Constants reference](constants.md)
- [`sysutil.cgroup` reference](cgroup.md)
- [Build, install, and test instructions](../README.md#building-and-installing)

The scripts in [`tests/`](../tests) are executable examples for every
function in this reference.
