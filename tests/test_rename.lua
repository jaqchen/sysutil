local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local work = t.tmpdir("rename")
local old = work .. "/old"
local new = work .. "/new"
t.write_file(old, "payload")

t.eq(M.rename(old, new), 0)
t.eq(M.read(new), "payload")

local ok, err = M.access(old)
t.nil_err(ok, err, M.ENOENT, "the old name is gone")

ok, err = M.rename(old, old)
t.nil_err(ok, err, M.EINVAL, "renaming a path to itself")

ok, err = M.rename(work .. "/missing", work .. "/target")
t.nil_err(ok, err, M.ENOENT)

ok, err = M.rename("", new)
t.nil_err(ok, err, M.EFAULT)

ok, err = M.rename()
t.nil_err(ok, err, M.EFAULT)

t.finish("rename")
