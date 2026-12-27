local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local v4, v6 = M.checkip("127.0.0.1")
t.eq(v4, true, "IPv4 detected")
t.eq(v6, false, "IPv4 is not IPv6")

v4, v6 = M.checkip("::1")
t.eq(v4, false, "IPv6 is not IPv4")
t.eq(v6, true, "IPv6 detected")

v4, v6 = M.checkip("0.0.0.0")
t.eq(v4, true, "0.0.0.0 is a valid IPv4 literal")

v4, v6 = M.checkip("2001:db8::1")
t.eq(v6, true, "documentation IPv6 address")

v4, v6 = M.checkip("not-an-address")
t.eq(v4, false)
t.eq(v6, false)

v4, v6 = M.checkip("127.0.0.1:80")
t.eq(v4, false, "addresses must not include a port")

local ok, err = M.checkip("")
t.nil_err(ok, err, M.EINVAL, "empty string")

ok, err = M.checkip()
t.nil_err(ok, err, M.EINVAL, "missing argument")

t.finish("checkip")
