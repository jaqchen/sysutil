local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local r, w = M.pipe()

local ok, err = M.ioctl(r, 0)
t.nil_err(ok, err, M.ENOTTY, "request 0 is not supported by a pipe")

ok, err = M.ioctl(r, 0, "xxxx")
t.nil_err(ok, err, M.ENOTTY, "the string buffer form also reports ENOTTY")

ok, err = M.ioctl(10000, 0x5401)
t.nil_err(ok, err, M.EBADF)

ok, err = M.ioctl(r)
t.nil_err(ok, err, M.EINVAL)

ok, err = M.ioctl()
t.nil_err(ok, err, M.EBADF)

M.close(r, w)
t.finish("ioctl")
