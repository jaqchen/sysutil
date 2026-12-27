local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local ppid = M.getppid()
t.type_is(ppid, "number")
t.ok(ppid > 0)
t.neq(ppid, M.getpid())

local status = M.read("/proc/self/status")
t.type_is(status, "string")
local expected = status:match("\nPPid:%s+(%d+)")
t.eq(tonumber(expected), ppid, "/proc/self/status agrees")

t.finish("getppid")
