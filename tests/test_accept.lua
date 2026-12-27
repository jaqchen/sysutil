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

local cli = M.socket(M.AF_INET, M.SOCK_STREAM, M.IPPROTO_TCP)
t.eq(M.connect(cli, M.AF_INET, "127.0.0.1", port, 1000), 0)
local _, client_port = M.getsockname(cli)

local newfd, address, peerport = M.accept(srv)
t.type_is(newfd, "number")
t.eq(address, "127.0.0.1")
t.eq(peerport, client_port)
t.eq(M.fcntl(newfd, M.F_GETFD), 1, "accept defaults to SOCK_CLOEXEC")
M.close(newfd, cli)

-- Explicit flags replace the SOCK_CLOEXEC default.
cli = M.socket(M.AF_INET, M.SOCK_STREAM, M.IPPROTO_TCP)
t.eq(M.connect(cli, M.AF_INET, "127.0.0.1", port, 1000), 0)
newfd = M.accept(srv, 0)
t.type_is(newfd, "number")
t.eq(M.fcntl(newfd, M.F_GETFD), 0, "accept(fd, 0) leaves FD_CLOEXEC clear")
M.close(newfd, cli)

local ok, err = M.accept(10000)
t.nil_err(ok, err, M.EBADF)

ok, err = M.accept()
t.nil_err(ok, err, M.EINVAL)

-- AF_UNIX peers report their bound path.
local work = t.tmpdir("accept")
local server_path = work .. "/server.sock"
local client_path = work .. "/client.sock"
local us = M.socket(M.AF_UNIX, M.SOCK_STREAM, 0)
t.eq(M.bind(us, M.AF_UNIX, server_path, 0), 0)
t.eq(M.listen(us, 1), 0)
local uc = M.socket(M.AF_UNIX, M.SOCK_STREAM, 0)
t.eq(M.bind(uc, M.AF_UNIX, client_path, 0), 0)
t.eq(M.connect(uc, M.AF_UNIX, server_path, 0, 1000), 0)
local unew, peer_path = M.accept(us)
t.type_is(unew, "number")
t.eq(peer_path, client_path, "AF_UNIX accept returns the peer path")
M.close(us, uc, unew)

M.close(srv)
t.finish("accept")
