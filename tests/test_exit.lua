local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local pid = M.fork()
if pid == 0 then
	M.exit(42)
	M.exit(99, true)
end
local alive, status, waited = M.waitpid(pid)
t.eq(alive, false)
t.eq(waited, pid)
local ok, code = M.exitval(status)
t.eq(ok, true)
t.eq(code, 42, "exit(code)")

pid = M.fork()
if pid == 0 then
	M.exit(43, true)
	M.exit(99, true)
end
alive, status, waited = M.waitpid(pid)
t.eq(alive, false)
t.eq(waited, pid)
ok, code = M.exitval(status)
t.eq(ok, true)
t.eq(code, 43, "exit(code, true)")

t.finish("exit")
