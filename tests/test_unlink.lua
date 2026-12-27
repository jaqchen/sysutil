local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local work = t.tmpdir("unlink")
local files = { work .. "/a", work .. "/b", work .. "/c" }
for _, path in ipairs(files) do
	t.write_file(path, path)
end

local count, err = M.unlink(files[1], files[2])
t.eq(count, 2)
t.eq(err, 0)

count, err = M.unlink(files[1])
t.eq(count, 0)
t.eq(err, M.ENOENT)

local directory = work .. "/dir"
t.eq(M.mkdir(directory), 0)
count, err = M.unlink(directory)
t.eq(count, 0)
t.eq(err, M.EISDIR, "directories are not unlinked")

count, err = M.unlink(files[3], work .. "/missing")
t.eq(count, 1)
t.eq(err, M.ENOENT, "the last error is returned")

count, err = M.unlink()
t.eq(count, 0)
t.eq(err, 0)

t.finish("unlink")
