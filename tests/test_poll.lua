local info = debug.getinfo(1, "S")
local dir = info.source:sub(2):match("^(.*)/") or "."
package.path = dir .. "/?.lua;" .. dir .. "/../?.lua;" .. package.path
package.cpath = dir .. "/../?.so;" .. package.cpath

local t = require "testlib"
local M = require "sysutil"

local r, w = M.pipe()

local events, err = M.poll({ [r] = M.POLLIN }, 20)
t.nil_err(events, err, M.ETIMEDOUT, "empty pipe times out")

t.eq(M.write(w, "x"), 1)
events = M.poll({ [r] = M.POLLIN }, 500)
t.type_is(events, "table")
t.ok(events[r] ~= nil, "the returned table is keyed by descriptor")

local ok, perr = M.poll({}, 0)
t.nil_err(ok, perr, M.ERANGE, "no valid descriptors")

ok, perr = M.poll({ [r] = 0 }, 0)
t.nil_err(ok, perr, M.ERANGE, "zero event masks are skipped")

ok, perr = M.poll(nil, 0)
t.nil_err(ok, perr, M.EINVAL)

ok, perr = M.poll({ [r] = M.POLLIN })
t.nil_err(ok, perr, M.EINVAL)

M.close(r, w)
t.finish("poll")
