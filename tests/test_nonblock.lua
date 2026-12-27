local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local r, w = M.pipe()

t.eq(M.nonblock(r, true), 0)
local data, err = M.read(r, 16)
t.nil_err(data, err, M.EAGAIN, "nonblocking read on an empty pipe")

t.eq(M.nonblock(r), 0, "boolean defaults to false")
t.eq(M.write(w, "abc"), 3)
t.eq(M.read(r, 3), "abc", "blocking mode restored")

local ok, berr = M.nonblock(10000, true)
t.nil_err(ok, berr, M.EBADF)

ok, berr = M.nonblock()
t.nil_err(ok, berr, M.EBADF)

M.close(r, w)
t.finish("nonblock")
