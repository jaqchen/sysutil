local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

t.eq(M.delay(0), 0)

local ok, err = M.delay(-1)
t.nil_err(ok, err, M.EINVAL)

ok, err = M.delay("not-a-number")
t.nil_err(ok, err, M.EINVAL)

ok, err = M.delay()
t.nil_err(ok, err, M.EINVAL)

local start = M.upmsec()
t.eq(M.delay(1), 0)
local elapsed = M.upmsec() - start
t.ok(elapsed >= 900 and elapsed < 3000, "one-second delay")

t.finish("delay")
