-- Plays one map of the disk with both players and takes pictures of it.
--   GAUNTLET_SCENE  the map, 8 to 128     GAUNTLET_AT     frames of the pictures, "3000 3100"
--   GAUNTLET_SEED   for the keys          GAUNTLET_TOUGH  1: the players keep their health
--   GAUNTLET_HZ     60: a display of 60 Hz
--   GAUNTLET_ROOM   1: a treasure room    GAUNTLET_POKES  "FRAME:NAME+OFFSET=VALUE ...", all decimal but the name
FRAMES = 0
if STARTED then return end
STARTED = true
local m = manager.machine
local mem = m.devices[":maincpu"].spaces["program"]
local env = function(n) return tonumber(os.getenv("GAUNTLET_" .. n) or "0") end
local sym = {}
for line in io.lines(os.getenv("GAUNTLET_MAP")) do
    local n, a = line:match("^(_[%w_]+)%s+= %$(%x+) ; addr")
    if n then sym[n] = tonumber(a, 16) & 0xFFFF end
end
sym._cells = 0x4000
local WORLD, PLAYER, SHOW, LATE = sym._world, sym._player, sym._show_on, sym._set_late
local key = {}
for _, p in pairs(m.ioport.ports) do
    for n, f in pairs(p.fields) do
        if n:lower():match("^space") then key.space = f end
        local d = n:match("^(%d)%s") or n:match("^(%d)$")
        if d then key[tonumber(d)] = f end
    end
end
local at = {}
for v in os.getenv("GAUNTLET_AT"):gmatch("%d+") do at[tonumber(v)] = true end
math.randomseed(env("SEED"))
-- For sprites.py: the state when the rules begin a pass, which is what the set
-- on the screen shows at its last step, and the sprite memory at that step.
local states, saved, state, longest, began = os.getenv("GAUNTLET_STATES"), 0, nil, 0, nil
local cpu = m.devices[":maincpu"]
local function bytes(read, from, n)
    local t = {}
    for i = 0, n - 1 do t[#t + 1] = string.char(read(from + i)) end
    return table.concat(t)
end
local function ram(a) return mem:read_u8(a) end
if states then
    T = mem:install_read_tap(sym._chance_stir, sym._chance_stir, "pass", function()
        if FRAMES < 2400 or cpu.state["PC"].value ~= sym._chance_stir or ram(SHOW) == 0 then return end
        began = emu.time()
        if FRAMES % 3 == 0 then
            state = bytes(ram, WORLD, env("WORLD")) .. bytes(ram, sym._monsters, 1) .. bytes(ram, 0x4400, 800)
        end
    end)
    -- the picture of a pass is ready when it is in set_next
    W = mem:install_write_tap(sym._set_next, sym._set_next, "ready", function(_, v)
        if began and v ~= 0xFF then longest = math.max(longest, emu.time() - began); began = nil end
    end)
end
local function save_sprites()
    if not state or ram(sym._set_step) ~= 3 then return end
    local function share(n) local s = m.memory.shares[n]; return function(a) return s:read_u8(a) end end
    saved = saved + 1
    local f = assert(io.open(string.format("%s/%03d", states, saved), "wb"))
    f:write(state, bytes(share(":sprites:attr_ram"), 0, 1024), bytes(share(":sprites:pattern_ram"), 0, 16384))
    f:close()
    state = nil
    local g = io.open(states .. "/../longest" .. env("SCENE"), "w")
    g:write(string.format("%.1f", longest * 1000)); g:close()
end
local held, pokes = {}, {}
for f, n, o, v in (os.getenv("GAUNTLET_POKES") or ""):gmatch("(%d+):([%w_]+)%+(%d+)=(%d+)") do
    table.insert(pokes, { tonumber(f), sym["_" .. n] + tonumber(o), tonumber(v) })
end
N = emu.add_machine_frame_notifier(function()
    FRAMES = FRAMES + 1
    if env("HZ") == 60 and FRAMES == 235 then       -- after NextZXOS, before the game looks
        local io = m.devices[":maincpu"].spaces["io"]
        io:write_u8(0x243B, 5)
        io:write_u8(0x253B, io:read_u8(0x253B) | 4)
    end
    if FRAMES == 2000 then T1, C1 = emu.time(), 0 end
    if FRAMES >= 2000 and FRAMES < 2600 then
        local n = mem:read_u8(sym._ticks)
        if TW then C1 = C1 + (n - TW) % 256 end
        TW = n
    end
    if FRAMES == 2600 then
        print(string.format("ticks in a second %.2f, frames %.2f", C1 / (emu.time() - T1), 600 / (emu.time() - T1)))
    end
    if FRAMES < 1100 then return end
    local show = mem:read_u8(SHOW) == 1
    if not show then
        key.space:set_value(FRAMES % 50 < 20 and 1 or 0)
        key[0]:set_value(FRAMES % 50 > 29 and 1 or 0)       -- fire: player 1 Sinclair 2, player 2 Sinclair 1
        key[5]:set_value(FRAMES % 50 > 29 and 1 or 0)
        if mem:read_u8(WORLD) == 1 then
            mem:write_u8(WORLD, 8)
            mem:write_u8(WORLD + env("FIRST"), env("SCENE"))
            if env("ROOM") == 1 then mem:write_u8(WORLD + env("ROOM_AT"), 1) end
        end
    elseif FRAMES % 8 == 0 then
        key.space:set_value(0)
        for i = 0, 9 do key[i]:set_value(0) end
        for who = 0, 1 do
            if math.random() < .25 then held[who] = math.random(0, 3) end
            local k = who == 0 and { [0] = 9, 8, 6, 7 } or { [0] = 4, 3, 1, 2 }
            if held[who] then key[k[held[who]]]:set_value(1) end
            if math.random() < .3 then key[who == 0 and 0 or 5]:set_value(1) end
        end
    end
    if show and env("TOUGH") == 1 then
        for who = 0, 1 do mem:write_u8(PLAYER + 32 * who + 2, 0x20) end
    end
    for _, p in ipairs(pokes) do if p[1] == FRAMES then mem:write_u8(p[2], p[3]) end end
    if states and FRAMES > 2400 then save_sprites() end
    if at[FRAMES] then
        m.video:snapshot()
        print("frame", FRAMES, "monsters", mem:read_u8(sym._monsters), "late", mem:read_u8(LATE), "level", mem:read_u8(WORLD), "map", mem:read_u8(WORLD + 1))
    end
end)
