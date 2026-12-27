local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

-- A real chroot requires CAP_SYS_CHROOT and would invalidate the paths used
-- by the rest of the test suite, so only failure paths are exercised here.
local ok, err = M.chroot("/sysutil-no-such-directory")
t.nil_err(ok, err, M.ENOENT)

ok, err = M.chroot()
t.nil_err(ok, err, M.EINVAL)

t.finish("chroot")
