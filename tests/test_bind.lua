local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local udp = M.socket(M.AF_INET, M.SOCK_DGRAM, M.IPPROTO_UDP)
t.eq(M.bind(udp, M.AF_INET, "127.0.0.1", 0), 0)
local address, port = M.getsockname(udp)
t.eq(address, "127.0.0.1")
t.type_is(port, "number")
t.ok(port > 0 and port < 65536, "ephemeral port was assigned")
M.close(udp)

local work = t.tmpdir("bind")
local path = work .. "/socket"
local unix = M.socket(M.AF_UNIX, M.SOCK_STREAM, 0)
t.eq(M.bind(unix, M.AF_UNIX, path, 0), 0)
t.eq(M.stat(path).issock, true, "AF_UNIX bind creates a socket node")
M.close(unix)

local ok, err = M.bind(10000, M.AF_INET, "127.0.0.1", 0)
t.nil_err(ok, err, M.EBADF)

ok, err = M.bind(unix, 0xFFFF, "127.0.0.1", 0)
t.nil_err(ok, err, M.EAFNOSUPPORT)

ok, err = M.bind(udp, M.AF_INET, "", 0)
t.nil_err(ok, err, M.EINVAL)

ok, err = M.bind(udp, M.AF_INET, "127.0.0.1", 70000)
t.nil_err(ok, err, M.ERANGE)

ok, err = M.bind(udp, M.AF_INET, "127.0.0.1")
t.nil_err(ok, err, M.ERANGE)

t.finish("bind")
