local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local r, w = M.pipe()

local flags = M.fcntl(r, M.F_GETFD)
t.type_is(flags, "number")
t.eq(flags, 0)

t.eq(M.fcntl(r, M.F_SETFD, M.FD_CLOEXEC), 0)
t.eq(M.fcntl(r, M.F_GETFD), 1, "FD_CLOEXEC is now set")

t.type_is(M.fcntl(r, M.F_GETFL), "number")

local ok, err = M.fcntl(10000, M.F_GETFD)
t.false_err(ok, err, M.EBADF, "bad descriptor returns false, not nil")

ok, err = M.fcntl(r, -1)
t.false_err(ok, err, M.EINVAL)

ok, err = M.fcntl()
t.nil_err(ok, err, M.EINVAL)

ok, err = M.fcntl(r)
t.nil_err(ok, err, M.EINVAL)

M.close(r, w)
t.finish("fcntl")
