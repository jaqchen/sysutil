local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"
local C = require "sysutil.cgroup"

local ok, err = C.get("", "cgroup.procs")
t.nil_err(ok, err, M.EBADF)

ok, err = C.get("/sys/fs/cgroup", "")
t.nil_err(ok, err, M.EINVAL)

ok, err = C.get()
t.nil_err(ok, err, M.EBADF)

local work = t.tmpdir("cgroup_get")
t.write_file(work .. "/attribute", "first line\nsecond line\n")
local value = C.get(work, "attribute")
t.eq(value, "first line", "get returns the first line")

t.write_file(work .. "/single", "single line")
t.eq(C.get(work, "single"), "single line")

ok, err = C.get(work, "missing")
t.nil_err(ok, err, M.ENOENT)

-- On cgroup v2 systems the controller list is readable without privileges.
local controllers, cg_err = C.get("/sys/fs/cgroup", "cgroup.controllers")
if controllers then
	t.type_is(controllers, "string")
else
	t.ok(cg_err == M.ENOENT or cg_err == M.EACCES,
		"cgroup v2 is unavailable: " .. tostring(cg_err))
end

t.finish("cgroup_get")
