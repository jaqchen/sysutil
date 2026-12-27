local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local srv = M.socket(M.AF_INET, M.SOCK_STREAM, M.IPPROTO_TCP)
t.eq(M.bind(srv, M.AF_INET, "127.0.0.1", 0), 0)
local _, port = M.getsockname(srv)
t.eq(M.listen(srv, 2), 0)

t.eq(M.tcpcheck("127.0.0.1", port, 1000), 0, "literal IPv4 address")
t.eq(M.tcpcheck("localhost", port, 1000), 0, "hostname lookup")

local probe = M.socket(M.AF_INET, M.SOCK_STREAM, M.IPPROTO_TCP)
t.eq(M.bind(probe, M.AF_INET, "127.0.0.1", 0), 0)
local _, closed_port = M.getsockname(probe)
M.close(probe)
t.eq(M.tcpcheck("127.0.0.1", closed_port, 1000), M.ECONNREFUSED,
	"a refused connection returns errno")

local ok, err = M.tcpcheck("", 80)
t.nil_err(ok, err, M.EFAULT)

ok, err = M.tcpcheck("127.0.0.1", 0)
t.nil_err(ok, err, M.EINVAL)

ok, err = M.tcpcheck()
t.nil_err(ok, err, M.EFAULT)

M.close(srv)
t.finish("tcpcheck")
