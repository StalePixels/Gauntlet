-- Plays the NEX by itself and writes the state of the rules before each pass,
-- for test/next/lockstep.py. All names are those of the link map.
--   GAUNTLET_MAP     the link map      GAUNTLET_LOG   the file to write
--   GAUNTLET_PASSES  how many          GAUNTLET_LEVEL the first level, 0: 1
--   GAUNTLET_SEED    for the keys      GAUNTLET_WORLD the size of world_t
-- MAME runs the script again when NextZXOS resets the machine at its start.
FRAMES = 0
if STARTED then return end
STARTED = true
local m = manager.machine
local cpu = m.devices[":maincpu"]
local mem = cpu.spaces["program"]
local env = function(n) return tonumber(os.getenv("GAUNTLET_" .. n)) end
local sym = {}
for line in io.lines(os.getenv("GAUNTLET_MAP")) do
    local n, a = line:match("^(_[%w_]+)%s+= %$(%x+) ; addr")
    if n then sym[n] = tonumber(a, 16) & 0xFFFF end
end
local function need(n) return assert(sym[n], n .. " is not in the map") end
local PLAYER, WORLD, STIR = need("_player"), need("_world"), need("_chance_stir")
local SHOW = need("_show_on")
local parts = { { WORLD, env("WORLD") }, { PLAYER, 64 }, { 0x4000, 1024 }, { need("_monsters"), 1 }, { 0x4400, 800 },
    { need("_shots"), 1 }, { need("_shot_room"), 84 }, { 0x4720, 128 }, { need("_chance_a"), 2 }, { need("_chance_b"), 2 },
    { need("_ticks"), 1 }, { need("_set_late"), 1 } }
local log = assert(io.open(os.getenv("GAUNTLET_LOG"), "wb"))
math.randomseed(env("SEED"))
local space, zero             -- zero is fire for player 1
for _, p in pairs(m.ioport.ports) do
    for n, f in pairs(p.fields) do if n:lower():match("^space") or n:lower():match("break space") then space = f end
        if n:match("^0%s") or n == "0" then zero = f end
    end
end
assert(space and zero, "no SPACE or 0 key")
local count, held, playing = 0, { 0, 0 }, false
N = emu.add_machine_frame_notifier(function()
    FRAMES = FRAMES + 1
    if playing then return end
    if FRAMES == 1100 then mem:write_u8(need("_chance_a"), env("SEED")) end
    if FRAMES > 1100 then           -- a key while NextZXOS loads the NEX is BREAK
        space:set_value(FRAMES % 50 < 20 and 1 or 0)
        zero:set_value(FRAMES % 50 > 29 and 1 or 0)
    end
    if env("LEVEL") > 1 and FRAMES > 1100 and mem:read_u8(WORLD) == 1 then mem:write_u8(WORLD, env("LEVEL")) end
end)
S = mem:install_read_tap(STIR, STIR, "pass", function()
    -- before that, NextZXOS has other code at this address
    if FRAMES < 1100 or cpu.state["PC"].value ~= STIR then return end
    if mem:read_u8(SHOW) == 0 then return end       -- the call before a level is made
    if not playing then playing = true; space:clear_value(); zero:clear_value() end
    for w = 0, 1 do
        if math.random() < .12 then held[w + 1] = ({ 0, 1, 2, 4, 8, 5, 6, 9, 10, 1, 2, 4, 8 })[math.random(13)] | held[w + 1] & 0x10 end
        if math.random() < .1 then held[w + 1] = held[w + 1] & 0x0F | (math.random() < .35 and 0x10 or 0) end
        mem:write_u8(PLAYER + 32 * w + 7, held[w + 1] | (math.random() < .03 and 0x20 or 0))
    end
    for _, p in ipairs(parts) do
        local t = {}
        for i = 0, p[2] - 1 do t[#t + 1] = string.char(mem:read_u8(p[1] + i)) end
        log:write(table.concat(t))
    end
    count = count + 1
    if count >= env("PASSES") then log:close(); m:exit() end
end)
