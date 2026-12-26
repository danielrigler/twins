local T = twins
local U = T.utils
local get, max, min, abs, log = U.get, math.max, math.min, math.abs, math.log
local F = {duck = 1, due = 0}

local GLYPH = {}
for ch, rows in ([[D=110,101,110 B=110,011,001 c=11,10,11 G=110,101,111 E=111,110,111 R=111,110,101 T=111,010,010 S=011,010,110 X=011101,010111,110101
V=001,111,111 H=101,111,101 Z=01111,01010,11010 F=111,110,100 P=111,111,100 O=111,101,111 W=101,111,111 M=101,010,101 K=010,101,010 A=001,011,111
_=000,111,111 C=111,100,111 N=111,101,101 U=101,101,111 I=1,1,1 Q=1110,1010,1011 Y=010,011,111 J=111,010,111 ^=010,101,000 v=000,101,010 *=010,101,010 +=010,111,010 #=1010,0101,1010]]):gmatch("(%S)=(%S+)") do
  local g, r = {}, 0
  for row in rows:gmatch("%d+") do
    for c = 1, #row do if row:sub(c, c) == "1" then g[#g + 1], g[#g + 2] = c, r end end
    r, g.w = r + 1, #row
  end
  GLYPH[ch] = g
end

local function level(id) return function() local v = get(id) return v > 0 and v end end
local function largest(ids)
  local t = {}
  for id in ids:gmatch("%S+") do t[#t + 1] = id end
  return function() local m = 0 for i = 1, #t do m = max(m, get(t[i])) end return m > 0 and m end
end

local wander = {}
for i = 1, 3 do wander[i] = {math.random(), math.random(), 0} end
local function drift(i, now)
  local w = wander[i]
  if now - w[3] >= 4 then w[1], w[2], w[3] = w[2], math.random(), max(w[3] + 4, now - 4) end
  return w[1] + (w[2] - w[1]) * (now - w[3]) * 0.25
end
local function wobbly(f, mod, i) return function(now) local v = f() return v and (get(mod) == 2 and v * drift(i, now) or v) end end

local tapes = largest("sine_drive_wet wobble_mix chew_depth lossdegrade_mix genloss_mix reel_mix")
local function tape() return get("tape_mix") == 2 and max(25, tapes() or 0) or tapes() end
local function reverb() local v = get("reverb_mix") return v > -40 and (get("rev_freeze") == 1 and 100 or (v + 40) / 0.58) end
local function octave(f) return max(0, log(f / 20)) / log(1000) end
local function filter()
  local a, b, c, d = get("1cutoff"), get("2cutoff"), get("1hpf"), get("2hpf")
  return (a < 19999 or b < 19999 or c > 20.1 or d > 20.1) and max(1 - octave(min(a, b)), octave(max(c, d))) * 100
end
local BANDS = {}
for v = 1, 2 do for _, k in ipairs({"low_gain", "mid_gain", "high_gain", "tilt"}) do BANDS[#BANDS + 1] = v .. "eq_" .. k end end
local function eq() local m = 0 for i = 1, 8 do m = max(m, abs(get(BANDS[i]))) end return m > 0.005 and m * 100 end
local function stereo()
  local w, r = abs(get("Width") - 100), get("rspeed") * 100
  local s = (get("haas") == 2 or get("monobass_mix") == 2) and 25 or 0
  return (w > 0 or r > 0 or s > 0) and max(w, r, s)
end
local function glitch() local v = get("glitch_ratio") return v > 0 and get("glitch_mix") > 0 and v end
local delay, halo, shimmer, prism, drive, fuzz, crush = level("delay_mix"), level("halo_mix"), level("shimmer_mix1"), level("prism_mix"), level("analogdrive_mix"), level("fuzz_mix"), level("bitcrush_mix")
local reso, fold, ring, spiral, ott = level("resonator_mix"), level("wavefold_mix"), level("ringmod_mix"), level("spiral_mix"), level("ott_mix")
local ws, remap, bass = level("ws_mix"), level("remap_mix"), level("bass_mix")
local function spec() local v = get("spec_mix") return v > 0 and (get("spec_freeze") == 1 and 100 or v) end
local octaver, chorus, maxi = largest("sub_mix super_mix"), largest("dimension_mix stchorus_mix vibe_mix"), largest("max_high max_low")
local driven = wobbly(drive, "analogdrive_mod", 1)

local bands = {}
for _, id in ipairs(BANDS) do bands[id] = 0 end
F.groups = {
  {id = "tw_delay", on = delay, clear = {delay_mix = 0}},
  {id = "tw_reverb", on = reverb, clear = {reverb_mix = -40, rev_freeze = 0}},
  {id = "tw_halo", on = halo, clear = {halo_mix = 0}},
  {id = "tw_shimmer", on = shimmer, clear = {shimmer_mix1 = 0}},
  {id = "tw_prism", on = prism, clear = {prism_mix = 0}},
  {id = "tw_drive", on = drive, clear = {analogdrive_mix = 0}},
  {id = "tw_fuzz", on = fuzz, clear = {fuzz_mix = 0}},
  {id = "tw_tape", on = tape, clear = {tape_mix = 1, sine_drive_wet = 0, wobble_mix = 0, chew_depth = 0, lossdegrade_mix = 0, genloss_mix = 0, reel_mix = 0}},
  {id = "tw_eq", on = eq, clear = bands, lfos = {"eq_tilt"}},
  {id = "tw_filter", on = filter, clear = {["1cutoff"] = 20000, ["2cutoff"] = 20000, ["1hpf"] = 20, ["2hpf"] = 20}, lfos = {"cutoff", "hpf"}},
  {id = "tw_stereo", on = stereo, clear = {Width = 100, haas = 1, rspeed = 0, monobass_mix = 1}},
  {id = "tw_chorus", on = chorus, clear = {dimension_mix = 0, stchorus_mix = 0, vibe_mix = 0}},
  {id = "tw_bitcrush", on = crush, clear = {bitcrush_mix = 0}},
  {id = "tw_reso", on = reso, clear = {resonator_mix = 0}},
  {id = "tw_wavefold", on = fold, clear = {wavefold_mix = 0}},
  {id = "tw_ringmod", on = ring, clear = {ringmod_mix = 0}},
  {id = "tw_spiral", on = spiral, clear = {spiral_mix = 0}},
  {id = "tw_sub", on = octaver, clear = {sub_mix = 0, super_mix = 0}},
  {id = "tw_bass", on = bass, clear = {bass_mix = 0}},
  {id = "tw_ott", on = ott, clear = {ott_mix = 0}},
  {id = "tw_max", on = maxi, clear = {max_high = 0, max_low = 0}},
  {id = "tw_ws", on = ws, clear = {ws_mix = 0}},
  {id = "tw_spec", on = spec, clear = {spec_mix = 0, spec_freeze = 0}},
  {id = "tw_remap", on = remap, clear = {remap_mix = 0}},
  {id = "tw_glitch", on = glitch, clear = {glitch_ratio = 0}}}

local ICONS = {
  {"K", function() return T.clocksync.synced() and 100 end, beat = true},
  {"A", function() return T.arp.running() and 100 end, ramp = true},
  {"F", filter, lock = "lock_filter"}, {"E", eq, lock = "lock_eq"}, {"B", wobbly(crush, "bitcrush_mod", 2), lock = "lock_bitcrush"}, {"O", reso, lock = "lock_reso"}, {"W", fold, lock = "lock_wavefold"}, {"M", ring, lock = "lock_ringmod"},
  {"V", driven, lock = "lock_drive"}, {"#", fuzz, lock = "lock_fuzz"},
  {"U", octaver, glyph = function() return get("sub_mix") <= 0 and "^" or get("super_mix") <= 0 and "v" or "*" end, lock = "lock_sub"},
  {"c", ott, lock = "lock_ott"}, {"S", spiral, lock = "lock_spiral"}, {"G", glitch, lock = "lock_glitch"}, {"Q", ws, lock = "lock_ws"}, {"Y", spec, lock = "lock_spec"}, {"J", remap, lock = "lock_remap"}, {"T", tape, lock = "lock_tape"}, {"P", prism, lock = "lock_prism"},
  {"X", wobbly(shimmer, "shimmer_mod1", 3), lock = "lock_shimmer"}, {"H", halo, lock = "lock_halo"}, {"D", delay, lock = "lock_delay", duck = true},
  {"R", reverb, lock = "lock_reverb"}, {"+", maxi, lock = "lock_max"}, {"_", bass, lock = "lock_bass"}, {"Z", stereo, lock = "lock_stereo"}, {"C", chorus, lock = "lock_chorus"}}

local RAMP, HOT = {0.35, 0.65, 1}, {{2, 0}, {3, 1}, {2, 2}, {1, 1}}
local runs = {n = 0}

local function dot(l, x, y)
  local n = runs.n
  if n > 0 and runs[n - 1] == y and runs[n - 3] == l and runs[n - 2] + runs[n] == x then runs[n] = runs[n] + 1 return end
  runs[n + 1], runs[n + 2], runs[n + 3], runs[n + 4], runs.n = l, x, y, 1, n + 4
end

function F.text(s, l)
  runs.n = 0
  local x = 7
  for i = 1, #s do
    local g = GLYPH[s:sub(i, i)]
    for k = 1, #g, 2 do dot(l, x + g[k] - 1, g[k + 1]) end
    x = x + g.w + 1
  end
  return runs, x
end

function F.icons(now)
  runs.n = 0
  local x, blink = 7, now * 2 % 1 < 0.5
  for i = 1, #ICONS do
    local ic = ICONS[i]
    local v = ic[2](now)
    if v then
      local l = 1 + min(max(v, 0), 100) * 0.14 // 1
      if ic.lock and blink and get(ic.lock) == 2 then l = l > 13 and l - 2 or l + 2 end
      if ic.duck then l = 1 + (l - 1) * min(max(F.duck, 0), 1) // 1 end
      local g, hot = GLYPH[ic.glyph and ic.glyph() or ic[1]], ic.beat and HOT[clock.get_beats() // 1 % 4 + 1]
      for k = 1, #g, 2 do
        local c, r = g[k], g[k + 1]
        dot(hot and (c == hot[1] and r == hot[2] and 15 or 3) or ic.ramp and max(1, l * RAMP[c] // 1) or l, x + c - 1, r)
      end
      x = x + g.w + 1
    end
  end
  return runs, x
end

function F.clear()
  T.undo.checkpoint()
  for _, g in ipairs(F.groups) do
    if g.on(0) then
      for _, k in ipairs(g.lfos or {}) do
        for v = 1, 2 do
          local i = T.lfo.find(v .. k)
          if i then T.lfo.off(i) end
        end
      end
      for id, v in pairs(g.clear) do U.set(id, v) end
    end
  end
  F.due = 0
end

local head, all_off, mid, at, first, mask = nil, nil, {}, {}, 0, -1

function F.order_init(from, split, last)
  local P = params.params
  first, head, all_off, mid = from, P[from], P[from + 1], {}
  for k = from + 2, split - 1 do mid[#mid + 1] = P[k] end
  for _, g in ipairs(F.groups) do
    local i = params.lookup[g.id]
    g.block = {}
    for k = i, i + P[i]:get() do g.block[#g.block + 1] = P[k] end
  end
  for k = from, last do at[P[k]] = k end
end

local function visible()
  local P, H, t, i = params.params, params.hidden, {}, 1
  while i <= params.count do
    local p = P[i]
    if not H[i] then t[#t + 1] = p end
    i = i + (p.t == params.tGROUP and p:get() + 1 or 1)
  end
  return t
end

local function reorder(want)
  local P, H, L = params.params, params.hidden, params.lookup
  local menu = _menu and _menu.m and _menu.m.PARAMS
  local key = menu and (menu.group and "oldpos" or "pos")
  local row = menu and type(menu[key]) == "number" and menu[key]
  local cur = row and visible()[row + 1]
  local open = menu and menu.group and type(menu.groupid) == "number" and P[menu.groupid]
  local seq = {head}
  for pass = 1, 2 do
    for k, g in ipairs(F.groups) do
      if (want >> (k - 1) & 1 == 1) == (pass == 1) then for _, p in ipairs(g.block) do seq[#seq + 1] = p end end
    end
    if pass == 1 then
      seq[#seq + 1] = all_off
      for _, p in ipairs(mid) do seq[#seq + 1] = p end
    end
  end
  local hid = {}
  for k, p in ipairs(seq) do hid[k] = H[at[p]] end
  for k, p in ipairs(seq) do
    local i = first + k - 1
    P[i], H[i], at[p] = p, hid[k], i
    if p.id then L[p.id] = i end
  end
  H[at[head]], H[at[all_off]] = want == 0, want == 0
  local states = _menu and _menu.binarystates
  if states then for k, p in ipairs(seq) do if p.t == params.tBINARY and p.behavior ~= "trigger" then states.on[first + k - 1] = p:get() end end end
  if open then menu.groupid = at[open] or menu.groupid end
  if row then
    local list = visible()
    if cur and H[at[cur]] then cur = mid[2] end
    local pos = max(min(#list - 1, row), 0)
    for k, p in ipairs(list) do if p == cur then pos = k - 1 end end
    menu[key] = pos
  end
  U.menu_rebuild()
end

function F.order(now, up)
  if not head or now < F.due then return end
  F.due = now + 0.2
  local menu = _menu and _menu.m and _menu.m.PARAMS
  if up and (not menu or menu.mode == 5) then return end
  local want = 0
  for k, g in ipairs(F.groups) do if g.on(now) then want = want | 1 << (k - 1) end end
  if want ~= mask then mask = want reorder(want) end
end

return F
