local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local a = M.socket(M.AF_INET, M.SOCK_DGRAM, M.IPPROTO_UDP)
local b = M.socket(M.AF_INET, M.SOCK_DGRAM, M.IPPROTO_UDP)
t.eq(M.bind(a, M.AF_INET, "127.0.0.1", 0), 0)
t.eq(M.bind(b, M.AF_INET, "127.0.0.1", 0), 0)
local addr_a, port_a = M.getsockname(a)
local addr_b, port_b = M.getsockname(b)

t.eq(M.sendto(a, "payload", 0, addr_b, port_b), 7)
local data, source_addr, source_port = M.recvfrom(b, 100, 0)
t.eq(data, "payload")
t.eq(source_addr, addr_a)
t.eq(source_port, port_a)

data, source_addr, source_port = M.recvfrom(b, 100, M.MSG_DONTWAIT)
t.nil_err(data, source_addr, M.EAGAIN, "no queued datagram")
M.close(a, b)

local work = t.tmpdir("recvfrom")
local path_a = work .. "/a.sock"
local path_b = work .. "/b.sock"
local ua = M.socket(M.AF_UNIX, M.SOCK_DGRAM, 0)
local ub = M.socket(M.AF_UNIX, M.SOCK_DGRAM, 0)
t.eq(M.bind(ua, M.AF_UNIX, path_a, 0), 0)
t.eq(M.bind(ub, M.AF_UNIX, path_b, 0), 0)
t.eq(M.sendto(ua, "unix", 0, path_b), 4)
data, source_addr = M.recvfrom(ub, 100, 0)
t.eq(data, "unix")
t.eq(source_addr, path_a)
M.close(ua, ub)

local ok, err = M.recvfrom(10000, 10, 0)
t.nil_err(ok, err, M.EBADF)

ok, err = M.recvfrom(b, 10)
t.nil_err(ok, err, M.EINVAL)

ok, err = M.recvfrom()
t.nil_err(ok, err, M.EINVAL)

t.finish("recvfrom")
