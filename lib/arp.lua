local T = twins
local U, S = T.utils, T.scales
local get, set, obj, clamp, floor, random, HUGE = U.get, U.set, U.obj, util.clamp, math.floor, math.random, math.huge
local A = {}
local N = 8
local PALETTE = {-7, -5, -4, -3, 0, 0, 2, 4, 4, 6, 7}
local IDS = {nsteps = {"arp_steps", 1, 8}, mode = {"arp_mode", 1, 4}, twin = {"arp_twin", 1, 3}, octaves = {"arp_octaves", 1, 3}}
local PITCH, SIZE, DENS, PROB, RAT = {"1pitch", "2pitch"}, {"1size", "2size"}, {"1density", "2density"}, {"1probability", "2probability"}, {"1ratcheting_prob", "2ratcheting_prob"}
local deg, vol, rat = {}, {}, {}
for i = 1, N do deg[i], vol[i], rat[i] = 0, 100, 1 end
local running, ratio, count, co = false, {1, 1}, {0, 0}, {}
local size0, prob0, sent_pitch, sent_size = {}, {}, {}, {}

local function rate(v) return clamp(T.clocksync.density(v) or get(DENS[v]), 0.1, 250) end

local function length(v, ms, half)
  local step = (half and 500 or 1000) / rate(v)
  local n = (ms > step and step or ms) * get("arp_overlap")
  return n > 10000 and 10000 or n
end

local function semitones(d, scale)
  local iv = S.intervals(scale)
  if not iv then return d end
  local n = #iv - 1
  local o = floor(d / n)
  return iv[d - o * n + 1] + o * 12
end

local function order(t, n)
  local mode = get("arp_mode")
  if n <= 1 then return 1 end
  if mode == 1 then return (t - 1) % n + 1 end
  if mode == 2 then return n - (t - 1) % n end
  if mode == 4 then return random(n) end
  local p = (t - 1) % (2 * n - 2)
  return p < n and p + 1 or 2 * n - 1 - p
end

local function fit(v, half)
  local n = length(v, get(SIZE[v]), half)
  if half or n ~= sent_size[v] then sent_size[v] = n engine.size(v, n * 0.001) end
end

