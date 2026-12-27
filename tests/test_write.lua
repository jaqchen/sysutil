local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local work = t.tmpdir("write")
local file = work .. "/file"

t.eq(M.write(file, "hello"), 5)
t.eq(M.read(file), "hello")
t.eq(M.write(file, "replaced"), 8, "default flags truncate")
t.eq(M.read(file), "replaced")

t.eq(M.write(file, "!", M.O_WRONLY + M.O_APPEND), 1)
t.eq(M.read(file), "replaced!")

local fd = M.open(file, M.O_WRONLY + M.O_APPEND)
t.eq(M.write(fd, "?"), 1)
M.close(fd)
t.eq(M.read(file), "replaced!?")

local r, w = M.pipe()
t.eq(M.write(w, "pipe-data"), 9)
t.eq(M.read(r, 9), "pipe-data")
M.close(r, w)

local binary = work .. "/binary"
t.eq(M.write(binary, "\0\1\2hello\0"), 9)
t.eq(M.read(binary), "\0\1\2hello\0")

local ok, err = M.write(work .. "/missing-dir/file", "data")
t.nil_err(ok, err, M.ENOENT)

ok, err = M.write(10000, "data")
t.nil_err(ok, err, M.EBADF)

ok, err = M.write(file)
t.nil_err(ok, err, M.EFAULT)

ok, err = M.write(file, "")
t.nil_err(ok, err, M.EFAULT)

t.finish("write")
