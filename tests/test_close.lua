local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local r, w = M.pipe(M.O_CLOEXEC)
local count, errors = M.close(r, w)
t.eq(count, 2)
t.eq(errors, 0)

count, errors = M.close(r, w)
t.eq(count, 0)
t.eq(errors, 2, "already closed descriptors are errors")

count, errors = M.close()
t.eq(count, 0)
t.eq(errors, 0, "no arguments is a no-op")

count, errors = M.close(-1, "not-a-descriptor")
t.eq(count, 0)
t.eq(errors, 0, "invalid values are ignored")

local file = t.tmpfile("close")
t.write_file(file, "data")
local fd = M.open(file, M.O_RDONLY)
count, errors = M.close(fd, 10000)
t.eq(count, 1)
t.eq(errors, 1, "partially successful close reports both counts")

t.finish("close")