local function step(v)
  local t, n, twin = count[v] + 1, get("arp_steps"), get("arp_twin")
  count[v] = t
  local i = order(t, n)
  if v == 2 and twin == 2 then i = (i - 1 + n // 2) % n + 1 elseif v == 2 and twin == 3 then i = n + 1 - i end
  local double = rat[i] * 100 < get(RAT[v])
  fit(v, double)
  if not T.loaded(v) then return double end
  local scale = obj("pitch_quantize_scale"):string()
  local st = semitones((v == 2 and twin == 3) and -deg[i] or deg[i], scale) + (t - 1) // n % get("arp_octaves") * 12
  local base = S.quantize(get(PITCH[v]), scale)
  local total = clamp(base + st, -48, 48)
  ratio[v] = 2 ^ ((total - base) / 12)
  local p = 2 ^ (total / 12) * T.midi.bend(v)
  if p ~= sent_pitch[v] then sent_pitch[v] = p engine.pitch_offset(v, p) end
  engine.vel_amp(v, vol[i] * 0.01)
  engine.key_grain(v)
  return double
end

local function wait(v, part)
  local hz = rate(v)
  if T.clocksync.synced() then clock.sync(clock.get_tempo() / (60 * hz) * (part == 1 and 1 or 0.5)) else clock.sleep(part / hz) end
end

local function stop()
  for v = 1, 2 do if co[v] then clock.cancel(co[v]) co[v] = nil end end
end

local function start()
  stop()
  for v = 1, 2 do
    co[v] = clock.run(function()
      local part = 1
      while true do
        wait(v, part)
        part = 1
        if step(v) then
          wait(v, 0.5)
          if T.loaded(v) then engine.key_grain(v) end
          part = 0.5
        end
      end
    end)
  end
end

local function enable(on)
  if on == running then return end
  running = on
  for v = 1, 2 do
    sent_pitch[v], sent_size[v] = nil, nil
    if on then
      count[v] = 0
      size0[v], prob0[v] = size0[v] or get(SIZE[v]), prob0[v] or get(PROB[v])
      set(PROB[v], 0)
      fit(v)
    else
      ratio[v] = 1
      engine.vel_amp(v, 1)
      obj(PITCH[v]):bang()
      set(SIZE[v], size0[v])
      obj(SIZE[v]):bang()
      set(PROB[v], prob0[v])
      size0[v], prob0[v] = nil, nil
    end
  end
  if on then start() else stop() end
end

local function pick(a, b)
  local d
  repeat d = PALETTE[random(#PALETTE)] until d ~= a and d ~= b
  return d
end

function A.randomize()
  local n = random(2, N)
  for k, r in pairs(IDS) do set(r[1], k == "nsteps" and n or random(1, k == "octaves" and 2 or r[3]), true) end
  for i = 1, N do
    deg[i] = pick(deg[i - 1])
    vol[i] = random(6) == 1 and 0 or random(55, 100)
    rat[i] = random()
  end
  if deg[n] == deg[1] then deg[n] = pick(deg[1], deg[n - 1]) end
  for _ = 1, 20 do
    local lo, hi = 99, -99
    for i = 1, n do lo, hi = math.min(lo, deg[i]), math.max(hi, deg[i]) end
    if hi - lo >= 4 then break end
    local i = random(n)
    deg[i] = pick(deg[(i - 2) % n + 1], deg[i % n + 1])
  end
  vol[1] = math.max(vol[1], 80)
end

function A.ratio(v) return ratio[v] end
function A.running() return running end
function A.max_size(v) return running and 1000 / rate(v) or HUGE end
function A.size(v, ms) return running and length(v, ms) or ms end

function A.snapshot()
  local s = {deg = {table.unpack(deg)}, vol = {table.unpack(vol)}, rat = {table.unpack(rat)}, pre_size1 = size0[1], pre_size2 = size0[2], pre_prob1 = prob0[1], pre_prob2 = prob0[2]}
  for k, r in pairs(IDS) do s[k] = get(r[1]) end
  return s
end

function A.restore(s)
  if type(s) ~= "table" then return end
  for k, r in pairs(IDS) do set(r[1], clamp(tonumber(s[k]) or get(r[1]), r[2], r[3]), true) end
  local function fill(t, from, lo, hi) if type(from) == "table" then for i = 1, N do t[i] = clamp(tonumber(from[i]) or t[i], lo, hi) end end end
  fill(deg, s.deg, -14, 14) fill(vol, s.vol, 0, 100) fill(rat, s.rat, 0, 1)
  size0 = {tonumber(s.pre_size1), tonumber(s.pre_size2)}
  prob0 = {tonumber(s.pre_prob1), tonumber(s.pre_prob2)}
  count[1], count[2] = 0, 0
end

function A.add_params()
  params:add_option("arp_on", "Arp!", {"OFF", "ON"}, 1)
  params:set_action("arp_on", function(v) enable(v == 2) end)
  params:add_number("arp_steps", "Steps", 1, N, 4)
  params:add_option("arp_mode", "Order", {"up", "down", "up/down", "random"}, 1)
  params:add_option("arp_twin", "Twin", {"same", "offset", "mirror"}, 1)
  params:add_number("arp_octaves", "Octaves", 1, 3, 1)
  params:add_control("arp_overlap", "Overlap", controlspec.new(1, 8, "lin", 0.1, 1, "x"))
  params:set_action("arp_overlap", function() if running then fit(1) fit(2) end end)
  params:add_binary("arp_randomize", "RaNd0m1ze!", "trigger", 0)
  params:set_action("arp_randomize", function() T.undo.checkpoint() A.randomize() end)
end

function A.cleanup() stop() running = false end

return A
