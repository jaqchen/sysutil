local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local work = t.tmpdir("mkfifo")
local fifo = work .. "/fifo"

local oldmask = M.umask(0)
t.eq(M.mkfifo(fifo, tonumber("0600", 8)), 0)
M.umask(oldmask)

local st = M.stat(fifo)
t.eq(st.isfifo, true)
t.eq(st.st_mode % 512, tonumber("0600", 8))

local ok, err = M.mkfifo(fifo)
t.nil_err(ok, err, M.EEXIST)

ok, err = M.mkfifo(work .. "/missing/fifo")
t.nil_err(ok, err, M.ENOENT)

ok, err = M.mkfifo("")
t.nil_err(ok, err, M.EFAULT)

ok, err = M.mkfifo()
t.nil_err(ok, err, M.EFAULT)

t.finish("mkfifo")
