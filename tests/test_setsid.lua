local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local pid = M.fork()
if pid == 0 then
	local sid = M.setsid()
	if sid ~= M.getpid() then
		M.exit(1, true)
	end
	if M.getsid() ~= sid then
		M.exit(2, true)
	end
	local ok, err = M.setsid()
	if ok ~= nil or err ~= M.EPERM then
		M.exit(3, true)
	end
	M.exit(0, true)
end

local alive, status, waited = M.waitpid(pid)
t.eq(alive, false)
t.eq(waited, pid)
local ok, code = M.exitval(status)
t.eq(ok, true)
t.eq(code, 0, "setsid creates a new session; a second call fails with EPERM")

t.finish("setsid")
