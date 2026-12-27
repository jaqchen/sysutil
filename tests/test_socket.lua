local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local tcp = M.socket(M.AF_INET, M.SOCK_STREAM, M.IPPROTO_TCP)
t.type_is(tcp, "number")
t.ok(tcp > 0)
t.eq(M.fcntl(tcp, M.F_GETFD), 1, "socket sets FD_CLOEXEC")
M.close(tcp)

local udp = M.socket(M.AF_INET, M.SOCK_DGRAM, M.IPPROTO_UDP)
t.type_is(udp, "number")
t.ok(udp > 0)
M.close(udp)

local rawsock = M.socket(M.AF_NETLINK, M.SOCK_RAW, 2)
t.type_is(rawsock, "number")
M.close(rawsock)

local ok, err = M.socket(0xFFFF, M.SOCK_STREAM, M.IPPROTO_TCP)
t.nil_err(ok, err, M.EAFNOSUPPORT)

ok, err = M.socket(M.AF_INET, M.SOCK_STREAM)
t.nil_err(ok, err, M.ERANGE)

ok, err = M.socket()
t.nil_err(ok, err, M.ERANGE)

t.finish("socket")
