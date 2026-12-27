local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local pid = M.getpid()
t.type_is(pid, "number")
t.ok(pid > 0)
t.eq(M.getpid(), pid, "the process id is stable")

t.finish("getpid")
