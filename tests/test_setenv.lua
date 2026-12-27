local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local name = "SYSUTIL_SETENV_TEST_" .. M.getpid()

t.eq(M.setenv(name, "one"), 0)
t.eq(M.getenv(name), "one")

t.eq(M.setenv(name, "two"), 0, "overwrite by default")
t.eq(M.getenv(name), "two")

t.eq(M.setenv(name, "three", false), 0)
t.eq(M.getenv(name), "two", "overwrite=false keeps the old value")

t.eq(M.setenv(name, "four", false), 0)
t.eq(M.getenv(name), "two")

t.eq(M.setenv(name), 0, "missing value unsets the variable")
local value, err = M.getenv(name)
t.eq(value, nil)
t.eq(err, M.ENOENT)

t.eq(M.setenv(name, "five"), 0)
t.eq(M.setenv(name, ""), 0)
value, err = M.getenv(name)
t.eq(value, nil, "an empty value also unsets the variable")
t.eq(err, M.ENOENT)

local ok, serr = M.setenv("", "value")
t.nil_err(ok, serr, M.EINVAL)

ok, serr = M.setenv()
t.nil_err(ok, serr, M.EINVAL)

t.finish("setenv")
