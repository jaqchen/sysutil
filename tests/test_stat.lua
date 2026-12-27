local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local work = t.tmpdir("stat")
local file = work .. "/file"
t.write_file(file, "hello")

local st = M.stat(file)
t.type_is(st, "table")
t.eq(st.isreg, true)
t.eq(st.st_size, 5)
t.type_is(st.st_dev, "number")
t.type_is(st.st_ino, "number")
t.type_is(st.st_mode, "number")
t.type_is(st.st_nlink, "number")
t.type_is(st.st_uid, "number")
t.type_is(st.st_gid, "number")
t.type_is(st.st_rdev, "number")
t.type_is(st.st_blksize, "number")
t.type_is(st.st_blocks, "number")
t.type_is(st.st_atime, "number")
t.type_is(st.st_mtime, "number")
t.type_is(st.st_ctime, "number")

local dir_st = M.stat(work)
t.eq(dir_st.isdir, true)
t.eq(dir_st.isreg, nil)

local fifo = work .. "/fifo"
t.eq(M.mkfifo(fifo), 0)
t.eq(M.stat(fifo).isfifo, true)

local dev = M.stat("/dev/null")
t.eq(dev.ischr, true, "character device")

local link = work .. "/link"
local dangling = work .. "/dangling"
t.eq(M.symlink(file, link), 0)
t.eq(M.symlink(work .. "/missing", dangling), 0)

st = M.stat(link)
t.eq(st.isreg, true, "stat follows symlinks")
st = M.stat(link, true)
t.eq(st.issym, true, "lstat reports symlinks")
t.eq(st.isreg, nil)
t.eq(M.stat(dangling, true).issym, true)

local ok, err = M.stat(dangling)
t.nil_err(ok, err, M.ENOENT, "stat follows a dangling symlink")

ok, err = M.stat(work .. "/missing")
t.nil_err(ok, err, M.ENOENT)

ok, err = M.stat("")
t.nil_err(ok, err, M.EFAULT)

ok, err = M.stat()
t.nil_err(ok, err, M.EFAULT)

t.finish("stat")
