local T = twins
local U, S = T.utils, T.scales
local get, set, obj, locked = U.get, U.set, U.obj, U.locked
local random, sin, log, sqrt, clamp = math.random, math.sin, math.log, math.sqrt, util.clamp
local N, DT, TAU, HUGE = 16, 1 / 30, math.pi * 2, math.huge

local lfo = {limits_gen = 0, slots_gen = 0, sine_all = false}
local SHAPES = {"sine", "random", "square", "walk"}
local SIZE, FILTER, VOLUME, PITCH, DENSITY = 1, 2, 3, 4, 5

lfo.targets = {"none", "1pan", "2pan", "1seek", "2seek", "1jitter", "2jitter", "1spread", "2spread", "1size", "2size", "1density", "2density", "1volume", "2volume", "1pitch", "2pitch", "1cutoff", "2hpf", "1speed", "2speed", "1hpf", "2cutoff", "1eq_tilt", "2eq_tilt"}
lfo.index = {}
for i, t in ipairs(lfo.targets) do lfo.index[t] = i end

local SPEC = {
  pan     = {lo = -100, hi = 100, depth = {25, 90}, freq = {0.1, 1}, chance = 0.75, fixed = true},
  seek    = {lo = 0, hi = 100, user = true, depth = {0, 100}, freq = {0.1, 0.5}, chance = 0.3, band = 0},
  speed   = {lo = -2, hi = 2, user = true, depth = {10, 50}, freq = {0.1, 0.6}, chance = 0.3},
  jitter  = {lo = 0, hi = 4999, user = true, depth = {20, 70}, freq = {0.1, 0.75}, chance = 0.7},
  spread  = {lo = 0, hi = 100, user = true, depth = {10, 30}, freq = {0.1, 0.75}, chance = 0.7},
  size    = {lo = 20, hi = 999, user = true, depth = {5, 40}, freq = {0.1, 0.75}, chance = 0.7, kind = SIZE, ratio = 0.01, rand = {20, 599}},
  density = {lo = 0.1, hi = 50, user = true, depth = {5, 75}, freq = {0.1, 0.75}, chance = 0.7, kind = DENSITY, ratio = 0.01, rand = {1, 30}},
  volume  = {lo = -70, hi = 10, depth = {2, 3}, freq = {0.1, 0.4}, chance = 1, kind = VOLUME, band = 0.004, sine = true, fixed = true},
  pitch   = {lo = -48, hi = 48, user = true, depth = {5, 30}, freq = {0.1, 0.7}, chance = 0, kind = PITCH, band = 0},
  cutoff  = {lo = 20, hi = 19999, depth = {5, 30}, freq = {0.1, 0.7}, chance = 0.15, kind = FILTER, ratio = 0.005, log = true},
  hpf     = {lo = 21, hi = 20000, depth = {5, 25}, freq = {0.1, 0.7}, chance = 0.15, kind = FILTER, ratio = 0.005, log = true},
  eq_tilt = {lo = -1, hi = 1, depth = {5, 40}, freq = {0.1, 0.7}, chance = 0.3, sine = true},
}

local TGT = {}
for _, id in ipairs(lfo.targets) do
  if id ~= "none" then
    local t, s = tonumber(id:sub(1, 1)), id:sub(2)
    TGT[id] = {id = id, track = t, name = s, spec = SPEC[s], min = t .. "min_" .. s, max = t .. "max_" .. s}
  end
end
lfo.info = TGT

local K = {lfo = {}, target = {}, shape = {}, freq = {}, depth = {}, offset = {}}
for i = 1, N do
  K.lfo[i], K.target[i], K.shape[i] = i .. "lfo", i .. "lfo_target", i .. "lfo_shape"
  K.freq[i], K.depth[i], K.offset[i] = i .. "lfo_freq", i .. "lfo_depth", i .. "offset"
  lfo[i] = {phase = 0, freq = 0.05, shape = 4, depth = 50, offset = 0, prev = 0, walk = 0, vel = 0, on = false, lo = 0, hi = 100, half = 50, ratio = 1, track = 1}
end
lfo.keys = K

function lfo.to_norm(id, lo, hi, v)
  if hi <= lo then return 0 end
  if TGT[id].spec.log and lo > 0 and v > 0 then return log(v / lo) / log(hi / lo) end
  return (v - lo) / (hi - lo)
