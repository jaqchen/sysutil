local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

t.eq(M.base64("hello world"), "aGVsbG8gd29ybGQ=", "known base64 encoding")
t.eq(M.base64("aGVsbG8gd29ybGQ=", true), "hello world", "base64 decoding")
t.eq(M.base64(""), nil, "empty input is rejected")
t.eq(M.base64("\0\1\2"), "AAEC", "binary input")
t.eq(M.base64("AAEC", true), "\0\1\2", "binary decode")

local bytes = ""
for i = 0, 255 do
	bytes = bytes .. string.char(i)
end
t.eq(M.base64(M.base64(bytes), true), bytes, "round trip over all byte values")

local ok, err = M.base64("!!!!", true)
t.nil_err(ok, err, M.EINVAL, "invalid base64 text")

ok, err = M.base64("")
t.nil_err(ok, err, M.EFAULT, "empty input reports EFAULT")

ok, err = M.base64()
t.nil_err(ok, err, M.EFAULT, "missing input reports EFAULT")

t.finish("base64")
