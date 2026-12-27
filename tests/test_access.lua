local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local file = t.tmpfile("access")
t.write_file(file, "data")

t.eq(M.access(file), 0, "access(F_OK) on an existing file")
t.eq(M.access(file, M.F_OK), 0, "explicit F_OK")
t.eq(M.access(file, M.R_OK), 0, "readable file")
t.eq(M.access(file, M.W_OK), 0, "writable file")
t.eq(M.access("/bin/sh", M.X_OK), 0, "executable file")

local ok, err = M.access(file, M.X_OK)
t.nil_err(ok, err, M.EACCES, "non-executable file should deny X_OK")

ok, err = M.access(file .. ".missing")
t.nil_err(ok, err, M.ENOENT, "missing file")

ok, err = M.access("")
t.nil_err(ok, err, M.EINVAL, "empty path")

t.finish("access")
