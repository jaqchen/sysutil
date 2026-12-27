local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local name = "SYSUTIL_GETENV_TEST"
t.eq(M.setenv(name, "value"), 0)
t.eq(M.getenv(name), "value")

local ok, err = M.getenv("SYSUTIL_NO_SUCH_ENV_VARIABLE_" .. M.getpid())
t.nil_err(ok, err, M.ENOENT)

ok, err = M.getenv("")
t.nil_err(ok, err, M.EINVAL)

ok, err = M.getenv()
t.nil_err(ok, err, M.EINVAL)

M.setenv(name)
t.finish("getenv")
