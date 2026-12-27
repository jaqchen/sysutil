local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local file = t.tmpfile("open")
t.write_file(file, "hello")

local fd = M.open(file)
t.type_is(fd, "number")
t.eq(M.fcntl(fd, M.F_GETFD), 1, "default open sets FD_CLOEXEC")
t.eq(M.read(fd, 5), "hello")
M.close(fd)

t.eq(M.chmod(file, tonumber("0644", 8)), 0)
local newfile = file .. ".new"
fd = M.open(newfile, M.O_RDWR + M.O_CREAT + M.O_EXCL, tonumber("0600", 8))
t.type_is(fd, "number")
t.eq(M.write(fd, "created"), 7)
t.eq(M.lseek(fd, 0, M.SEEK_SET), 0)
t.eq(M.read(fd, 7), "created")
M.close(fd)
t.eq(M.stat(newfile).st_mode % 512, tonumber("0600", 8))

local ok, err = M.open(file .. ".missing")
t.nil_err(ok, err, M.ENOENT)

-- The default flags do not include O_CREAT.
ok, err = M.open(newfile .. ".missing", M.O_RDWR)
t.nil_err(ok, err, M.ENOENT)

ok, err = M.open("")
t.nil_err(ok, err, M.EINVAL)

ok, err = M.open()
t.nil_err(ok, err, M.EINVAL)

t.finish("open")