end

function lfo.from_norm(id, lo, hi, n)
  if hi <= lo then return lo end
  if TGT[id].spec.log and lo > 0 then return lo * (hi / lo) ^ n end
  return lo + n * (hi - lo)
end

function lfo.range(id, narrow)
  local t = TGT[id]
  if not t then return nil end
  local s = t.spec
  local lo, hi = s.lo, s.hi
  if s.user then lo, hi = get(t.min) or lo, get(t.max) or hi end
  if lo > hi then lo, hi = hi, lo end
  local r = narrow and s.rand
  if r then
    local a, b = r[1] > lo and r[1] or lo, r[2] < hi and r[2] or hi
    if a <= b then return a, b end
  end
  return lo, hi
end

local function bounds(o, lo, hi)
  o.lo, o.hi, o.half, o.ratio, o.dirty = lo, hi, (hi - lo) * 0.5, (lo > 0 and hi > lo) and hi / lo or 1, false
end

function lfo.set_morph_range(i, lo, hi)
  local o = lfo[i]
  if lo then o.morph = true bounds(o, lo, hi)
  elseif o.morph then o.morph = false o.dirty = o.info ~= nil end
end

function lfo.limits_changed()
  lfo.limits_gen = lfo.limits_gen + 1
  for i = 1, N do local o = lfo[i] if o.info and o.info.spec.user then o.dirty = true end end
end

local act, count, paused, met, going = {}, 0, false, nil, false
local sized, dense = {}, false
local by_param, stale = {}, true

local function run_state()
  local want = count > 0 and not paused
  if not met or want == going then return end
  going = want
  if want then met:start() else pcall(met.stop, met) end
end

function lfo.rebuild()
  local n = 0
  sized[1], sized[2], dense = false, false, false
  for pass = 1, 2 do
    for i = 1, N do
      local o = lfo[i]
      if o.on and o.info and (o.sync ~= nil) == (pass == 2) then
        local k = o.info.spec.kind
        if k == SIZE then sized[o.track] = true elseif k == DENSITY then dense = true end
        n = n + 1
        act[n] = o
      end
    end
  end
  for i = n + 1, #act do act[i] = nil end
  count, stale = n, true
  run_state()
end

function lfo.map()
  if stale then
    U.clear(by_param)
    for i = 1, N do local o = lfo[i] if o.on and o.info then by_param[o.info.id] = i end end
    stale = false
  end
  return by_param
end
function lfo.find(id) return (stale and lfo.map() or by_param)[id] end

local function windowed(lo, cap, offset, mod, dn, half)
  local wh, en = (cap - lo) * 0.5, mod - offset
  if dn > 1 then en, dn = en / dn, 1 end
  local r, c = dn * wh, (offset + 1) * half + lo
  if c < lo + r then c = lo + r elseif c > cap - r then c = cap - r end
  local v = c + en * wh
  return v > cap and cap or v
end

local depth_scale, scale_obj = 1, nil
function lfo.set_depth_scale(v) depth_scale = v end

local function walk(o)
  local f = clamp(o.freq, 0.01, 10)
  if o.rate ~= f then
    local sc, loss = f < 1 and f or 1, clamp(0.15 * f, 0.002, 1)
    if o.sc then o.vel = o.vel * sc / o.sc end
    o.rate, o.sc, o.damp, o.noise, o.spring = f, sc, 1 - loss, 0.5 * sqrt(loss) * sc, clamp(0.2 * f, 0.002, 1)
  end
  local vel = o.vel * o.damp + (random() - 0.5) * o.noise
  local v = o.walk + vel
  if v > 0.75 then vel = vel - (v - 0.75) * o.spring elseif v < -0.75 then vel = vel - (v + 0.75) * o.spring end
  o.vel = vel
  o.walk = v < -1 and -1 or v > 1 and 1 or v
  o.prev = o.prev + (o.walk - o.prev) * o.spring
end

