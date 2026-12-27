local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local work = t.tmpdir("inotify")
local file1 = work .. "/file1"
local file2 = work .. "/file2"
t.write_file(file1, "a")
t.write_file(file2, "b")

local result, err = M.inotify(M.IN_MODIFY, 20, file1)
t.nil_err(result, err, M.ETIMEDOUT, "no event within the timeout")

local function spawn_writer(action)
	local pid = M.fork()
	if pid == 0 then
		M.mdelay(200)
		action()
		M.exit(0, true)
	end
	return pid
end

local pid = spawn_writer(function()
	M.write(file1, "x", M.O_WRONLY + M.O_APPEND)
end)
result = M.inotify(M.IN_MODIFY, 2000, file1)
t.type_is(result, "table")
t.eq(result[file1], M.IN_MODIFY, "watch on a file reports the full path")
M.waitpid(pid)

pid = spawn_writer(function()
	M.write(file2, "y", M.O_WRONLY + M.O_APPEND)
end)
result = M.inotify(M.IN_MODIFY, 2000, file1, file2)
t.type_is(result, "table")
t.eq(result[file2], M.IN_MODIFY, "multiple watches are supported")
M.waitpid(pid)

local newfile = work .. "/created"
pid = spawn_writer(function()
	M.write(newfile, "z")
end)
result = M.inotify(M.IN_CREATE, 2000, work)
t.type_is(result, "table")
t.eq(result["created"], M.IN_CREATE,
	"watch on a directory reports the basename")
M.waitpid(pid)

local missing, missing_err = M.inotify(M.IN_MODIFY, 100,
	work .. "/missing")
t.nil_err(missing, missing_err, M.ENOENT)

local noargs, noargs_err = M.inotify()
t.nil_err(noargs, noargs_err, M.EINVAL)

t.finish("inotify")
