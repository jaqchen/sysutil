local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local srv = M.socket(M.AF_INET, M.SOCK_STREAM, M.IPPROTO_TCP)
t.eq(M.bind(srv, M.AF_INET, "127.0.0.1", 0), 0)
local _, port = M.getsockname(srv)
t.eq(M.listen(srv, 1), 0)
local cli = M.socket(M.AF_INET, M.SOCK_STREAM, M.IPPROTO_TCP)
t.eq(M.connect(cli, M.AF_INET, "127.0.0.1", port, 1000), 0)
local _, client_port = M.getsockname(cli)

local address, peerport = M.getpeername(cli)
t.eq(address, "127.0.0.1")
t.eq(peerport, port)

local newfd = M.accept(srv)
address, peerport = M.getpeername(newfd)
t.eq(address, "127.0.0.1")
t.eq(peerport, client_port)

local lone = M.socket(M.AF_INET, M.SOCK_STREAM, M.IPPROTO_TCP)
local ok, err = M.getpeername(lone)
t.nil_err(ok, err, M.ENOTCONN)
M.close(lone)

ok, err = M.getpeername(10000)
t.nil_err(ok, err, M.EBADF)

ok, err = M.getpeername()
t.nil_err(ok, err, M.EINVAL)

local work = t.tmpdir("getpeername")
local server_path = work .. "/server.sock"
local client_path = work .. "/client.sock"
local us = M.socket(M.AF_UNIX, M.SOCK_STREAM, 0)
t.eq(M.bind(us, M.AF_UNIX, server_path, 0), 0)
t.eq(M.listen(us, 1), 0)
local uc = M.socket(M.AF_UNIX, M.SOCK_STREAM, 0)
t.eq(M.bind(uc, M.AF_UNIX, client_path, 0), 0)
t.eq(M.connect(uc, M.AF_UNIX, server_path, 0, 1000), 0)
address = M.getpeername(uc)
t.eq(address, server_path, "AF_UNIX getpeername returns the server path")
local unew = M.accept(us)
address = M.getpeername(unew)
t.eq(address, client_path)
M.close(us, uc, unew)

M.close(srv, cli, newfd)
t.finish("getpeername")
