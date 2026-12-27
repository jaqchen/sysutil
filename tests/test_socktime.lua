local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local udp = M.socket(M.AF_INET, M.SOCK_DGRAM, M.IPPROTO_UDP)
t.eq(M.socktime(udp, true, 1), 0, "receive timeout")
t.eq(M.socktime(udp, false, 1), 0, "send timeout")
t.eq(M.socktime(udp, true, 0), 0, "zero seconds is accepted")

local ok, err = M.socktime(udp, true, -1)
t.nil_err(ok, err, M.EINVAL)

ok, err = M.socktime(10000, true, 1)
t.nil_err(ok, err, M.EBADF)

ok, err = M.socktime(udp, true)
t.nil_err(ok, err, M.ERANGE)

M.close(udp)
t.finish("socktime")
