local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local current, maximum = M.getrlimit(M.RLIMIT_NOFILE)
t.type_is(current, "number")
t.type_is(maximum, "number")
t.ok(current > 0)
t.ok(maximum >= current)

local ok, err = M.getrlimit(-1)
t.nil_err(ok, err, M.EINVAL)

ok, err = M.getrlimit()
t.nil_err(ok, err, M.EINVAL)

t.finish("getrlimit")
