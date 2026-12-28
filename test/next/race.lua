-- The harness's probe of race.py: goes through the menu, starts a race of
-- test/rules/run.py with its keys, and writes the state at each pass as host.c does, the
-- time of the passes, and how many frames had no new picture.
--   NB_MAP  the link map     NB_OUT  the log     NB_KEYS  the keys of the race
--   NB_SET  level,fast,people,rivals,random      NB_PASSES  how many
--   NB_60   1: the video runs at 60 Hz           NB_CROWD  1: everybody is near the player
--   NB_LOOK 1: writes the sprites and the tilemap too, for look.py
--   NB_MENU  the second at which it leaves the menu
--   NB_SNAP  passes at which it takes a picture, with ,
local pinesy = ...
local m = manager.machine
local cpu = m.devices[":maincpu"]
local mem, io_space = cpu.spaces["program"], cpu.spaces["io"]
local at = {}
for l in io.lines(os.getenv("NB_MAP")) do
    local n, a = l:match("^_([%w_]+)%s+= %$(%x+) ; %w+, public")
    if n then at[n] = tonumber(a, 16) end
end
local f = assert(io.open(os.getenv("NB_KEYS"), "rb")); local keys = f:read("a"); f:close()
local set = {}
for n in os.getenv("NB_SET"):gmatch("%d+") do set[#set + 1] = tonumber(n) end
local level, fast, people, rivals, random = table.unpack(set)
local PASSES = math.min(tonumber(os.getenv("NB_PASSES")), #keys)
local CROWD, LOOK = os.getenv("NB_CROWD") == "1", os.getenv("NB_LOOK") == "1"
local MENU = tonumber(os.getenv("NB_MENU") or "0")          -- the menu stays until then
local snaps = {}
for n in (os.getenv("NB_SNAP") or ""):gmatch("%d+") do snaps[tonumber(n)] = true end
local out = assert(io.open(os.getenv("NB_OUT"), "w"))
out:setvbuf("line")
local function b(a) return mem:read_u8(a) end
local function w(a) return b(a) + 256 * b(a + 1) end
local SIZE = 14
local pass, going, stopped = -1, false, false       -- pass: how many have begun, less 1
local pictures, frames, late, most = 0, 0, 0, 0

local function dump()
    local o = at.objs
    local t = { string.format("P %d %d,%d %d,%d %02x %d%d%d%d %d/%02x a%d f%d h%d %02x%02x%02x L%d g%d,%d,%d,%d", pass, w(at.cam_x), w(at.cam_y), b(at.pos_x), b(at.pos_y),
        b(at.facing), b(at.speed_left), b(at.speed_right), b(at.speed_up), b(at.speed_down), b(at.energy), b(at.energy_step), b(at.anim), b(at.falling), b(at.hidden),
        b(at.score), b(at.score + 1), b(at.score + 2), b(at.laps_left), w(o + SIZE), w(o + SIZE + 2), w(o + 2 * SIZE), w(o + 2 * SIZE + 2)) }
    for i = 3, 30 do
        local a, r = o + SIZE * i, i >= 27
        t[#t + 1] = string.format("%d,%d,%x,%x,%x,%x,%d", w(a), w(a + 2), b(a + 9), b(a + 8), w(a + 4), r and b(a + 10) or 0, r and b(a + 11) * 10 + b(a + 12) or 0)
    end
    out:write(table.concat(t, " "), "\n")
end
local function finish(why)
    if stopped then return end
    stopped = true
    out:write(string.format("END %s: %d pictures in %d frames, %d late, the longest %.2f ms\n", why, pictures, frames, late, most * 1000))
    out:close()
end
local function put16(a, v) mem:write_u8(a, v & 255) mem:write_u8(a + 1, v >> 8) end

-- Everybody walks around the player, in all passes: more than a race ever has.
local function crowd()
    local x, y = w(at.cam_x) + b(at.pos_x), w(at.cam_y) + b(at.pos_y)
    for i = 3, 30 do
        local a = at.objs + SIZE * i
        put16(a, math.max(16, math.min(980, w(at.cam_x) + 20 + (i * 37) % 160)))
        put16(a + 2, math.max(16, math.min(440, w(at.cam_y) + 18 + (i * 23) % 110)))
        if i >= 27 then mem:write_u8(a + 10, (pass + i) % 8 * 2) end
    end
    mem:write_u8(at.energy, 190)
end

local function look()
    out:write(string.format("V %d,%d ", w(at.scroll_x), b(at.scroll_y)))
    local t = {}
    for i = 0, 71 do
        local a = at.sprite_bytes + 4 * i
        if b(a + 3) >= 128 then t[#t + 1] = string.format("%d,%d,%d", b(a) + 256 * (b(a + 2) & 1), b(a + 1), b(a + 3) & 63) end
    end
    out:write(table.concat(t, " "), "\n")
end

T = {}
local n60, frame = 0, 0
T.frames = emu.add_machine_frame_notifier(function()
    frame = frame + 1
    n60 = n60 + 1
    if os.getenv("NB_60") == "1" and n60 == 370 then       -- NextZXOS is up, the program is not
        io_space:write_u8(0x243b, 5)
        io_space:write_u8(0x253b, io_space:read_u8(0x253b) | 4)
    end
    if T.set or m.time:as_double() < 11 then return end
    T.set = true
    -- game_new writes 0 to the level
    T.level = mem:install_write_tap(at.level, at.level, "level", function(_, v)
        if v == 0 and not going then
            mem:write_u8(at.opt_fast, fast) mem:write_u8(at.opt_people, people) mem:write_u8(at.opt_rivals, rivals)
            T.chosen = true
            return level
        end
    end)
    -- race writes 256 to pass_long before its first pass
    T.long = mem:install_write_tap(at.pass_long + 1, at.pass_long + 1, "long", function(_, v)
        if T.chosen and not going then
            going = true
            for i = 0, rivals - 1 do
                local a, who = at.objs + SIZE * (27 + i), (random + i) & 3
                mem:write_u8(a + 12, who) mem:write_u8(a + 9, who == 3 and 0 or who * 16)
            end
        end
    end)
    T.did = mem:install_write_tap(at.did, at.did, "did", function(_, v)
        if v ~= 0 or not going or stopped then return end
        if pass >= 0 then
            pass = pass + 1
            dump()
        else
            pass = 0
        end
        out:write(string.format("T %d %.7f\n", pass, m.time:as_double()))
        if CROWD then crowd() end
        if snaps[pass] then m.video:snapshot() end
        if pass >= PASSES then finish("0") end
    end)
    T.keys = io_space:install_read_tap(0, 0xffff, "keys", function(a, v)
        if a & 1 == 1 or stopped then return end
        local high, down = a >> 8, frame % 24 < 8
        -- key_down reads all rows, from the first. Only keys_read reads the row of the race alone.
        if high == 0xFE then T.scan = true elseif high == 0x7F then T.scan = false end
        if not T.chosen then
            if m.time:as_double() < MENU then return 0xFF end
            -- 0 three times, to start, then 1 for each question
            T.zeros = T.zeros or 0
            if high == 0xEF and T.zeros < 3 and down then
                if T.pulse ~= frame // 24 then T.pulse, T.zeros = frame // 24, T.zeros + 1 end
                return 0xFE
            end
            if high == 0xF7 and T.zeros >= 3 and T.pulse ~= frame // 24 then return down and 0xFE or 0xFF end
            return 0xFF
        end
        if high == 0xBF then
            if down then T.scan = false end
            return down and 0xFE or 0xFF
        end
        if high == 0xF7 and going and not T.scan then
            local k = keys:byte(pass + 2) or 0
            return 0xFF & ~((k & 1) | (k & 2) | (k & 8) >> 1 | (k & 4) << 1 | (k & 16))
        end
        return 0xFF
    end)
    local since, fresh
    T.ticks = mem:install_write_tap(at.ticks, at.ticks, "ticks", function()
        if pass < 70 or stopped then return end
        frames = frames + 1
        if not fresh then late = late + 1 out:write(string.format("LATE %d\n", pass)) end
        fresh = false
        since = m.time:as_double()
    end)
    T.ready = mem:install_write_tap(at.picture_ready, at.picture_ready, "ready", function(_, v)
        if v == 1 and pass >= 70 and not stopped then
            pictures = pictures + 1
            fresh = true
            if since then most = math.max(most, m.time:as_double() - since) end
            if LOOK then look() end
        end
    end)
end)
