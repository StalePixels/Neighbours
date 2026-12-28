-- The harness's probe of look.py: race.lua, and at some passes the state of the rules and
-- the memory of the tilemap, the sprites and the palettes. It puts the time to the end of
-- the pass, so everything is at its place in the next picture.
local pinesy = ...
local m = manager.machine
local mem = m.devices[":maincpu"].spaces["program"]
local real_open, log = io.open, os.getenv("NB_OUT")
-- race.lua writes its own log beside this one.
io.open = function(p, mode) return real_open(p == log and p .. ".race" or p, mode) end
local env = os.getenv
os.getenv = function(n) if n == "NB_PASSES" then return "330" end return env(n) end
assert(loadfile(env("NB_RACE")))(pinesy)
os.getenv, io.open = env, real_open
local out = assert(io.open(log, "w"))
local at = {}
for l in io.lines(env("NB_MAP")) do
    local n, a = l:match("^_([%w_]+)%s+= %$(%x+) ; %w+, public")
    if n then at[n] = tonumber(a, 16) end
end
local function b(a) return mem:read_u8(a) end
local function w(a) return b(a) + 256 * b(a + 1) end
local function hex(s) return (s:gsub(".", function(c) return string.format("%02x", c:byte()) end)) end
local function item(name) return emu.item(m.devices[":sprites"].items["0/:sprites:" .. name]) end
local function bytes(it) local t = {} for i = 0, it.count - 1 do t[#t + 1] = string.format("%02x", it:read(i)) end return table.concat(t) end
local function block(a, n) local t = {} for i = 0, n - 1 do t[#t + 1] = string.format("%02x", b(a + i)) end return table.concat(t) end
local pass, going, step, long, wait = -1, false, 0, 1, 0
LOOK = {}
LOOK.go = emu.add_machine_frame_notifier(function()
    if LOOK.set or m.time:as_double() < 11 then return end
    LOOK.set = true
    LOOK.long = mem:install_write_tap(at.pass_long + 1, at.pass_long + 1, "look long", function() going = going or T.chosen end)
    LOOK.did = mem:install_write_tap(at.did, at.did, "look", function(_, v)
        if v ~= 0 or not going then return end
        pass = pass + 1
        if pass == 0 then return end
        if b(at.did) & 1 == 1 then step, long = 0, b(at.walk_wait) else step = step + 1 end
        if pass > 330 or pass % 12 > 2 or step + 1 < long or wait > 0 then return end
        local t = { "LOOK " .. pass, string.format("cam %d,%d", w(at.cam_x), w(at.cam_y)), string.format("pos %d,%d", b(at.pos_x), b(at.pos_y)), "anim " .. b(at.anim),
            "hidden " .. b(at.hidden), "falling " .. b(at.falling), "facing " .. b(at.facing), "track " .. block(at.track, 1920), "look " .. block(at.track_look, 1920) }
        local o = {}
        for i = 0, 30 do
            local a = at.objs + 14 * i
            o[#o + 1] = string.format("%d,%d,%d,%d", w(a), w(a + 2), b(a + 9), b(a + 10))
        end
        t[#t + 1] = "objs " .. table.concat(o, " ")
        out:write(table.concat(t, "\n"), "\n")
        local n = w(at.pass_long)
        mem:write_u8(at.elapsed, n & 255) mem:write_u8(at.elapsed + 1, n >> 8)
        wait = 1
    end)
    LOOK.ready = mem:install_write_tap(at.picture_ready, at.picture_ready, "look ready", function(_, v)
        if wait == 1 and v == 1 then wait = 2
        elseif wait == 2 and v == 0 then
            wait = 0
            out:write("scroll ", w(at.scroll_x), ",", b(at.scroll_y), "\nsprites ", bytes(item("attr_ram")), "\npatterns ", bytes(item("pattern_ram")), "\nbank5 ",
                hex(pinesy.ram_read(0x40000 + 10 * 0x2000, 0x4000)), "\n")
            out:flush()
        end
    end)
end)
