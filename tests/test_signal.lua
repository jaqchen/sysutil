local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

t.eq(M.signal(M.SIGHUP, true), 0, "ignore")
t.eq(M.signal(M.SIGHUP, false), 0, "default")
t.eq(M.signal(M.SIGUSR1, "1"), 0, "explicit SIG_IGN pointer")
t.eq(M.signal(M.SIGUSR1, false), 0)

local ok, err = M.signal(M.SIGHUP)
t.nil_err(ok, err, M.EFAULT, "boolean or handler pointer is required")

ok, err = M.signal(0, true)
t.nil_err(ok, err, M.EINVAL)

ok, err = M.signal(M.SIGHUP, "not-a-pointer")
t.nil_err(ok, err, M.EFAULT)

-- Check that an ignored signal really is ignored.
local pid = M.fork()
if pid == 0 then
	M.signal(M.SIGUSR1, true)
	M.kill(M.getpid(), M.SIGUSR1)
	M.exit(0, true)
end
local alive, status, waited = M.waitpid(pid)
t.eq(alive, false)
t.eq(waited, pid)
local normal, code = M.exitval(status)
t.eq(normal, true)
t.eq(code, 0, "ignored SIGUSR1 did not terminate the child")

-- Check that the default action is restored by false.
pid = M.fork()
if pid == 0 then
	M.signal(M.SIGUSR1, false)
	M.kill(M.getpid(), M.SIGUSR1)
	M.exit(0, true)
end
alive, status, waited = M.waitpid(pid)
t.eq(alive, false)
t.eq(waited, pid)
normal, code = M.exitval(status)
t.eq(normal, false)
t.eq(code, M.SIGUSR1, "default SIGUSR1 terminates the child")

t.finish("signal")
