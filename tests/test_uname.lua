local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local uts = M.uname()
t.type_is(uts, "table")
t.eq(uts.sysname, "Linux")
for _, field in ipairs({ "nodename", "release", "version", "machine" }) do
	t.type_is(uts[field], "string", field)
	t.ok(#uts[field] > 0, field .. " should not be empty")
end

t.finish("uname")
