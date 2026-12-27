local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local work = t.tmpdir("glob")
t.write_file(work .. "/alpha.txt", "a")
t.write_file(work .. "/beta.txt", "b")
t.write_file(work .. "/gamma.log", "c")

local files = M.glob(work .. "/*.txt")
t.type_is(files, "table")
local names = {}
for _, path in ipairs(files) do
	names[path:match("([^/]+)$")] = true
end
t.eq(names["alpha.txt"], true)
t.eq(names["beta.txt"], true)
t.eq(names["gamma.log"], nil)

local nomatch, err = M.glob(work .. "/*.missing")
t.nil_err(nomatch, err, 3, "GLOB_NOMATCH return code")

local checked = M.glob(work .. "/*.missing", M.GLOB_NOCHECK)
t.eq(checked[1], work .. "/*.missing", "GLOB_NOCHECK returns the pattern")

local ok, operr = M.glob("")
t.nil_err(ok, operr, M.EFAULT)

ok, operr = M.glob()
t.nil_err(ok, operr, M.EFAULT)

t.finish("glob")
