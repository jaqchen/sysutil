local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local srv = M.socket(M.AF_INET, M.SOCK_STREAM, M.IPPROTO_TCP)
t.eq(M.bind(srv, M.AF_INET, "127.0.0.1", 0), 0)
local _, port = M.getsockname(srv)
t.eq(M.listen(srv, 3), 0)

local cli = M.socket(M.AF_INET, M.SOCK_STREAM, M.IPPROTO_TCP)
t.eq(M.connect(cli, M.AF_INET, "127.0.0.1", port, 1000), 0)
M.close(cli)

local nb = M.socket(M.AF_INET, M.SOCK_STREAM, M.IPPROTO_TCP)
t.eq(M.nonblock(nb, true), 0)
t.eq(M.connect(nb, M.AF_INET, "127.0.0.1", port, 1000), 0,
	"nonblocking connect waits for completion")
M.close(nb)

local work = t.tmpdir("connect")
local path = work .. "/unix"
local us = M.socket(M.AF_UNIX, M.SOCK_STREAM, 0)
t.eq(M.bind(us, M.AF_UNIX, path, 0), 0)
t.eq(M.listen(us, 1), 0)
local uc = M.socket(M.AF_UNIX, M.SOCK_STREAM, 0)
t.eq(M.connect(uc, M.AF_UNIX, path, 0, 1000), 0, "AF_UNIX connect")
M.close(us, uc)

local probe = M.socket(M.AF_INET, M.SOCK_STREAM, M.IPPROTO_TCP)
t.eq(M.bind(probe, M.AF_INET, "127.0.0.1", 0), 0)
local _, refused_port = M.getsockname(probe)
M.close(probe)
local refused = M.socket(M.AF_INET, M.SOCK_STREAM, M.IPPROTO_TCP)
local ok, err = M.connect(refused, M.AF_INET, "127.0.0.1", refused_port, 1000)
t.nil_err(ok, err, M.ECONNREFUSED)
M.close(refused)

ok, err = M.connect(refused, M.AF_INET, "127.0.0.1")
t.nil_err(ok, err, M.ERANGE)

ok, err = M.connect(M.socket(M.AF_INET, M.SOCK_STREAM, M.IPPROTO_TCP),
	M.AF_INET, "127.0.0.1", 0)
t.nil_err(ok, err, M.ERANGE)

local badfd = 10000
ok, err = M.connect(badfd, 0xFFFF, "127.0.0.1", 1)
t.nil_err(ok, err, M.EAFNOSUPPORT)

M.close(srv)
t.finish("connect")
