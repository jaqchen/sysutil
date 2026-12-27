local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

-- Actual mounting needs CAP_SYS_ADMIN; exercise validation and a missing
-- mount point, both of which are safe without privileges.
local ok, err = M.mount("none", "/sysutil-no-such-mountpoint", "tmpfs", 0)
t.nil_err(ok, err, M.ENOENT)

ok, err = M.mount(nil, nil)
t.nil_err(ok, err, M.EINVAL)

ok, err = M.mount()
t.nil_err(ok, err, M.EINVAL)

t.finish("mount")
