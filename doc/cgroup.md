# `sysutil.cgroup` reference

`sysutil.cgroup` is a small Lua module for controlling **cgroup v2** from
Lua. It is installed alongside `sysutil` and is loaded separately:

```lua
local sysutil = require "sysutil"
local cgroup = require "sysutil.cgroup"
```

Every function in this module operates on paths under `/sys/fs/cgroup`.
The module requires a mounted cgroup v2 hierarchy and sufficient
permissions (normally root, or a delegated subtree). It is not a cgroup v1
API. Functions return `nil` and an `errno` value on failure, like the main
module; use `sysutil.strerror` to turn that number into a message.

The functions accept absolute paths such as the value returned by
`create`, for example `/sys/fs/cgroup/mygroups/build`. They also accept
some paths outside the cgroup filesystem for `get` and `set`; this is
useful for testing and is, in effect, ordinary file reading and writing.

## create

`create(group_name [, controllers])`

Creates `/sys/fs/cgroup/<group_name>` and returns that absolute path.
If `controllers` is a non-empty string, it is first written to
`/sys/fs/cgroup/cgroup.subtree_control` to enable those controllers for
children; use the cgroup v2 syntax, for example `"+cpu +memory"`.

The directory is created with mode `0755`. If it already exists, `create`
treats that as success. Returns `nil, errno` for an invalid name, a path
longer than 512 bytes, or a failed write/mkdir. The function does not
create parent directories.

## attach

`attach(cgroup_path, pid)`

Attaches process `pid` to `cgroup_path` by writing it to
`<cgroup_path>/cgroup.procs`. It first reads `/proc/<pid>/cgroup` and, on
success, returns the process's original cgroup text so that `detach` can
restore it. Returns `nil, errno` in the validation or I/O steps.

The process must be allowed to join the target cgroup. Attaching the
calling process to a cgroup that its parent cgroup restricts can fail with
`EBUSY` or `EACCES`.

## detach

`detach(cgroup_path, pid, original)`

Restores process `pid` to the cgroup recorded in `original`, which should
be the text returned by `attach`. On cgroup v2 `original` contains a line
of the form `0::/some/path`; the function writes `pid` to
`/sys/fs/cgroup/some/path/cgroup.procs`. Returns the number of bytes
written or `nil, errno`.

`cgroup_path` is validated but the destination is taken from the `0::`
line of `original`. An `original` value without that line, or with a
relative path, returns `EINVAL`. Only the first matching `0::` hierarchy
line is used.

## set

`set(cgroup_path, attribute, value)`

Writes `value` to the cgroup interface file `<cgroup_path>/<attribute>`,
for example `set(path, "cpu.max", "10000 100000")`. Returns the number of
bytes written or `nil, errno`. `value` cannot be empty; an empty or
missing path produces `EBADF`, and an empty attribute produces `ENOENT`.
The kernel decides whether the value is valid for that interface file.

## get

`get(cgroup_path, attribute)`

Reads `<cgroup_path>/<attribute>` and returns its contents. When the file
contains a newline, only the text before the first newline is returned;
this is convenient for single-value cgroup files. Returns `nil, errno` on
failure. The path and attribute are validated before reading.

## destroy

`destroy(cgroup_path)`

Removes an empty cgroup directory with `rmdir(2)`. Returns `0` on success
or `nil, errno`. A non-empty cgroup returns `ENOTEMPTY`; the function does
not kill processes or recursively remove children. Destroy child cgroups
or move their processes first.

## Example

The following uses a unique cgroup name and moves the current process into
it temporarily. Run it with the permissions required to modify the cgroup
hierarchy:

```lua
local sysutil = require "sysutil"
local cgroup = require "sysutil.cgroup"

local name = "sysutil-demo-" .. sysutil.getpid()
local path, err = cgroup.create(name)
if not path then
	error("create: " .. sysutil.strerror(err))
end

local original = cgroup.attach(path, sysutil.getpid())
if not original then
	cgroup.destroy(path)
	error("attach failed")
end

-- Use cgroup.get / cgroup.set on interface files here.
local procs = cgroup.get(path, "cgroup.procs")
assert(procs ~= nil)

local written, detach_err = cgroup.detach(path, sysutil.getpid(), original)
if not written then
	error("detach: " .. sysutil.strerror(detach_err))
end

local ok, destroy_err = cgroup.destroy(path)
if not ok then
	error("destroy: " .. sysutil.strerror(destroy_err))
end
```

This example moves the *current* process, so it should only be used in a
short-lived Lua script. The test suite uses file-backed paths and
argument-validation checks so that it can run without privileges; see
`tests/test_cgroup_*.lua`.
