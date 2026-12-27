local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local udp = M.socket(M.AF_INET, M.SOCK_DGRAM, M.IPPROTO_UDP)
t.eq(M.multicast(udp, "224.0.0.251", "lo"), 0,
	"join a multicast group on the loopback interface")

local ok, err = M.multicast(udp, "300.1.1.1", "lo")
t.nil_err(ok, err, M.EAFNOSUPPORT)

ok, err = M.multicast(udp, "224.0.0.251", "sysutil-no-such-interface")
t.nil_err(ok, err, M.ENODEV)

ok, err = M.multicast(10000, "224.0.0.251", "lo")
t.nil_err(ok, err, M.EBADF)

M.close(udp)
t.finish("multicast")
