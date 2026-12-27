local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

t.eq(M.basename("/usr/local/bin/lua"), "lua")
t.eq(M.basename("/usr/local/bin/"), "bin")
t.eq(M.basename("/"), "/")
t.eq(M.basename("relative/path.txt"), "path.txt")
t.eq(M.basename("name"), "name")
t.eq(M.basename("/a//b"), "b")

local ok, err = M.basename("")
t.nil_err(ok, err, M.EFAULT, "empty path")

ok, err = M.basename()
t.nil_err(ok, err, M.EFAULT, "missing argument")

t.finish("basename")
