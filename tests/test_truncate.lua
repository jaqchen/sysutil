local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local file = t.tmpfile("truncate")
t.write_file(file, "abcdef")

t.eq(M.truncate(file, 3), 0)
t.eq(M.read(file), "abc")
t.eq(M.stat(file).st_size, 3)

t.eq(M.truncate(file, 5), 0)
t.eq(M.stat(file).st_size, 5)
t.eq(M.read(file), "abc\0\0", "extending a file fills with NUL bytes")

local fd = M.open(file, M.O_RDWR)
t.eq(M.truncate(fd, 2), 0)
M.close(fd)
t.eq(M.read(file), "ab")

local ok, err = M.truncate(file .. ".missing", 1)
t.nil_err(ok, err, M.ENOENT)

ok, err = M.truncate(10000, 1)
t.nil_err(ok, err, M.EBADF)

ok, err = M.truncate(file, -1)
t.nil_err(ok, err, M.EINVAL)

ok, err = M.truncate(file)
t.nil_err(ok, err, M.EINVAL)

t.finish("truncate")
