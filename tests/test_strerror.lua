local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local enoent = M.strerror(M.ENOENT)
t.type_is(enoent, "string")
t.ok(#enoent > 0)
t.eq(enoent, M.strerror(M.ENOENT), "the message is stable")

local unknown = M.strerror(99999)
t.type_is(unknown, "string")
t.ok(#unknown > 0)

local noarg = M.strerror()
t.type_is(noarg, "string")

local noninteger = M.strerror("not-a-number")
t.type_is(noninteger, "string")

t.neq(M.strerror(M.ENOENT), M.strerror(M.EACCES),
	"different errors have different messages")

t.finish("strerror")
