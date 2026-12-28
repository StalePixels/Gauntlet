-- Plays into a level and saves pages of RAM, and what the sprite hardware has,
-- for test/next/pictures.py. GAUNTLET_OUT is the folder.
FRAMES = 0
if STARTED then return end
STARTED = true
local m = manager.machine
local out = os.getenv("GAUNTLET_OUT")
local ram = emu.item(m.devices[":ram"].items["0/m_pointer"])
local attributes, patterns = m.memory.shares[":sprites:attr_ram"], m.memory.shares[":sprites:pattern_ram"]
local space, zero
for _, p in pairs(m.ioport.ports) do
    for n, f in pairs(p.fields) do
        if n:lower():match("^space") then space = f end
        if n:match("^0%s") or n == "0" then zero = f end
    end
end
local function save(name, bytes)
    local f = assert(io.open(out .. "/" .. name, "wb")); f:write(bytes); f:close()
end
local function page(p)
    local t = {}
    for i = 0, 8191 do t[#t + 1] = string.char(ram:read(0x40000 + p * 0x2000 + i)) end
    return table.concat(t)
end
N = emu.add_machine_frame_notifier(function()
    FRAMES = FRAMES + 1
    if FRAMES > 1100 and FRAMES < 3100 then
        space:set_value(FRAMES % 50 < 20 and 1 or 0)
        zero:set_value(FRAMES % 50 > 29 and 1 or 0)
    end
    if FRAMES == 3100 then space:clear_value(); zero:clear_value() end
    if FRAMES == 3200 then
        for p = 118, 125 do save("page" .. p, page(p)) end
        for name, v in pairs({ attributes = { attributes, 1024 }, patterns = { patterns, 16384 } }) do
            local t = {}
            for i = 0, v[2] - 1 do t[#t + 1] = string.char(v[1]:read_u8(i)) end
            save(name, table.concat(t))
        end
        m:exit()
    end
end)
