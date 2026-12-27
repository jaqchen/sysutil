local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local pid = M.fork()
if pid == 0 then
	M.exit(7, true)
end
local alive, status, waited = M.waitpid(pid)
t.eq(alive, false)
t.eq(waited, pid)
local ok, code = M.exitval(status)
t.eq(ok, true)
t.eq(code, 7, "normal exit status")

pid = M.fork()
if pid == 0 then
	M.mdelay(1000)
	M.exit(0, true)
end
t.eq(M.kill(pid, M.SIGKILL), 0)
alive, status, waited = M.waitpid(pid)
t.eq(alive, false)
t.eq(waited, pid)
ok, code = M.exitval(status)
t.eq(ok, false)
t.eq(code, M.SIGKILL, "terminating signal")

t.eq(M.exitval(256), true, "raw wait status for exit code 1")
t.eq(select(2, M.exitval(256)), 1)

local valid, err = M.exitval("not-a-status")
t.nil_err(valid, err, M.EINVAL)

valid, err = M.exitval()
t.nil_err(valid, err, M.EINVAL)

t.finish("exitval")
