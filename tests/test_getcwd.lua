local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local original = M.getcwd()
t.type_is(original, "string")
t.ok(#original > 0)
t.eq(M.getcwd(), original, "the working directory is stable")

local work = t.tmpdir("getcwd")
t.eq(M.chdir(work), 0)
t.eq(M.getcwd(), M.realpath(work), "getcwd reflects chdir")
t.eq(M.chdir(original), 0)
t.eq(M.getcwd(), original)

t.finish("getcwd")
