--
-- Run every tests/test_*.lua script in its own Lua interpreter.
--
-- Usage (normally invoked by `make tests`):
--     LUA=lua5.1 lua5.1 tests/run.lua
--
-- Exit status for individual tests:
--     0  all assertions passed
--     77 skipped (environment does not support the operation)
--     *  failed
--

local function shellquote(s)
	return "'" .. tostring(s):gsub("'", "'\\''") .. "'"
end

local function command_ok(cmd)
	local a = os.execute(cmd)
	if type(a) == "number" then
		return a == 0
	end
	return a == true
end

local function decode_exec(a, b, c)
	if type(a) == "number" then
		local status = a
		if status == -1 then
			return 1
		end
		if status > 255 then
			if status % 256 ~= 0 then
				return 1
			end
			return math.floor(status / 256)
		end
		return status
	end
	if a == true then
		return 0
	end
	if b == "exit" then
		return c or 1
	end
	return 1
end

local function read_all(path)
	local f = io.open(path, "rb")
	if not f then
		return ""
	end
	local data = f:read("*a")
	f:close()
	return data
end

local function list_glob(pattern)
	local files = {}
	local directory = pattern:match("^(.*)/") or "."
	local p = io.popen("find " .. shellquote(directory) ..
		" -maxdepth 1 -type f -name 'test_*.lua' -print 2>/dev/null")
	if not p then
		return files
	end
	for line in p:lines() do
		if line ~= "" then
			files[#files + 1] = line
		end
	end
	p:close()
	table.sort(files)
	return files
end

local function usage()
	io.stderr:write("usage: LUA=lua5.1 lua5.1 tests/run.lua [test-file ...]\n")
	os.exit(2)
end

local script = arg[0] or "tests/run.lua"
local script_dir = script:match("^(.*)/") or "."
local root = script_dir .. "/.."

if not io.open(root .. "/sysutil.so", "rb") then
	io.stderr:write("error: sysutil.so not found in " .. root ..
		"; build it first with `make`\n")
	os.exit(2)
end

local lua = os.getenv("LUA") or "lua"
local tests = {}
if #arg > 0 then
	for idx = 1, #arg do
		tests[#tests + 1] = arg[idx]
	end
else
	tests = list_glob(script_dir .. "/test_*.lua")
end
if #tests == 0 then
	io.stderr:write("error: no tests/test_*.lua files found\n")
	os.exit(2)
end

local use_timeout = command_ok("command -v timeout >/dev/null 2>&1")
local env = string.format(
	"LUA_CPATH=%s LUA_PATH=%s LUA=%s",
	shellquote(root .. "/?.so;;"),
	shellquote(root .. "/tests/?.lua;" .. root .. "/?.lua;;"),
	shellquote(lua))

local passed, failed, skipped = 0, 0, 0
local failed_names = {}

for _, test in ipairs(tests) do
	local name = test:match("([^/]+)$") or test
	local outfile = os.tmpname()
	local timeout = use_timeout and "timeout 60 " or ""
	local command = string.format(
		"cd %s && env %s %s%s %s < /dev/null > %s 2>&1",
		shellquote(root), env, timeout, shellquote(lua),
		shellquote(test), shellquote(outfile))
	io.stdout:write(string.format("RUN  %-34s ", test))
	io.stdout:flush()

	local a, b, c = os.execute(command)
	local code = decode_exec(a, b, c)
	local output = read_all(outfile)
	os.remove(outfile)

	if code == 0 then
		passed = passed + 1
		io.stdout:write("PASS\n")
	elseif code == 77 then
		skipped = skipped + 1
		io.stdout:write("SKIP\n")
		for line in output:gmatch("[^\n]+") do
			io.stdout:write("      ", line, "\n")
		end
	else
		failed = failed + 1
		failed_names[#failed_names + 1] = test
		io.stdout:write(string.format("FAIL (exit %d)\n", code))
		io.stdout:write(output:gsub("[^\n]+\n", "      %0"))
		if #output > 0 and output:sub(-1) ~= "\n" then
			io.stdout:write("\n")
		end
	end
	io.stdout:flush()
end

io.stdout:write(string.format(
	"\n%d passed, %d failed, %d skipped\n",
	passed, failed, skipped))
if failed > 0 then
	io.stdout:write("failed tests:\n")
	for _, name in ipairs(failed_names) do
		io.stdout:write("  ", name, "\n")
	end
	os.exit(1)
end
os.exit(0)
