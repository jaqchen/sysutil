local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local function check_format(value, with_msec)
	local pattern = with_msec and
		"^%d%d%d%d%-%d%d%-%d%d %d%d:%d%d:%d%d%.%d%d%d$" or
		"^%d%d%d%d%-%d%d%-%d%d %d%d:%d%d:%d%d$"
	t.ok(value:match(pattern) ~= nil, "unexpected timestamp format: " .. value)
end

t.eq(M.timestr(0, 0, true), "1970-01-01 00:00:00.000")
t.eq(M.timestr(0, 123, true), "1970-01-01 00:00:00.123")
t.eq(M.timestr(0, 0, false),
	os.date("%Y-%m-%d %H:%M:%S", 0) .. ".000",
	"local time follows the process time zone")
t.eq(M.timestr(0, nil, true), "1970-01-01 00:00:00")
t.eq(M.timestr(0, 1234, true), "1970-01-01 00:00:00.234",
	"milliseconds are reduced modulo 1000")

check_format(M.timestr(), true)
check_format(M.timestr(nil, true), true)

local ok, err = M.timestr("not-a-timestamp")
t.nil_err(ok, err, M.EINVAL)

t.finish("timestr")
