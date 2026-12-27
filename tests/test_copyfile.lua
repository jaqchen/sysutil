local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local work = t.tmpdir("copyfile")
local src = work .. "/src"
local dst = work .. "/dst"
local data = string.rep("0123456789abcdef", 70000) -- 1.12 MB

t.write_file(src, data)
t.eq(M.chmod(src, tonumber("0600", 8)), 0)
t.eq(M.copyfile(src, dst), true, "copying a large regular file")
t.eq(M.cmpfile(src, dst), true, "copied data matches")
t.eq(M.stat(dst).st_size, #data, "size preserved")
t.eq(M.stat(dst).st_mode % 512, tonumber("0600", 8), "mode preserved")

-- Copying over an existing destination replaces its contents.
t.write_file(dst, "old contents")
t.eq(M.copyfile(src, dst), true, "overwrite destination")
t.eq(M.cmpfile(src, dst), true)

local ok, err = M.copyfile(src, src)
t.nil_err(ok, err, M.EINVAL, "source and destination are the same inode")

ok, err = M.copyfile(src .. ".missing", dst)
t.nil_err(ok, err, M.ENOENT)

ok, err = M.copyfile(work, dst)
t.nil_err(ok, err, M.EEXIST, "source must be a regular file")

ok, err = M.copyfile("", dst)
t.nil_err(ok, err, M.EINVAL)

t.finish("copyfile")
