local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local r, w = M.pipe()
local r2, w2 = M.pipe()
t.eq(M.write(w, "abcdef"), 6)

t.eq(M.tee(r, w2, 3, 0), 3)
t.eq(M.read(r, 3), "abc", "the original pipe still has the data")
t.eq(M.read(r2, 3), "abc", "the tee copy arrived")

local ok, err = M.tee(r, w2, 0, 0)
t.nil_err(ok, err, M.EINVAL)

ok, err = M.tee(r, w2)
t.eq(ok, nil)
t.type_is(err, "number")

local file = t.tmpfile("tee")
t.write_file(file, "data")
local fd = M.open(file, M.O_RDONLY)
ok, err = M.tee(fd, w2, 1, 0)
t.nil_err(ok, err, M.EINVAL, "tee requires pipe descriptors")
M.close(fd)

ok, err = M.tee()
t.nil_err(ok, err, M.EBADF)

M.close(r, w, r2, w2)
t.finish("tee")
