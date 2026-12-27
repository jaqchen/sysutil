local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

-- Never perform a real pivot_root in the test suite.
local ok, err = M.pivot_root("/sysutil-no-such-new-root",
	"/sysutil-no-such-put-old")
t.eq(ok, nil)
t.type_is(err, "number")

ok, err = M.pivot_root("", "/put-old")
t.nil_err(ok, err, M.EINVAL)

ok, err = M.pivot_root("/new-root", "")
t.nil_err(ok, err, M.EINVAL)

ok, err = M.pivot_root()
t.nil_err(ok, err, M.EINVAL)

t.finish("pivot_root")
