local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

t.eq(M.dirname("/usr/local/bin/lua"), "/usr/local/bin")
t.eq(M.dirname("foo.txt"), ".")
t.eq(M.dirname("/"), "/")
t.eq(M.dirname("/a"), "/")
t.eq(M.dirname("a/b/"), "a")

local ok, err = M.dirname("")
t.nil_err(ok, err, M.EFAULT)

ok, err = M.dirname()
t.nil_err(ok, err, M.EFAULT)

t.finish("dirname")
