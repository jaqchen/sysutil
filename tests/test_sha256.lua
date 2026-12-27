local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local HELLO_HEX =
	"b94d27b9934d3e08a52e52d7da7dabfac484efe37a5380ee9088f7ace2efcde9"
local EMPTY_HEX =
	"e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"
local HELLO5_HEX =
	"2cf24dba5fb0a30e26e83b2ac5b9e29e1b161e5c1fa7425e73043362938b9824"

local hex, size = M.sha256("hello world", false, true)
t.eq(hex, HELLO_HEX)
t.eq(size, 11)

local raw = M.sha256("hello world")
t.type_is(raw, "string")
t.eq(#raw, 32)

hex, size = M.sha256("", false, true)
t.eq(hex, EMPTY_HEX)
t.eq(size, 0)

local work = t.tmpdir("sha256")
local file = work .. "/file"
t.write_file(file, "hello world")

hex, size = M.sha256(file, true, true, 5)
t.eq(hex, HELLO5_HEX, "maxbytes limits the hashed file data")
t.eq(size, 5)

hex, size = M.sha256(file, true, true)
t.eq(hex, HELLO_HEX, "hash by file path")
t.eq(size, 11)

local fd = M.open(file, M.O_RDONLY)
hex, size = M.sha256(fd, false, true)
t.eq(hex, HELLO_HEX, "hash by descriptor")
t.eq(size, 11)
M.close(fd)

local ok, err = M.sha256(file .. ".missing", true, true)
t.nil_err(ok, err, M.ENOENT)

ok, err = M.sha256(1000, false, true)
t.nil_err(ok, err, M.EBADF)

t.finish("sha256")
