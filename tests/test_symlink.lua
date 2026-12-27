local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local work = t.tmpdir("symlink")
local file = work .. "/file"
local link = work .. "/link"
local hard = work .. "/hard"
t.write_file(file, "data")

t.eq(M.symlink(file, link), 0)
t.eq(M.readlink(link), file)
t.eq(M.stat(link).isreg, true)

t.eq(M.symlink(file, hard, true), 0, "hard link mode")
local a = M.stat(file)
local b = M.stat(hard)
t.eq(a.st_ino, b.st_ino, "hard links share an inode")
t.eq(b.st_nlink >= 2, true)

local ok, err = M.symlink(file, link)
t.nil_err(ok, err, M.EEXIST)

ok, err = M.symlink("", link)
t.nil_err(ok, err, M.EINVAL)

ok, err = M.symlink(file, "")
t.nil_err(ok, err, M.EINVAL)

ok, err = M.symlink()
t.nil_err(ok, err, M.EINVAL)

t.finish("symlink")
