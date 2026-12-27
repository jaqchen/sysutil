local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local udp = M.socket(M.AF_INET, M.SOCK_DGRAM, M.IPPROTO_UDP)

local ok, err = M.bindto(udp, "lo")
t.ok(ok == 0 or err == M.EPERM,
	"binding to a device succeeds or requires CAP_NET_RAW")

if ok == 0 then
	local ret, rerr = M.bindto(udp)
	t.ok(ret == 0 or rerr == M.EPERM,
		"missing device name unbinds when permitted")
end

ok, err = M.bindto(udp, "sysutil-no-such-interface")
t.nil_err(ok, err, M.ENODEV)

ok, err = M.bindto(10000, "lo")
t.nil_err(ok, err, M.EBADF)

M.close(udp)
t.finish("bindto")
