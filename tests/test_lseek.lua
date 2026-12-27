local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local file = t.tmpfile("lseek")
t.write_file(file, "0123456789")
local fd = M.open(file, M.O_RDONLY)

t.eq(M.lseek(fd), 0, "offset and whence default to 0 and SEEK_SET")
t.eq(M.lseek(fd, 0, M.SEEK_END), 10)
t.eq(M.lseek(fd, 2), 2, "default whence is SEEK_SET")
t.eq(M.lseek(fd, 3, M.SEEK_CUR), 5)
t.eq(M.lseek(fd, -2, M.SEEK_END), 8)
t.eq(M.lseek(fd, 20, M.SEEK_SET), 20, "seeking past EOF is allowed")

local ok, err = M.lseek(fd, 0, 99)
t.nil_err(ok, err, M.EINVAL)

ok, err = M.lseek(10000, 0, M.SEEK_SET)
t.nil_err(ok, err, M.EBADF)

ok, err = M.lseek()
t.nil_err(ok, err, M.ERANGE)

M.close(fd)
t.finish("lseek")
