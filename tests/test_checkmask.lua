local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local bits, value = M.checkmask("255.255.255.0")
t.eq(bits, 24, "prefix length")
t.eq(value, 4294967040, "mask in host byte order")

bits, value = M.checkmask("255.255.255.255")
t.eq(bits, 32)
t.eq(value, 4294967295)

bits, value = M.checkmask("0.0.0.0")
t.eq(bits, 0)
t.eq(value, 0)

bits, value = M.checkmask("255.0.255.0")
t.eq(bits, false, "non-contiguous mask")
t.eq(value, 4278255360, "network-order mask value")

local ok, err = M.checkmask("255.255.255")
t.nil_err(ok, err, M.EINVAL, "incomplete mask")

ok, err = M.checkmask("")
t.nil_err(ok, err, M.EFAULT, "empty mask")

ok, err = M.checkmask()
t.nil_err(ok, err, M.EFAULT, "missing argument")

t.finish("checkmask")
