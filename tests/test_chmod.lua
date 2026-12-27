local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local file = t.tmpfile("chmod")
t.write_file(file, "data")

t.eq(M.chmod(file, tonumber("0600", 8)), 0, "chmod by path")
local st = M.stat(file)
t.eq(st.st_mode % 512, tonumber("0600", 8))

local fd = M.open(file, M.O_RDONLY)
t.type_is(fd, "number")
t.eq(M.chmod(fd, tonumber("0640", 8)), 0, "chmod by descriptor")
M.close(fd)
st = M.stat(file)
t.eq(st.st_mode % 512, tonumber("0640", 8))

local ok, err = M.chmod(file)
t.nil_err(ok, err, M.EINVAL, "missing mode")

ok, err = M.chmod(file, tonumber("0644", 8))
t.eq(ok, 0, "restore mode")
ok, err = M.chmod(file .. ".missing", tonumber("0644", 8))
t.nil_err(ok, err, M.ENOENT)

ok, err = M.chmod(10000, tonumber("0644", 8))
t.nil_err(ok, err, M.EBADF)

t.finish("chmod")
