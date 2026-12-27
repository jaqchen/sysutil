local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

t.eq(M.mountpoint("/"), true)

local work = t.tmpdir("mountpoint")
t.eq(M.mountpoint(work), false, "a plain directory is not a mount point")

local file = work .. "/file"
t.write_file(file, "data")
t.eq(M.mountpoint(file), false, "regular files are not mount points")
t.eq(M.mountpoint(work .. "/missing"), false)

local ok, err = M.mountpoint("")
t.nil_err(ok, err, M.EINVAL)

ok, err = M.mountpoint()
t.nil_err(ok, err, M.EINVAL)

t.finish("mountpoint")
