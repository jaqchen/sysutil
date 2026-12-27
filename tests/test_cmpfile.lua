local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local work = t.tmpdir("cmpfile")
local a = work .. "/a"
local b = work .. "/b"
local c = work .. "/c"

t.write_file(a, "same size content")
t.write_file(b, "same size content")
t.write_file(c, "different content")

t.eq(M.cmpfile(a, b), true, "identical files")
t.eq(M.cmpfile(a, a), true, "same path")
t.eq(M.cmpfile(a, c), false, "different content")

t.write_file(c, "short")
t.eq(M.cmpfile(a, c), false, "different size")

local ok, err = M.cmpfile(a, work .. "/missing")
t.nil_err(ok, err, M.ENOENT)

ok, err = M.cmpfile(a, work)
t.nil_err(ok, err, M.EEXIST, "directories are not regular files")

ok, err = M.cmpfile("", b)
t.nil_err(ok, err, M.EINVAL)

ok, err = M.cmpfile()
t.nil_err(ok, err, M.EINVAL)

t.finish("cmpfile")
