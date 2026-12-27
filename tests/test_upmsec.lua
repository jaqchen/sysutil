local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local first = M.upmsec()
t.type_is(first, "number")
t.ok(first > 0, "uptime in milliseconds should be positive")

M.mdelay(20)
local second = M.upmsec()
t.type_is(second, "number")
t.ok(second >= first + 10, "clock advances monotonically")

t.finish("upmsec")
