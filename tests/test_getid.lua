local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local tid, handle = M.getid()
t.type_is(tid, "number")
t.type_is(handle, "number")
t.ok(tid > 0)
t.ok(handle > 0)
t.eq(tid, M.getpid(), "main thread tid equals the process id")

t.finish("getid")
