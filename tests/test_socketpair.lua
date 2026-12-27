local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local a, b = M.socketpair(M.AF_UNIX, M.SOCK_STREAM, 0)
t.type_is(a, "number")
t.type_is(b, "number")
t.neq(a, b)
t.eq(M.write(a, "pair"), 4)
t.eq(M.read(b, 4), "pair")
M.close(a, b)

a, b = M.socketpair(M.AF_UNIX, M.SOCK_STREAM + M.SOCK_CLOEXEC, 0)
t.eq(M.fcntl(a, M.F_GETFD), 1, "SOCK_CLOEXEC is honored")
t.eq(M.fcntl(b, M.F_GETFD), 1)
M.close(a, b)

local ok, err = M.socketpair(M.AF_INET, M.SOCK_STREAM, 0)
t.nil_err(ok, err, M.EOPNOTSUPP)

ok, err = M.socketpair()
t.nil_err(ok, err, M.EINVAL)

ok, err = M.socketpair(M.AF_UNIX, M.SOCK_STREAM)
t.nil_err(ok, err, M.EINVAL)

t.finish("socketpair")
