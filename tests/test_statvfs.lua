local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local vfs = M.statvfs("/")
t.type_is(vfs, "table")
t.type_is(vfs.f_frsize, "number")
t.type_is(vfs.f_bsize, "number")
t.type_is(vfs.f_blocks, "number")
t.type_is(vfs.f_bfree, "number")
t.type_is(vfs.f_bavail, "number")
t.type_is(vfs.f_files, "number")
t.type_is(vfs.f_ffree, "number")
t.type_is(vfs.f_fsid, "number")
t.type_is(vfs.f_namemax, "number")
t.type_is(vfs.f_flag, "number")
t.ok(vfs.f_bsize > 0)
t.ok(vfs.f_blocks > 0)
t.eq(vfs.f_type, nil, "statvfs shape uses f_flag/f_namemax")

local stfs = M.statvfs("/", true)
t.type_is(stfs, "table")
t.type_is(stfs.f_type, "number")
t.type_is(stfs.f_bsize, "number")
t.type_is(stfs.f_blocks, "number")
t.type_is(stfs.f_bfree, "number")
t.type_is(stfs.f_bavail, "number")
t.type_is(stfs.f_files, "number")
t.type_is(stfs.f_ffree, "number")
t.type_is(stfs.f_frsize, "number")
t.type_is(stfs.f_namelen, "number")
t.type_is(stfs.f_flags, "number")
t.eq(stfs.f_fsid, nil, "statfs shape uses f_type/f_flags")
t.ok(stfs.f_type > 0)

local ok, err = M.statvfs("/sysutil-no-such-path")
t.nil_err(ok, err, M.ENOENT)

ok, err = M.statvfs("")
t.nil_err(ok, err, M.EINVAL)

ok, err = M.statvfs()
t.nil_err(ok, err, M.EINVAL)

t.finish("statvfs")
