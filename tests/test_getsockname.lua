local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local srv = M.socket(M.AF_INET, M.SOCK_STREAM, M.IPPROTO_TCP)
t.eq(M.bind(srv, M.AF_INET, "127.0.0.1", 0), 0)
local address, port = M.getsockname(srv)
t.eq(address, "127.0.0.1")
t.type_is(port, "number")
t.ok(port > 0)
t.eq(M.listen(srv, 1), 0)

local cli = M.socket(M.AF_INET, M.SOCK_STREAM, M.IPPROTO_TCP)
t.eq(M.connect(cli, M.AF_INET, "127.0.0.1", port, 1000), 0)
local local_address, local_port = M.getsockname(cli)
t.eq(local_address, "127.0.0.1")
t.type_is(local_port, "number")
t.ok(local_port > 0)

local ok, err = M.getsockname(10000)
t.nil_err(ok, err, M.EBADF)

ok, err = M.getsockname()
t.nil_err(ok, err, M.EINVAL)

local work = t.tmpdir("getsockname")
local path = work .. "/client.sock"
local uc = M.socket(M.AF_UNIX, M.SOCK_STREAM, 0)
t.eq(M.bind(uc, M.AF_UNIX, path, 0), 0)
local unix_addr = M.getsockname(uc)
t.eq(unix_addr, path, "AF_UNIX getsockname returns the bound path")
M.close(uc)

M.close(srv, cli)
t.finish("getsockname")
