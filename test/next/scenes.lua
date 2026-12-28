-- The harness's probe of scenes.py: writes variables of the program at set times.
--   NB_MAP      the link map      NB_POKES  "SECOND NAME OFFSET VALUE", with ;
--   NB_LOADING  a file for the pixels of Layer 2 when the start-up shows them
--   NB_END      1: the player wins the first race, and has no energy in the second
local pinesy = ...
local m = manager.machine
local mem = m.devices[":maincpu"].spaces["program"]
local at = {}
for l in io.lines(os.getenv("NB_MAP")) do
    local n, a = l:match("^_([%w_]+)%s+= %$(%x+) ; %w+, public")
    if n then at[n] = tonumber(a, 16) end
end
local pokes = {}
for t, n, o, v in (os.getenv("NB_POKES") or ""):gmatch("([%d.]+) ([%w_]+) (%d+) (%d+)") do pokes[#pokes + 1] = { tonumber(t), n, tonumber(o), tonumber(v) } end
local loading = os.getenv("NB_LOADING") or ""
local END = os.getenv("NB_END") == "1"
S = {}
S.frames = emu.add_machine_frame_notifier(function()
    local now = m.time:as_double()
    if loading ~= "" and now > 9.6 then
        local f = io.open(loading, "wb")
        for p = 18, 23 do f:write(pinesy.ram_read(0x40000 + p * 0x2000, 0x2000)) end
        f:close()
        loading = ""
    end
    if now > 12 and not S.level and #pokes > 0 then
        S.level = mem:install_write_tap(at.level, at.level, "level", function(_, v)
            for _, p in ipairs(pokes) do if v == 0 and p[2] == "level" then return p[4] end end
        end)
    end
    if END and now > 34 and not S.won then
        S.won = true
        -- the last gate of the last lap is where the player is
        mem:write_u8(at.laps_left, 1)
        S.gate = true
        mem:write_u8(at.score, 0x01)
    end
    if END and S.gate and now < 36 then
        -- a gate around the player in each frame, until the lap is over
        local x, y = mem:read_u16(at.cam_x) + mem:read_u8(at.pos_x), mem:read_u16(at.cam_y) + mem:read_u8(at.pos_y)
        mem:write_u16(at.objs + 14, x) mem:write_u16(at.objs + 16, y + 4)
        mem:write_u16(at.objs + 28, x + 32) mem:write_u16(at.objs + 30, y + 4)
    end
    if END and now > 55 and now < 58 then mem:write_u8(at.energy, 2) end
end)
