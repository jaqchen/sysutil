local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local function comm()
	local value = M.read("/proc/self/comm")
	if not value then
		return nil
	end
	return (value:gsub("%s+$", ""))
end

t.eq(M.setname("sysutil-test"), 0)
t.eq(comm(), "sysutil-test")

local fifteen = string.rep("a", 15)
t.eq(M.setname(fifteen, true), 0, "pthread_setname_np with 15 characters")
t.eq(comm(), fifteen)

local sixteen = string.rep("b", 16)
t.eq(M.setname(sixteen), 0, "prctl truncates to the kernel limit")
t.eq(comm(), string.rep("b", 15))

local ok, err = M.setname(sixteen, true)
t.nil_err(ok, err, M.ERANGE, "pthread_setname_np rejects 16 characters")

ok, err = M.setname("")
t.nil_err(ok, err, M.EFAULT)

ok, err = M.setname()
t.nil_err(ok, err, M.EFAULT)

t.eq(M.setname("lua"), 0, "restore the process name")
t.finish("setname")
