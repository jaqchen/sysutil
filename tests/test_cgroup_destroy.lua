local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"
local C = require "sysutil.cgroup"

local ok, err = C.destroy("")
t.nil_err(ok, err, M.EBADF)

ok, err = C.destroy("/sys/fs/cgroup/sysutil-no-such-cgroup")
t.nil_err(ok, err, M.ENOENT)

local work = t.tmpdir("cgroup_destroy")
local victim = work .. "/victim"
t.eq(M.mkdir(victim), 0)
t.eq(C.destroy(victim), 0, "empty directory is removed")
local access, access_err = M.access(victim)
t.nil_err(access, access_err, M.ENOENT)

local nonempty = work .. "/nonempty"
t.eq(M.mkdir(nonempty), 0)
t.write_file(nonempty .. "/file", "data")
ok, err = C.destroy(nonempty)
t.nil_err(ok, err, M.ENOTEMPTY)

t.finish("cgroup_destroy")
