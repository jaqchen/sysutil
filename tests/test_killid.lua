local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local tid, handle = M.getid()
t.type_is(tid, "number")
t.eq(M.killid(handle, 0), 0, "signal 0 to the current thread")

local ok, err = M.killid()
t.nil_err(ok, err, M.EINVAL)

t.finish("killid")