local function tick()
  if paused or count == 0 then return end
  local clocksync, arp = T.clocksync, T.arp
  local synced, scale = dense and clocksync.synced()
  local cap1 = sized[1] and arp.max_size(1) or HUGE
  local cap2 = sized[2] and arp.max_size(2) or HUGE
  for n = 1, count do
    local o = act[n]
    local spec = o.info.spec
    local kind, was = spec.kind, o.phase
    local phase = was + o.freq * DT
    if phase >= 1 then phase = phase % 1 end
    o.phase = phase
    if o.dirty then bounds(o, lfo.range(o.info.id)) end
    local lo, hi, src = o.lo, o.hi, o.sync and lfo[o.sync]
    if src and (not src.on or src.sync) then src = nil end
    if src and o.shape == 4 then o.walk, o.vel, o.prev = src.walk, src.vel, o.invert and -src.prev or src.prev end
    local v
    if src and src.last and kind ~= VOLUME and not (kind == DENSITY and synced) then
      v = o.invert and -src.last or src.last
      v = v < lo and lo or v > hi and hi or v
    else
      local shape, slope = o.shape
      if shape == 4 then
        if not src then walk(o) end
        slope = o.prev
      elseif shape == 1 then slope = sin(phase * TAU)
      elseif shape == 3 then slope = phase < 0.5 and 1 or -1
      else
        if phase < was then o.prev = random() * 2 - 1 end
        slope = o.prev
      end
      local offset, dn = o.offset, o.depth * (spec.fixed and 0.01 or depth_scale * 0.01)
      local mod = slope * dn + offset
      if kind == DENSITY and synced then
        clocksync.set_norm(o.track, clamp((mod + 1) * 0.5, 0, 1))
      else
        local cap = kind == SIZE and (o.track == 1 and cap1 or cap2) or HUGE
        if kind == SIZE and cap < hi then
          v = windowed(lo, cap + (hi - cap) * (1 - (dn * 4 > 1 and 1 or dn * 4)), offset, mod, dn, o.half)
        elseif kind == FILTER and o.ratio > 1 then
          v = lo * o.ratio ^ clamp(windowed(0, 1, offset, mod, dn, 0.5), 0, 1)
        else
          v = (mod + 1) * o.half + lo
        end
        v = v < lo and lo or v > hi and hi or v
        if kind == VOLUME and offset <= -0.9875 then v = -70
        elseif kind == PITCH then
          scale = scale or (scale_obj or obj("pitch_quantize_scale")):string()
          v = clamp(S.quantize(v, scale), lo, hi)
        end
        local l = o.last
        if l then
          local r = spec.ratio
          if r then if l > 0 and v / l < 1 + r and v / l > 1 / (1 + r) then v = nil end
          else
            local d, b = v - l, (hi - lo) * (spec.band or 0.01)
            if b > 0 and d < b and d > -b then v = nil end
          end
        end
      end
    end
    if v and v ~= o.last then o.last = v o.p:set(v) end
  end
end

function lfo.set_pause(p) paused = p run_state() end

local shapes, sine_src = {}, {}
function lfo.set_sine(on, src)
  sine_src[src] = on or nil
  on = next(sine_src) ~= nil
  if on == lfo.sine_all then return end
  lfo.sine_all = on
  if on then
    for i = 1, N do if lfo[i].on then shapes[i] = lfo[i].shape set(K.shape[i], 1) end end
  else
    for i, s in pairs(shapes) do set(K.shape[i], s) end
    shapes = {}
  end
end

local function unlink(i) lfo[i].sync, lfo[i].invert = nil, false end
lfo.unlink = unlink
function lfo.link(i, src, is_pan)
  local o, s = lfo[i], lfo[src]
  o.sync, o.invert, o.walk, o.vel = src, is_pan, s.walk, s.vel
  o.prev = is_pan and -s.prev or s.prev
end

function lfo.off(i) set(K.lfo[i], 1) end
local function drop(i) lfo.off(i) set(K.target[i], 1) unlink(i) end

lfo.KEEP = {volume = true}
function lfo.clear(track, name, keep)
  for i = 1, N do
    local t = TGT[lfo.targets[get(K.target[i])]]
    if t and (not track or t.track == track) and (not name or t.name == name) and not (keep and keep[t.name]) and not locked(t.track, t.name) then drop(i) end
  end
  if not track and not name then
    local p1, p2 = U.pans(T.loaded(1) and T.loaded(2))
    set("1pan", p1) set("2pan", p2)
  end
