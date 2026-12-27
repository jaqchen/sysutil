local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local old = M.umask()
t.type_is(old, "number")

local previous = M.umask(tonumber("022", 8))
t.eq(previous, old, "returns the previous mask")
t.eq(M.umask(), tonumber("022", 8), "query does not change the mask")
t.eq(M.umask(old), tonumber("022", 8), "restore returns current mask")
t.eq(M.umask(), old)

local work = t.tmpdir("umask")
local file = work .. "/file"
M.umask(tonumber("077", 8))
local fd = M.open(file, M.O_WRONLY + M.O_CREAT + M.O_EXCL,
	tonumber("0666", 8))
t.type_is(fd, "number")
M.close(fd)

-- The process umask filters the requested creation mode.
local st = M.stat(file)
M.umask(old)
t.eq(st.st_mode % 512, tonumber("0600", 8))
t.eq(M.umask(), old)

t.finish("umask")
