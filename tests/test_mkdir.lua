local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local work = t.tmpdir("mkdir")

local simple = work .. "/simple"
t.eq(M.mkdir(simple), 0)
t.eq(M.stat(simple).isdir, true)

local ok, err = M.mkdir(simple)
t.nil_err(ok, err, M.EEXIST, "existing directory")

local nested = work .. "/one/two/three"
local oldmask = M.umask(0)
t.eq(M.mkdir(nested, tonumber("0700", 8), true), 0)
M.umask(oldmask)
t.eq(M.stat(nested).isdir, true)
t.eq(M.stat(work .. "/one").isdir, true)
t.eq(M.stat(work .. "/one/two").isdir, true)
t.eq(M.stat(nested).st_mode % 512, tonumber("0700", 8),
	"recursive creation applies the requested mode")
t.eq(M.mkdir(nested, nil, true), 0, "parents mode succeeds on existing dirs")

ok, err = M.mkdir(work .. "/missing/child")
t.nil_err(ok, err, M.ENOENT, "parents=false requires an existing parent")

ok, err = M.mkdir(work .. "/missing/child", nil, false)
t.nil_err(ok, err, M.ENOENT)

local blocking = work .. "/blocking"
t.write_file(blocking, "file")
ok, err = M.mkdir(blocking .. "/child", nil, true)
t.nil_err(ok, err, M.ENOTDIR, "a file cannot be a parent directory")

ok, err = M.mkdir("")
t.nil_err(ok, err, M.EFAULT)

ok, err = M.mkdir()
t.nil_err(ok, err, M.EFAULT)

t.finish("mkdir")
