local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local r, w = M.pipe()
t.eq(M.cloexec(r, true), 0)
t.eq(M.fcntl(r, M.F_GETFD), 1)
t.eq(M.cloexec(r, true), 0, "setting an already set flag succeeds")
t.eq(M.cloexec(r), 0, "boolean defaults to false")
t.eq(M.fcntl(r, M.F_GETFD), 0)
t.eq(M.cloexec(r, false), 0)
t.eq(M.fcntl(r, M.F_GETFD), 0)

local ok, err = M.cloexec(10000, true)
t.nil_err(ok, err, M.EBADF)

ok, err = M.cloexec()
t.nil_err(ok, err, M.EBADF)

M.close(r, w)
t.finish("cloexec")
