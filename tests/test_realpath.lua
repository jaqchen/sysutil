local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local work = t.tmpdir("realpath")
local file = work .. "/file"
local link = work .. "/link"
t.write_file(file, "data")
t.eq(M.symlink(file, link), 0)

t.eq(M.realpath(file), work .. "/file")
t.eq(M.realpath(link), work .. "/file", "symlinks are resolved")
t.eq(M.realpath("/"), "/")

local ok, err = M.realpath(work .. "/missing")
t.nil_err(ok, err, M.ENOENT)

ok, err = M.realpath("")
t.nil_err(ok, err, M.EINVAL)

ok, err = M.realpath()
t.nil_err(ok, err, M.EINVAL)

t.finish("realpath")
