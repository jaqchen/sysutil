local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local root = M.realpath(dir .. "/..")
local work = t.tmpdir("readpass")

local function command_available(name)
	local p = io.popen("command -v " .. t.shellquote(name) .. " 2>/dev/null")
	if not p then
		return false
	end
	local line = p:read("*l")
	p:close()
	return line ~= nil and line ~= ""
end

-- Without a terminal, readpass must fail cleanly with ENOTTY.
local log = work .. "/notty"
local logfd = M.open(log, M.O_WRONLY + M.O_CREAT + M.O_TRUNC,
	tonumber("0644", 8))
local pid = M.fork()
if pid == 0 then
	local devnull = M.open("/dev/null", M.O_RDONLY)
	M.dup(devnull, 0)
	if devnull ~= 0 then
		M.close(devnull)
	end
	local pass, err = M.readpass()
	M.write(logfd, tostring(pass) .. "," .. tostring(err) .. "\n")
	M.exit(0, true)
end
M.close(logfd)
local alive, status, rpid = M.waitpid(pid)
t.eq(alive, false)
t.eq(rpid, pid)
t.eq(t.read_file(log), "nil," .. tostring(M.ENOTTY) .. "\n",
	"no terminal should return ENOTTY")

-- Exercise the real terminal path through util-linux `script` when present.
if command_available("script") then
	local child = work .. "/child.lua"
	local outfile = work .. "/pty-output"
	local lua = os.getenv("LUA") or arg[-1] or "lua"
	t.write_file(child, string.format([[
package.cpath = %q .. ";" .. package.cpath
local M = require "sysutil"
local pass, err = M.readpass(true)
io.stdout:write("RESULT=" .. tostring(pass) .. " ERR=" .. tostring(err) .. "\n")
io.stdout:flush()
]], root .. "/?.so"))
	local childcmd = t.shellquote(lua) .. " " .. t.shellquote(child)
	local cmd = string.format(
		"( sleep 0.5; printf 's3cr3t\\n' ) | script -qec %s /dev/null > %s 2>&1",
		t.shellquote(childcmd), t.shellquote(outfile))
	os.execute(cmd)
	local output = t.read_file(outfile) or ""
	t.ok(output:find("RESULT=s3cr3t ERR=nil", 1, true) ~= nil,
		"readpass through a pseudo-terminal")
	t.ok(output:find("******", 1, true) ~= nil,
		"verbose readpass masks characters")
end

t.finish("readpass")
