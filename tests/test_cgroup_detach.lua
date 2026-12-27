local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"
local C = require "sysutil.cgroup"

local ok, err = C.detach("", 1, "0::/")
t.nil_err(ok, err, M.EBADF)

ok, err = C.detach("/sys/fs/cgroup", 0, "0::/")
t.nil_err(ok, err, M.EINVAL)

ok, err = C.detach("/sys/fs/cgroup", 1, "")
t.nil_err(ok, err, M.EINVAL)

ok, err = C.detach("/sys/fs/cgroup", 1, "no hierarchy line")
t.nil_err(ok, err, M.EINVAL)

ok, err = C.detach("/sys/fs/cgroup", 1, "0::relative")
t.nil_err(ok, err, M.EINVAL)

-- Re-adding the process to its current cgroup is a harmless full-path test.
local raw = M.read("/proc/self/cgroup")
t.type_is(raw, "string")
local written, detach_err = C.detach("/sys/fs/cgroup", M.getpid(), raw)
if written then
	t.type_is(written, "number")
else
	t.ok(detach_err == M.EACCES or detach_err == M.EPERM or
		detach_err == M.EROFS or detach_err == M.EBUSY,
		"the current cgroup is not writable: " .. tostring(detach_err))
end

t.finish("cgroup_detach")
