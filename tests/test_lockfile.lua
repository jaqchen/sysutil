local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local work = t.tmpdir("lockfile")
local lock = work .. "/lock"

local fd = M.lockfile(lock, "first process", 100)
t.type_is(fd, "number")
t.eq(M.read(lock), "first process", "message is stored in the lock file")

local ok, err = M.lockfile(lock, "second process", 60)
t.nil_err(ok, err, M.ETIMEDOUT, "a held lock times out")

M.close(fd)
local fd2 = M.lockfile(lock, "second process", 100)
t.type_is(fd2, "number")
t.eq(M.read(lock), "second process", "message is replaced after lock release")
M.close(fd2)

t.eq(M.access(lock), 0, "the lock file remains after closing")

ok, err = M.lockfile("")
t.nil_err(ok, err, M.EFAULT)

ok, err = M.lockfile()
t.nil_err(ok, err, M.EFAULT)

t.finish("lockfile")
