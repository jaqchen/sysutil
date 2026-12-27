local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local data = M.getrandom(64)
t.type_is(data, "string")
t.eq(#data, 64)
t.neq(data, string.rep("\0", 64), "random data should not be all zeroes")

local number = M.getrandom(4, true)
t.type_is(number, "number")
t.ok(number >= 0 and number <= 0xffffffff, "4-byte integer range")

number = M.getrandom(7, true)
t.type_is(number, "number")

local mapped = M.getrandom(50, "ab")
t.eq(#mapped, 50)
t.ok(mapped:match("^[ab]+$") ~= nil, "alphabet mapping")

local nonblock = M.getrandom(16, nil, M.GRND_NONBLOCK)
t.eq(#nonblock, 16, "GRND_NONBLOCK")

local ok, err = M.getrandom(8, true)
t.nil_err(ok, err, M.EFAULT, "integer mode accepts at most 7 bytes")

ok, err = M.getrandom(0)
t.nil_err(ok, err, M.EINVAL)

ok, err = M.getrandom(-1)
t.nil_err(ok, err, M.EINVAL)

ok, err = M.getrandom()
t.nil_err(ok, err, M.EINVAL)

t.finish("getrandom")
