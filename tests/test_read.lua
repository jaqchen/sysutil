local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local work = t.tmpdir("read")
local file = work .. "/file"
t.write_file(file, "abcdefghij")

t.eq(M.read(file), "abcdefghij", "path form reads the whole file")
t.eq(M.read(file, 3), "abc", "explicit length")
t.eq(M.read(file, 100, 4), "abcd", "maxlen caps the read")

local fd = M.open(file, M.O_RDONLY)
t.eq(M.read(fd, 4), "abcd")
t.eq(M.read(fd), "efghij", "descriptor form continues at the current offset")
t.eq(M.read(fd, 16), "", "EOF yields an empty string")
M.close(fd)

local stripped = work .. "/strip"
t.write_file(stripped, "abc \t\r\n\0")
t.eq(M.read(stripped, 100, nil, M.OPT_RSTRIP), "abc")
t.eq(M.read(stripped), "abc \t\r\n\0", "raw read keeps whitespace and NUL")

local empty = work .. "/empty"
t.write_file(empty, "")
t.eq(M.read(empty), "")

local ok, err = M.read(work .. "/missing")
t.nil_err(ok, err, M.ENOENT)

ok, err = M.read(10000, 10)
t.nil_err(ok, err, M.EBADF)

ok, err = M.read()
t.nil_err(ok, err, M.EINVAL)

t.finish("read")
