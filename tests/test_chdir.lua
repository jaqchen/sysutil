local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local oldcwd = M.getcwd()
t.type_is(oldcwd, "string")

local target = t.tmpdir("chdir")
t.eq(M.chdir(target), 0)
t.eq(M.getcwd(), M.realpath(target), "chdir changed the working directory")
t.eq(M.chdir(oldcwd), 0, "restore working directory")
t.eq(M.getcwd(), oldcwd)

local ok, err = M.chdir(target .. "/missing")
t.nil_err(ok, err, M.ENOENT)

ok, err = M.chdir("")
t.nil_err(ok, err, M.EINVAL)

ok, err = M.chdir()
t.nil_err(ok, err, M.EINVAL)

t.finish("chdir")
