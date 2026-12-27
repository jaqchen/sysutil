local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local work = t.tmpdir("sendfile")
local src = work .. "/src"
local dst1 = work .. "/dst1"
local dst2 = work .. "/dst2"
t.write_file(src, "0123456789abcdef")

local infd = M.open(src, M.O_RDONLY)
local outfd = M.open(dst1, M.O_WRONLY + M.O_CREAT + M.O_TRUNC,
	tonumber("0644", 8))

local copied, newoff = M.sendfile(outfd, infd, 4, 6)
t.eq(copied, 6)
t.eq(newoff, 10, "explicit offset returns the new input offset")
t.eq(M.read(dst1), "456789")
t.eq(M.lseek(infd, 0, M.SEEK_CUR), 0,
	"an explicit offset does not change the input descriptor position")

local out2 = M.open(dst2, M.O_WRONLY + M.O_CREAT + M.O_TRUNC,
	tonumber("0644", 8))
local n = M.sendfile(out2, infd, nil, 4)
t.eq(n, 4, "omitting the offset returns only the byte count")
t.eq(M.read(dst2), "0123")
t.eq(M.lseek(infd, 0, M.SEEK_CUR), 4,
	"without an offset the input position advances")

local tail, offset = M.sendfile(out2, infd, 14, 10)
t.eq(tail, 2, "short read at end of file")
t.eq(offset, 16)

local ok, err = M.sendfile(outfd, infd)
t.nil_err(ok, err, M.EINVAL, "count is required")

ok, err = M.sendfile(outfd, infd, 0, 0)
t.nil_err(ok, err, M.EINVAL)

ok, err = M.sendfile(outfd, outfd, 0, 1)
t.nil_err(ok, err, M.EBADF, "input and output must differ")

M.close(infd, outfd, out2)
t.finish("sendfile")
