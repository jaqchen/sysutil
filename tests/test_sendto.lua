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

t.eq(M.sendto(a, "hello", 0, addr_b, port_b), 5, "datagram to address/port")
local data, source_addr, source_port = M.recvfrom(b, 100, 0)
t.eq(data, "hello")
t.eq(source_addr, addr_a)
t.eq(source_port, port_a)

t.eq(M.connect(a, M.AF_INET, addr_b, port_b, 1000), 0)
t.eq(M.sendto(a, "again", 0), 5, "send on a connected socket")
data = M.recvfrom(b, 100, 0)
t.eq(data, "again")
M.close(a, b)

-- AF_UNIX datagram sockets use a path in place of address/port.
local work = t.tmpdir("sendto")
local path_a = work .. "/a.sock"
local path_b = work .. "/b.sock"
local ua = M.socket(M.AF_UNIX, M.SOCK_DGRAM, 0)
local ub = M.socket(M.AF_UNIX, M.SOCK_DGRAM, 0)
t.eq(M.bind(ua, M.AF_UNIX, path_a, 0), 0)
t.eq(M.bind(ub, M.AF_UNIX, path_b, 0), 0)
t.eq(M.sendto(ua, "unixdata", 0, path_b), 8)
data, source_addr = M.recvfrom(ub, 100, 0)
t.eq(data, "unixdata")
t.eq(source_addr, path_a, "the bound AF_UNIX peer path is returned")
M.close(ua, ub)

local ok, err = M.sendto(10000, "x", 0)
t.nil_err(ok, err, M.EBADF)

ok, err = M.sendto(b, "", 0)
t.nil_err(ok, err, M.EINVAL)

ok, err = M.sendto(b, "x")
t.nil_err(ok, err, M.EINVAL)

ok, err = M.sendto()
t.nil_err(ok, err, M.EINVAL)

t.finish("sendto")
