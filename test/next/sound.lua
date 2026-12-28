-- The harness's probe of sound.py: race.lua, with the writes to the AY in the menu, the
-- notes of the race, and the samples that the program makes of them.
local pinesy = ...
local m = manager.machine
local cpu = m.devices[":maincpu"]
local mem, ports = cpu.spaces["program"], cpu.spaces["io"]
local real_open, log, env = io.open, os.getenv("NB_OUT"), os.getenv
io.open = function(p, mode) return real_open(p == log and p .. ".race" or p, mode) end
os.getenv = function(n) if n == "NB_PASSES" then return "300" end return env(n) end
assert(loadfile(env("NB_RACE")))(pinesy)
os.getenv, io.open = env, real_open
local out = assert(io.open(log, "w"))
local at = {}
for l in io.lines(env("NB_MAP")) do
    local n, a = l:match("^_([%w_]+)%s+= %$(%x+) ; %w+, public")
    if n then at[n] = tonumber(a, 16) end
end
local reg, ay, line, going = 0, {}, {}, false
for i = 0, 15 do ay[i] = 0 end
local hold = m.time:as_double()
S = {}
S.go = emu.add_machine_frame_notifier(function()
    if S.set or m.time:as_double() < 10.5 then return end
    S.set = true
    S.ay = ports:install_write_tap(0, 0xffff, "ay", function(a, v)
        if a == 0xfffd then reg = v & 31 end
        if a == 0xbffd and reg < 16 then
            ay[reg] = v
            if reg == 9 and not going and ay[7] == 0x3C then
                out:write(string.format("AY %.6f %d %d %d %d\n", m.time:as_double(), ay[0] + 256 * ay[1], ay[2] + 256 * ay[3], ay[8], ay[9]))
            end
        end
    end)
    S.wave = mem:install_write_tap(at.wave, at.wave + 1023, "wave", function(_, v)
        if going then out:write("W ", v, "\n") end
    end)
    S.queue = mem:install_write_tap(at.queue, at.queue + 31, "queue", function(a, v)
        if going and (a - at.queue) % 2 == 0 then out:write("NOTE ", v, "\n") end
    end)
    S.long = mem:install_write_tap(at.pass_long + 1, at.pass_long + 1, "sound long", function() going = going or T.chosen end)
end)
