local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local work = t.tmpdir("readlink")
local target = "target-file"
local link = work .. "/link"
t.eq(M.symlink(target, link), 0)

t.eq(M.readlink(link), target, "relative symlink target")

local ok, err = M.readlink(work .. "/missing")
t.nil_err(ok, err, M.ENOENT)

ok, err = M.readlink(work)
t.nil_err(ok, err, M.EINVAL, "directories are not symlinks")

ok, err = M.readlink("")
t.nil_err(ok, err, M.EFAULT)

ok, err = M.readlink()
t.nil_err(ok, err, M.EFAULT)

t.finish("readlink")
