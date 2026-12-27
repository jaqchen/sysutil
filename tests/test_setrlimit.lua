local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

-- Lower the soft NOFILE limit in a child so a failure cannot affect the
-- running test process.
local pid = M.fork()
if pid == 0 then
	local current, maximum = M.getrlimit(M.RLIMIT_NOFILE)
	local target = math.min(current, 256)
	local ret = M.setrlimit(M.RLIMIT_NOFILE, target)
	if ret ~= 0 then
		M.exit(1, true)
	end
	local newcur, newmax = M.getrlimit(M.RLIMIT_NOFILE)
	if newcur ~= target then
		M.exit(2, true)
	end
	if newmax ~= maximum then
		M.exit(3, true)
	end
	M.exit(0, true)
end

local alive, status, waited = M.waitpid(pid)
t.eq(alive, false)
t.eq(waited, pid)
local ok, code = M.exitval(status)
t.eq(ok, true)
t.eq(code, 0, "setrlimit lowers the soft limit and preserves the hard limit")

local current, maximum = M.getrlimit(M.RLIMIT_NOFILE)
t.eq(M.setrlimit(M.RLIMIT_NOFILE, current, maximum), 0,
	"setting the current values succeeds")

local bad, err = M.setrlimit(-1, 1)
t.nil_err(bad, err, M.EINVAL)

bad, err = M.setrlimit(M.RLIMIT_NOFILE)
t.nil_err(bad, err, M.EINVAL)

bad, err = M.setrlimit()
t.nil_err(bad, err, M.EINVAL)

t.finish("setrlimit")
