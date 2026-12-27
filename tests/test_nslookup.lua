local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local list = M.nslookup("localhost")
t.type_is(list, "table")
t.type_is(list[1], "string")

local found = false
for _, address in ipairs(list) do
	if address == "127.0.0.1" then
		found = true
	end
end
t.eq(found, true, "localhost resolves to 127.0.0.1")

local v4list = M.nslookup("localhost", 1)
t.type_is(v4list, "table")
for _, address in ipairs(v4list) do
	t.eq(address:find(":", 1, true), nil, "IPv4-only lookup")
end

local numeric = M.nslookup("127.0.0.1", 1)
t.eq(numeric[1], "127.0.0.1", "numeric IPv4 lookup")

local v6only, err = M.nslookup("127.0.0.1", 2)
t.nil_err(v6only, err, M.ERANGE, "numeric IPv4 has no IPv6 result")

local ok, lerr = M.nslookup("")
t.nil_err(ok, lerr, M.EINVAL)

ok, lerr = M.nslookup()
t.nil_err(ok, lerr, M.EINVAL)

t.finish("nslookup")
