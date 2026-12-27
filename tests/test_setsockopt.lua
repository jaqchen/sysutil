local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local udp = M.socket(M.AF_INET, M.SOCK_DGRAM, M.IPPROTO_UDP)
local ret, value = M.setsockopt(udp, M.SOL_SOCKET, M.SO_REUSEADDR, 1)
t.eq(ret, 0)
t.eq(value, 1)

ret, value = M.getsockopt(udp, M.SOL_SOCKET, M.SO_REUSEADDR)
t.eq(ret, 0)
t.eq(value, 1)

local ok, err = M.setsockopt(udp, M.SOL_SOCKET, 99999, 1)
t.nil_err(ok, err, M.ENOPROTOOPT)

ok, err = M.setsockopt(10000, M.SOL_SOCKET, M.SO_REUSEADDR, 1)
t.nil_err(ok, err, M.EBADF)

ok, err = M.setsockopt(udp, M.SOL_SOCKET, M.SO_REUSEADDR)
t.nil_err(ok, err, M.ERANGE)

M.close(udp)
t.finish("setsockopt")
