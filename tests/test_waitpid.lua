local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local pid = M.fork()
if pid == 0 then
	M.mdelay(150)
	M.exit(5, true)
end

local alive, first = M.waitpid(pid, true)
t.eq(alive, true, "nohang reports a running child")
t.eq(first, pid, "the running child's pid is returned")

local still_alive, status, waited = M.waitpid(pid)
t.eq(still_alive, false)
t.eq(waited, pid)
local ok, code = M.exitval(status)
t.eq(ok, true)
t.eq(code, 5)

local missing, err = M.waitpid(999999, true)
t.nil_err(missing, err, M.ECHILD)

local bad, berr = M.waitpid("bad")
t.nil_err(bad, berr, M.EINVAL)

t.finish("waitpid")
