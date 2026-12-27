local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

t.eq(M.timedur(0), "0 day, 00:00:00")
t.eq(M.timedur(1), "0 day, 00:00:01")
t.eq(M.timedur(90061), "1 day, 01:01:01")
t.eq(M.timedur(86400), "1 day, 00:00:00")
t.eq(M.timedur(172800), "2 days, 00:00:00")
t.eq(M.timedur(1234, true), "0 day, 00:00:01.234")
t.eq(M.timedur(86400123, true), "1 day, 00:00:00.123")

local ok, err = M.timedur(-1)
t.nil_err(ok, err, M.ERANGE)

ok, err = M.timedur("not-a-number")
t.nil_err(ok, err, M.EINVAL)

ok, err = M.timedur()
t.nil_err(ok, err, M.EINVAL)

t.finish("timedur")
