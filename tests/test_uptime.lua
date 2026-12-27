local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local uptime, millis = M.uptime()
t.type_is(uptime, "number")
t.type_is(millis, "number")
t.ok(uptime > 0)
t.ok(millis >= 0 and millis < 1000, "millisecond component")

local nsec_uptime, nsec = M.uptime(nil, true)
t.type_is(nsec_uptime, "number")
t.type_is(nsec, "number")
t.ok(nsec >= 0 and nsec < 1000000000, "nanosecond component")

local epoch, epoch_ms = M.uptime(1970)
t.ok(epoch > 1000000000, "Unix timestamp")
t.ok(epoch_ms >= 0 and epoch_ms < 1000)

local epoch2, epoch_nsec = M.uptime(1970, true)
t.ok(epoch2 > 1000000000)
t.ok(epoch_nsec >= 0 and epoch_nsec < 1000000000)
t.ok(uptime < epoch, "monotonic uptime is smaller than Unix time")

t.finish("uptime")
