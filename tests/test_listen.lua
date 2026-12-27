local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local srv = M.socket(M.AF_INET, M.SOCK_STREAM, M.IPPROTO_TCP)
t.eq(M.bind(srv, M.AF_INET, "127.0.0.1", 0), 0)
t.eq(M.listen(srv, 4), 0)

local ok, err = M.listen(10000)
t.nil_err(ok, err, M.EBADF)

ok, err = M.listen()
t.nil_err(ok, err, M.EINVAL)

M.close(srv)
t.finish("listen")