end

local function seekable(track) return (get(track .. "granular_gain") or 100) >= 100 and not T.clocksync.repeating() end

function lfo.write(i, target, shape, freq, depth, offset, state)
  set(K.target[i], target) set(K.shape[i], shape) set(K.freq[i], freq)
  set(K.depth[i], depth) set(K.offset[i], offset) set(K.lfo[i], state)
end

function lfo.read(i, t)
  t = t or {}
  t.state, t.target, t.shape = get(K.lfo[i]), get(K.target[i]), get(K.shape[i])
  t.freq, t.depth, t.offset = get(K.freq[i]), get(K.depth[i]), get(K.offset[i])
  return t
end

function lfo.restore(i, d) lfo.write(i, d.target, d.shape, d.freq, d.depth, d.offset, d.state) end

local function assign(i, id)
  local t = TGT[id]
  if lfo.find(id) or (t.name == "seek" and not seekable(t.track)) then return false end
  local s = t.spec
  local lo, hi = lfo.range(id)
  local nl, nh = lfo.range(id, true)
  local off = t.name == "pan" and 0 or t.name == "seek" and random() - 0.5 or lfo.to_norm(id, nl, nh, get(id) or nl) * 2 - 1
  local depth = random(s.depth[1], s.depth[2])
  local center = lfo.from_norm(id, nl, nh, clamp((off + 1) * 0.5, depth * 0.005, 1 - depth * 0.005))
  off = lfo.to_norm(id, lo, hi, center) * 2 - 1
  local span = s.log and log(nh / nl) / log(hi / lo) or hi > lo and (nh - nl) / (hi - lo) or 1
  if t.name == "density" and T.clocksync.synced() then off = T.clocksync.norm(t.track) * 2 - 1 end
  local o = lfo[i]
  unlink(i)
  lfo.write(i, lfo.index[id], (s.sine or lfo.sine_all) and 1 or 4, random(s.freq[1] * 100 // 1, s.freq[2] * 100 // 1) / 100, depth * span, off, 2)
  o.phase, o.walk, o.vel = random(), (random() - 0.5) * 1.5, 0
  o.prev = o.walk
  return true
end

local function twin(i, src)
  local o, s = lfo[i], lfo[src]
  local is_pan = s.info.name == "pan"
  lfo.link(i, src, is_pan)
  o.phase = is_pan and (s.phase + 0.5) % 1 or s.phase
  set(K.offset[i], is_pan and -s.offset or s.offset)
  set(K.freq[i], get(K.freq[src])) set(K.shape[i], s.shape) set(K.depth[i], s.depth)
  lfo.rebuild()
end

local function free()
  local t = {}
  for i = 1, N do if not lfo[i].on then t[#t + 1] = i end end
  return t
end

function lfo.assign_row(name)
  if name == "eq" then name = "eq_tilt" end
  if not SPEC[name] or (name == "seek" and T.clocksync.repeating()) then return end
  lfo.clear(1, name) lfo.clear(2, name)
  local slots, first = free(), nil
  for t = 1, 2 do
    if not locked(t, name) and slots[1] then
      local i = table.remove(slots, 1)
      if assign(i, t .. name) then
        if first and get("symmetry") == 1 then twin(i, first) end
        first = i
      end
    end
  end
end

function lfo.randomize(track)
  local sym = get("symmetry") == 1
  for i = 1, N do
    local t = TGT[lfo.targets[get(K.target[i])]]
    if t and not lfo.KEEP[t.name] and (sym or t.track == track) and not locked(t.track, t.name) then drop(i) end
  end
  local pool = {}
  for id, t in pairs(TGT) do
    if (sym or t.track == track) and t.name ~= "volume" and not locked(t.track, t.name) and random() < t.spec.chance then pool[#pool + 1] = id end
  end
  local slots, done = free(), {}
  while #pool > 0 and #slots > 0 do
    local id = table.remove(pool, random(#pool))
    if not done[id] then
      local i = table.remove(slots, random(#slots))
      if not assign(i, id) then slots[#slots + 1] = i
      elseif sym and #slots > 0 then
        local m = U.mirror(id)
        local j = table.remove(slots, random(#slots))
        if assign(j, m) then twin(j, i) else slots[#slots + 1] = j end
        done[m] = true
      end
      done[id] = true
    end
  end
end

function lfo.symmetry(on)
  local map = lfo.map()
  for i = 1, N do unlink(i) end
  if on then
    for id, i in pairs(map) do
      local t = TGT[id]
      local j = t.track == 1 and t.name ~= "volume" and map["2" .. t.name]
      if j then lfo.link(j, i, t.name == "pan") end
    end
  end
  lfo.rebuild()
end

function lfo.copy_voice(from, to, params_first)
  local sym, slots = get("symmetry") == 1, {}
  for i = 1, N do
    local t = TGT[lfo.targets[get(K.target[i])]]
    if t and t.track == to then lfo.off(i) unlink(i) end
    local s = lfo[i].sync and lfo[lfo[i].sync]
    if s and s.track == to then unlink(i) end
  end
  params_first()
  slots = free()
  for i = 1, N do
    local o = lfo[i]
    if o.on and o.info and o.track == from and slots[1] then
      local j = table.remove(slots, 1)
      local d, is_pan, name = lfo.read(i), o.info.name == "pan", o.info.name
      lfo.write(j, lfo.index[to .. name], d.shape, d.freq, d.depth, is_pan and -d.offset or d.offset, 2)
      lfo[j].phase = is_pan and (o.phase + 0.5) % 1 or o.phase
      if sym and name ~= "volume" then lfo.link(j, i, is_pan) else unlink(j) end
    end
  end
  lfo.rebuild()
end

local hz
function lfo.refresh_freq(i) lfo[i].freq = (hz and hz[lfo[i].track] or get(K.freq[i]) or 0.05) * (get("global_lfo_freq_scale") or 1) end
function lfo.set_clock(h1, h2)
  hz = h1 and {h1, h2 or h1} or nil
  for i = 1, N do lfo.refresh_freq(i) end
end

function lfo.reset_phases() for i = 1, count do act[i].phase, act[i].last = 0, nil end end
function lfo.snapshot()
  local s = {}
  for i = 1, N do local o = lfo[i] s[i] = {o.phase, o.walk, o.vel, o.prev} end
  return s
end
function lfo.recall(s)
  if type(s) ~= "table" then return end
  for i = 1, N do
    local o, d = lfo[i], s[i]
    if type(d) == "table" then o.phase, o.walk, o.vel, o.prev = d[1] or 0, d[2] or 0, d[3] or 0, d[4] or 0 end
  end
end

function lfo.add_params()
  for i = 1, N do
    local o = lfo[i]
    params:add_separator("LFO " .. i)
    params:add_option(K.lfo[i], i .. " LFO", {"OFF", "ON"}, 1)
    params:set_action(K.lfo[i], function(v) o.on, o.last = v == 2, nil lfo.slots_gen = lfo.slots_gen + 1 lfo.rebuild() end)
    params:add_option(K.target[i], i .. " target", lfo.targets, 1)
    params:set_action(K.target[i], function(v)
      local t = TGT[lfo.targets[v]]
      o.info, o.last, o.morph = t, nil, false
      if t then o.track, o.p, o.dirty = t.track, obj(t.id), true end
      lfo.slots_gen = lfo.slots_gen + 1
      if hz then lfo.refresh_freq(i) end
      lfo.rebuild()
    end)
    params:add_option(K.shape[i], i .. " shape", SHAPES, 4)
    params:set_action(K.shape[i], function(v) o.shape, o.last = v, nil end)
    params:add_number(K.depth[i], i .. " depth", 0, 100, 50)
    params:set_action(K.depth[i], function(v) o.depth = v end)
    params:add_control(K.offset[i], i .. " offset", controlspec.new(-0.99, 0.99, "lin", 0.001, 0, ""))
    params:set_action(K.offset[i], function(v) o.offset = v end)
    params:add_control(K.freq[i], i .. " freq", controlspec.new(0.01, 10, "lin", 0.001, 0.1, ""))
    params:set_action(K.freq[i], function() lfo.refresh_freq(i) end)
  end
  met = metro.init(tick, DT, -1)
end

function lfo.cleanup()
  if met then pcall(met.stop, met) met.event, met, going = nil, nil, false end
end

return lfo
