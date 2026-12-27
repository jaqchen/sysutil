local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"
local C = require "sysutil.cgroup"

local ok, err = C.set("", "attr", "value")
t.nil_err(ok, err, M.EBADF)

ok, err = C.set("/tmp", "", "value")
t.nil_err(ok, err, M.ENOENT)

local work = t.tmpdir("cgroup_set")
t.write_file(work .. "/attribute", "")

local written = C.set(work, "attribute", "hello")
t.eq(written, 5, "set returns the number of bytes written")
t.eq(M.read(work .. "/attribute"), "hello")

ok, err = C.set(work, "attribute", "")
t.nil_err(ok, err, M.EINVAL)

ok, err = C.set(work, "missing", "value")
t.nil_err(ok, err, M.ENOENT)

t.finish("cgroup_set")
