local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local file = t.tmpfile("dup")
t.write_file(file, "abcdef")

local fd = M.open(file, M.O_RDONLY)
local copy = M.dup(fd)
t.type_is(copy, "number")
t.neq(copy, fd)

local target = M.dup(fd, 60)
t.eq(target, 60, "dup2 to an explicit descriptor")
t.eq(M.fcntl(60, M.F_GETFD), 0, "dup2 clears FD_CLOEXEC")

local cloexec = M.dup(fd, 61, M.O_CLOEXEC)
t.eq(cloexec, 61, "dup3 with O_CLOEXEC")
t.eq(M.fcntl(61, M.F_GETFD), 1, "FD_CLOEXEC was set")

t.eq(M.dup(fd, fd), fd, "dup2 to the same descriptor returns it")

local ok, err = M.dup(fd, fd, M.O_CLOEXEC)
t.nil_err(ok, err, M.EINVAL, "dup3 requires different descriptors")

ok, err = M.dup(-1)
t.nil_err(ok, err, M.EINVAL)

ok, err = M.dup()
t.nil_err(ok, err, M.EINVAL)

-- Duplicated descriptors share the open file offset.
t.eq(M.read(copy, 2), "ab")
t.eq(M.read(60, 2), "cd", "dup2 shares the file offset")
M.close(fd, copy, 60, 61)

t.finish("dup")
