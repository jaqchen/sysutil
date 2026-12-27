local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"
local C = require "sysutil.cgroup"

local ok, err = C.create("")
t.nil_err(ok, err, M.EINVAL)

ok, err = C.create(string.rep("a", 600))
t.nil_err(ok, err, M.ENAMETOOLONG)

local name = "sysutil-test-" .. M.getpid()
local path, create_err = C.create(name)
if path then
	t.type_is(path, "string")
	t.eq(M.stat(path).isdir, true, "cgroup directory was created")
	t.eq(C.destroy(path), 0, "created cgroup can be destroyed")
else
	t.ok(create_err == M.EACCES or create_err == M.EPERM or
		create_err == M.EROFS or create_err == M.ENOENT,
		"cgroup creation is unavailable in this environment: " ..
		tostring(create_err))
end

t.finish("cgroup_create")
