local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"
local C = require "sysutil.cgroup"

local ok, err = C.attach("", 1)
t.nil_err(ok, err, M.EBADF)

ok, err = C.attach("/sys/fs/cgroup", 0)
t.nil_err(ok, err, M.EINVAL)

ok, err = C.attach()
t.nil_err(ok, err, M.EBADF)

-- A directory containing cgroup.procs exercises the full write path
-- without moving the test process into a real cgroup.
local work = t.tmpdir("cgroup_attach")
t.write_file(work .. "/cgroup.procs", "")
local pid = M.getpid()
local raw = C.attach(work, pid)
t.type_is(raw, "string", "attach returns the process's original cgroup")
t.eq(M.read(work .. "/cgroup.procs"), tostring(pid) .. "\n")

local missing, attach_err = C.attach(work, 999999)
t.nil_err(missing, attach_err, M.ENOENT)

t.finish("cgroup_attach")
