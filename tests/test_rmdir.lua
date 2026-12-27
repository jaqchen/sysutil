local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local work = t.tmpdir("rmdir")
local first = work .. "/first"
local second = work .. "/second"
t.eq(M.mkdir(first), 0)
t.eq(M.mkdir(second), 0)

local count, err = M.rmdir(first, second)
t.eq(count, 2)
t.eq(err, 0)

count, err = M.rmdir(first)
t.eq(count, 0)
t.eq(err, M.ENOENT)

local parent = work .. "/parent"
t.eq(M.mkdir(parent), 0)
t.eq(M.mkdir(parent .. "/child"), 0)
count, err = M.rmdir(parent)
t.eq(count, 0)
t.eq(err, M.ENOTEMPTY)

local mixed = work .. "/mixed"
t.eq(M.mkdir(mixed), 0)
count, err = M.rmdir(mixed, work .. "/missing")
t.eq(count, 1)
t.eq(err, M.ENOENT, "the last error is returned")

count, err = M.rmdir()
t.eq(count, 0)
t.eq(err, 0)

t.finish("rmdir")
