local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local ok, err = M.umount("/sysutil-no-such-mountpoint")
t.nil_err(ok, err, M.ENOENT)

ok, err = M.umount("/sysutil-no-such-mountpoint", M.MNT_DETACH)
t.nil_err(ok, err, M.ENOENT)

ok, err = M.umount("")
t.nil_err(ok, err, M.EINVAL)

ok, err = M.umount()
t.nil_err(ok, err, M.EINVAL)

t.finish("umount")
