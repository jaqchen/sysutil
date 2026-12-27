local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local function run_child(body)
	local pid = M.fork()
	if pid == 0 then
		body()
		M.exit(99, true)
	end
	local alive, status, waited = M.waitpid(pid)
	t.eq(alive, false)
	t.eq(waited, pid)
	local ok, code = M.exitval(status)
	t.eq(ok, true)
	return code
end

local code = run_child(function()
	M.execvp("/bin/sh", "-c", "exit 7")
end)
t.eq(code, 7, "vararg form")

code = run_child(function()
	M.execvp({ "/bin/sh", "-c", "exit 8" })
end)
t.eq(code, 8, "table form")

code = run_child(function()
	local ok, err = M.execvp("/sysutil-no-such-program")
	if ok == nil and err == M.ENOENT then
		M.exit(10, true)
	end
	M.exit(11, true)
end)
t.eq(code, 10, "failed exec returns nil and errno")

local ok, err = M.execvp()
t.nil_err(ok, err, M.EINVAL)

ok, err = M.execvp({})
t.nil_err(ok, err, M.EINVAL)

ok, err = M.execvp(42)
t.nil_err(ok, err, M.EINVAL)

t.finish("execvp")
