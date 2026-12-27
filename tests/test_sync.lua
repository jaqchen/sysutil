local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local file = t.tmpfile("sync")
local fd = M.open(file, M.O_RDWR + M.O_CREAT, tonumber("0644", 8))
t.type_is(fd, "number")
t.eq(M.write(fd, "durable"), 7)
t.eq(M.sync(fd), 0, "syncfs by descriptor")
M.close(fd)

t.eq(M.sync(), 0, "global sync")

local ok, err = M.sync(10000)
t.false_err(ok, err, M.EBADF, "bad descriptor returns false")

t.finish("sync")
