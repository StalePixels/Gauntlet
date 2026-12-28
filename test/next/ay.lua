-- Writes the registers of the AY after each interrupt while the title tune
-- plays, for test/next/ay.py: 11 bytes each.
FRAMES = 0
if STARTED then return end
STARTED = true
local m = manager.machine
local cpu = m.devices[":maincpu"]
local mem, io = cpu.spaces["program"], cpu.spaces["io"]
local sym = {}
for line in _G.io.lines(os.getenv("GAUNTLET_MAP")) do
    local n, a = line:match("^(_[%w_]+)%s+= %$(%x+) ; addr")
    if n then sym[n] = tonumber(a, 16) & 0xFFFF end
end
local out = assert(_G.io.open(os.getenv("GAUNTLET_LOG"), "wb"))
local regs, reg, count = {}, 0, 0
for i = 0, 15 do regs[i] = 0 end
S = io:install_write_tap(0xFFFD, 0xFFFD, "select", function(_, v) reg = v & 15 end)
W = io:install_write_tap(0xBFFD, 0xBFFD, "write", function(_, v) regs[reg] = v end)
N = emu.add_machine_frame_notifier(function() FRAMES = FRAMES + 1 end)
-- the interrupt counts _ticks before it plays: what is there then is a whole frame
T = mem:install_write_tap(sym._ticks, sym._ticks, "tick", function()
    if FRAMES < 200 or count == 1500 then return end
    local t = {}
    for i = 0, 10 do t[#t + 1] = string.char(regs[i]) end
    out:write(table.concat(t))
    count = count + 1
    if count == 1 then print("first tick at frame", FRAMES) end
    if count == 1500 then out:close(); m:exit() end
end)
