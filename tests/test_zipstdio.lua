local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local work = t.tmpdir("zipstdio")
local log = work .. "/log"
local logfd = M.open(log, M.O_WRONLY + M.O_CREAT + M.O_TRUNC,
	tonumber("0644", 8))
t.type_is(logfd, "number")

local pid = M.fork()
if pid == 0 then
	local ret = M.zipstdio("/dev/null")
	M.write(logfd, "ret=" .. tostring(ret) .. "\n")
	for fd = 0, 2 do
		local target = M.readlink("/proc/self/fd/" .. fd)
		M.write(logfd, fd .. "=" .. tostring(target) .. "\n")
	end
	M.exit(0, true)
end

M.close(logfd)
local alive, status, rpid = M.waitpid(pid)
t.eq(alive, false)
t.eq(rpid, pid)
local ok, code = M.exitval(status)
t.eq(ok, true)
t.eq(code, 0)

local content = t.read_file(log)
t.ok(content:find("ret=0\n", 1, true) ~= nil, "zipstdio returned 0")
t.ok(content:find("0=/dev/null\n", 1, true) ~= nil)
t.ok(content:find("1=/dev/null\n", 1, true) ~= nil)
t.ok(content:find("2=/dev/null\n", 1, true) ~= nil)

t.eq(M.zipstdio("/sysutil-no-such-device"), -1, "failure returns -1")

t.finish("zipstdio")
