local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local r, w = M.pipe()
t.type_is(r, "number")
t.type_is(w, "number")
t.neq(r, w)
t.eq(M.write(w, "hello"), 5)
t.eq(M.read(r, 5), "hello")
M.close(r, w)

r, w = M.pipe(M.O_CLOEXEC)
t.eq(M.fcntl(r, M.F_GETFD), 1)
t.eq(M.fcntl(w, M.F_GETFD), 1)
M.close(r, w)

local ok, err = M.pipe(-1)
t.nil_err(ok, err, M.EINVAL)

t.finish("pipe")
