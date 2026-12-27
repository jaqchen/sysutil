local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local sid = M.getsid()
t.type_is(sid, "number")
t.eq(sid, M.getsid(0), "pid 0 means the calling process")
t.eq(sid, M.getsid(M.getpid()))
t.eq(M.getsid(-1), M.getsid(0), "negative pid is treated as pid 0")

local ok, err = M.getsid(999999)
t.nil_err(ok, err, M.ESRCH)

t.finish("getsid")
