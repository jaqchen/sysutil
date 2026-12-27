local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

t.eq(M.killpg(0, 0), 0, "signal 0 to the caller's process group")
t.eq(M.killpg(0), 0, "signal defaults to 0")

local ok, err = M.killpg(999999, 0)
t.nil_err(ok, err, M.ESRCH)

ok, err = M.killpg()
t.nil_err(ok, err, M.EINVAL)

t.finish("killpg")
