local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

t.eq(M.mdelay(0), 0)

local ok, err = M.mdelay(-1)
t.nil_err(ok, err, M.EINVAL)

ok, err = M.mdelay("not-a-number")
t.nil_err(ok, err, M.EINVAL)

ok, err = M.mdelay()
t.nil_err(ok, err, M.EINVAL)

local start = M.upmsec()
t.eq(M.mdelay(80), 0)
local elapsed = M.upmsec() - start
t.ok(elapsed >= 70 and elapsed < 2000, "80 ms delay")

t.finish("mdelay")
