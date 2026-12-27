local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local parent = M.getpid()
local pid = M.fork()
if pid == 0 then
	local ok = M.getpid() ~= parent and M.getppid() == parent
	M.exit(ok and 0 or 1, true)
end
t.type_is(pid, "number")
t.ok(pid > 0)

local alive, status, waited = M.waitpid(pid)
t.eq(alive, false)
t.eq(waited, pid)
local ok, code = M.exitval(status)
t.eq(ok, true)
t.eq(code, 0, "child observes its own pid and parent pid")

t.finish("fork")
