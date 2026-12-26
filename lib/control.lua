local T = twins
local U, S, lfo, sync, morph = T.utils, T.scales, T.lfo, T.clocksync, T.morph
local get, set, obj, rnd, clamp, abs, min, max, floor, random = U.get, U.set, U.obj, U.rnd, util.clamp, math.abs, math.min, math.max, math.floor, math.random
local K = lfo.keys
local C = {}
local MODES = {"spread", "pitch", "density", "size", "jitter", "lpf", "eq", "pan", "speed", "seek"}
local STEP = {speed = 1, seek = 1, pan = 5, cutoff = 1, hpf = 1, jitter = 2, size = 2, density = 2, pitch = 1, spread = 2, eq_tilt = 2}
local SIZE, DENS, PITCH = {20, 4999}, {0.1, 50}, {-48, 48}
local VOL, LOW, HIGH = {"1volume", "2volume"}, lfo.range("1volume")
local HALF = (HIGH - LOW) * 0.5
local down, gesture, glide = {false, false, false}, nil, {metro.init(), metro.init()}
local base = {{}, {}}

local function name()
  if T.mode == "lpf" then return T.filter == "lpf" and "cutoff" or "hpf" end
  return T.mode == "eq" and "eq_tilt" or T.mode
end
C.name = name
local function lim(v, r) return clamp(v, r[1], r[2]) end
local function sym() return get("symmetry") == 1 end
local function linked() return get("global_pitch_size_density_link") == 1 end
local function scale() return obj("pitch_quantize_scale"):string() end
local function voices(v) if sym() then return 1, 2 end return v, v end
function C.stop() U.stop(glide[1]) U.stop(glide[2]) end

local function center(i, off)
  local d = get(K.depth[i]) * 0.01
  off = clamp(off, d - 1, 1 - d)
  set(K.offset[i], off)
  lfo[i].offset = off
end

local function put(id, v)
  local i = lfo.find(id)
  if not i then set(id, v) return end
  local lo, hi = lfo.range(id)
  if hi > lo then center(i, lfo.to_norm(id, lo, hi, clamp(v, lo, hi)) * 2 - 1) end
end

local function middle(i, id)
  local lo, hi = lfo.range(id)
  return lfo.from_norm(id, lo, hi, (lfo[i].offset + 1) * 0.5)
end

local function stop_lfo(v, k)
  local a, b = voices(v)
  for t = a, b do
    local i = lfo.find(t .. k)
    if i then lfo.off(i) end
  end
end

local saved_at, timer, late = 0, nil, false
local function commit() if late then late = false morph.commit() end end
local function touch()
  late = true
  timer = timer or metro.init(commit, 0.25, 1)
  timer:stop()
  timer:start()
end

function C.link_base(v)
  local b, d = base[v], sync.density(v) or get(v .. "density")
  b.pitch, b.size, b.density = get(v .. "pitch"), get(v .. "size"), d
  b.product = b.size * d
  return b
end
local function link(v) return base[v].product and base[v] or C.link_base(v) end

local quiet, sent = false, {}
function T.synced_density(v, hz)
  engine.density(v, hz)
  local was = sent[v]
  sent[v] = hz
  if not linked() then return end
  local b = link(v)
  if not (quiet or was == hz or lfo.find(v .. "density")) then
    b.size = lim(b.product / hz, SIZE)
    put(v .. "size", b.size)
  end
  b.density = hz
end

local function turn_linked(v, k, d)
  local b, synced = link(v), sync.synced()
  local pitch, size, dens = b.pitch, b.size, b.density
  if k == "density" then
    dens = lim(dens + d * 0.05, DENS)
    size = lim(b.product / dens, SIZE)
    if size == SIZE[1] or size == SIZE[2] then dens = lim(b.product / size, DENS) end
  else
    local oct = 0
    if k == "pitch" then
      pitch = lim(S.step(pitch, scale(), d > 0 and 1 or -1), PITCH)
      if scale() == "OFF" then pitch = lim(b.pitch + d, PITCH) end
      oct = (pitch - b.pitch) / 12
      size = lim(size * 2 ^ -oct, SIZE)
    else size = lim(size + d * 5, SIZE) end
    if synced then
      local n = sync.nearest(lim(b.product / size, DENS))
      local i = lfo.find(v .. "density")
      quiet = true
      if n and i then center(i, sync.norm_of(n) * 2 - 1) elseif n then sync.set_index(v, n) end
      quiet = false
      dens = sync.density(v)
    elseif k == "pitch" then dens = lim(dens * 2 ^ oct, DENS)
    else
      dens = lim(b.product / size, DENS)
      if dens == DENS[1] or dens == DENS[2] then size = lim(b.product / dens, SIZE) end
    end
  end
  put(v .. "size", size)
  if not synced then put(v .. "density", dens) end
  put(v .. "pitch", pitch)
  b.pitch, b.size, b.density = pitch, size, dens
  if not synced then b.product = size * dens end
end

function C.play_pitch(v, p)
  p = S.quantize(lim(p, PITCH), scale())
  if linked() then
    local b = link(v)
    local r = 2 ^ ((p - b.pitch) / 12)
    put(v .. "size", lim(b.size / r, SIZE))
    put(v .. "density", lim(b.density * r, DENS))
  end
  put(v .. "pitch", p)
end

local function turn_seek(v, d)
  local follow = get("lfo_manual") == 2
  if not follow then stop_lfo(v, "seek") end
  local a, b = voices(v)
  for t = a, b do
    local id = t .. "seek"
    local i = follow and lfo.find(id)
    if i then put(id, middle(i, id) + d)
    else
      local p = (floor(T.pos[t] * 100 + 0.5) + d) % 100
      T.pos[t] = p * 0.01
      set(id, p, true)
      engine.seek(t, p * 0.01)
    end
  end
end

local function turn(v, k, d)
  local a, b = voices(v)
  local follow, s = get("lfo_manual") == 2, k == "pitch" and scale() or "OFF"
  if not follow then stop_lfo(v, k) end
  for t = a, b do
    local id = t .. k
    local i = follow and lfo.find(id)
    local cur = i and middle(i, id) or get(id)
    if s ~= "OFF" then put(id, lim(S.step(S.quantize(cur, s), s, d), PITCH))
    elseif i then
      local p = obj(id)
      put(id, p:map_value(clamp(p:unmap_value(cur) + d * p:get_delta(), 0, 1)))
    else params:delta(id, d) end
    if k == "size" and d < 0 and get(id) > T.arp.max_size(t) then set(id, T.arp.max_size(t)) end
  end
end

local function turn_density(v, d)
  if get("lfo_manual") ~= 2 then
    stop_lfo(v, "density")
    sync.step(v, d, sym())
    return
  end
  local a, b = voices(v)
  for t = a, b do
    local i = lfo.find(t .. "density")
    if i then center(i, lfo[i].offset + d * (sync.norm_of(12) - sync.norm_of(11)) * 2) else sync.step(t, d) end
  end
end

local function change(v, d)
  local k = name()
  if k == "density" and sync.synced() then return turn_density(v, d) end
  d = d * STEP[k]
  if linked() and (k == "pitch" or k == "size" or k == "density") then
    local a, b = voices(v)
    for t = a, b do turn_linked(t, k, d) end
  elseif k == "seek" then turn_seek(v, d)
  else turn(v, k, d) end
end

local function level(v)
  local i = lfo.find(VOL[v])
  return i and (get(K.offset[i]) + 1) * HALF + LOW or get(VOL[v]), i
end
local function nudge(v, d)
  local i = lfo.find(VOL[v])
  if i then params:delta(K.offset[i], d * 1.5) else params:delta(VOL[v], d * 3) end
end

local function master(d, cross)
  if cross then
    nudge(1, d)
    nudge(2, -d)
    T.vol_diff = level(1) - level(2)
    return
  end
  local a, i = level(1)
  local b, j = level(2)
  if a > (i and -69.5 or -70) and b > (j and -69.5 or -70) then T.vol_diff = a - b end
  local diff = T.vol_diff or 0
  local lead = diff < 0 and 2 or 1
  nudge(lead, d)
  local db = clamp(level(lead) - abs(diff), LOW, HIGH)
  local f = lfo.find(VOL[3 - lead])
  if f then set(K.offset[f], clamp((db - LOW) / HALF - 1, -0.99, 0.99)) else set(VOL[3 - lead], db) end
end

local function slot(v, k, create, src)
  local id = v .. k
  local i = lfo.find(id)
  if i then return i end
  local lo, hi = lfo.range(id)
  if not lo or hi <= lo then return nil end
  for n = 1, 16 do
    if get(K.lfo[n]) == 1 and (create or lfo.targets[get(K.target[n])] == id) then
      if not create then return n end
      local off = (k == "density" and sync.synced() and sync.norm(v) or lfo.to_norm(id, lo, hi, get(id))) * 2 - 1
      local sine = k == "volume" or sync.synced()
      lfo.unlink(n)
      lfo.write(n, lfo.index[id], src and get(K.shape[src]) or sine and 1 or 4, src and get(K.freq[src]) or rnd(0.1, 0.7), 0.01, off, 2)
      if src then
        lfo[n].phase = lfo[src].phase
        if k ~= "volume" then lfo.link(n, src, k == "pan") lfo.rebuild() end
      end
      return n
    end
  end
end

local function lfo_rate(i, d)
  local f = get(K.freq[i])
  set(K.freq[i], clamp(f + max(f * 0.06, 0.001) * (d > 0 and 1 or -1), 0.01, 10))
end

local function lfo_depth(i, d)
  local id, cur = lfo.targets[get(K.target[i])], get(K.depth[i])
  local lo, hi = lfo.range(id)
  local a, b = lfo.range(id, true)
  local to = cur + 0.75 * (hi > lo and (b - a) / (hi - lo) or 1) * d
  if to <= 0 then lfo.off(i) return end
  set(K.depth[i], to)
  center(i, cur == 0 and lfo.to_norm(id, lo, hi, get(id)) * 2 - 1 or get(K.offset[i]))
  if cur == 0 then set(K.lfo[i], 2) end
end

local function lfo_offset(i, d)
  local id = lfo.targets[get(K.target[i])]
  center(i, get(K.offset[i]) + d * ((id:find("size") or id:find("density")) and 0.004 or 0.008))
end

local ADJUST = {lfo_rate, lfo_depth, lfo_offset}
local function turn_lfo(v, k, n, d)
  local i
  if n == 1 and sync.synced() then sync.step_lfo(v, d, sym())
  else
    i = slot(v, k, n == 2)
    if i then
      ADJUST[n](i, d)
      local j = sym() and slot(3 - v, k, n == 2, i)
      if j then ADJUST[n](j, (n == 3 and k == "pan") and -d or d) end
    end
  end
  T.hint = {t = util.time(), n = n, i = i, v = v}
end

function C.hint(now)
  local h = T.hint
  if not h or now - h.t > 1.5 then T.hint = nil return nil end
  if h.n == 1 and sync.synced() then return "~" .. params:string(h.v == 2 and "clock_lfo_div2" or "clock_lfo_div") end
  local i = h.i
  if not i or get(K.lfo[i]) ~= 2 then return "LFO OFF" end
  if h.n == 1 then return string.format(lfo[i].freq < 10 and "~%.2fhz" or "~%.1fhz", lfo[i].freq) end
  if h.n == 2 then return "dep " .. floor(get(K.depth[i]) + 0.5) end
  return string.format("ofs %+d", floor(get(K.offset[i]) * 100 + 0.5))
end

local FX = {{"reverb_mix", "reverb"}, {"delay_mix", "delay"}, {"shimmer_mix1", "shimmer"}}

function C.enc(n, d)
  if gesture then gesture.done = true end
  local k1, k2, k3 = down[1], down[2], down[3]
  if k2 and k3 then
    if k1 then return end
    local id = FX[n][1]
    params:delta(id, d)
    T.ui.popup(FX[n][2] .. ": " .. (n == 1 and get(id) > -40 and floor(get(id) + 0.5) .. " dB" or get(id) <= 0 and "OFF" or floor(get(id) + 0.5) .. "%"))
  elseif k2 or k3 then
    local v = k2 and 1 or 2
    turn_lfo(v, k1 and "volume" or name(), n, d)
    if k1 then
      T.ui.popup(v .. " vol " .. C.hint(util.time()))
      T.hint = nil
    end
  elseif n == 1 then
    if morph.amount == 0 or morph.amount == 100 then
      local now = util.time()
      if now - saved_at > 0.25 then morph.autosave() end
      saved_at = now
    end
    if k1 and morph.on then set("morph_amount", clamp(morph.amount + d * 3, 0, 100)) return end
    master(d, k1)
    if morph.amount == 0 or morph.amount == 100 then return end
  else
    U.stop(glide[n - 1])
    if k1 then
      nudge(n - 1, d)
      T.vol_diff = level(1) - level(2)
    else change(n - 1, d) end
  end
  touch()
end

local function random_pitch(v)
  local cur, from = get(v .. "pitch"), get(3 - v .. "pitch")
  local lo, hi = max(get(v .. "min_pitch"), cur - 48), min(get(v .. "max_pitch"), cur + 48)
  if lo >= hi then return end
  local iv = S.intervals(scale()) or S.intervals("major")
  local pool, wide = {}, {}
  for o = -2, 2 do
    for i = 1, #iv do
      local d = o * 12 + iv[i]
      if from + d >= lo and from + d <= hi then
        local w = d == 0 and 2 or iv[i] == 0 and 3 or i >= 3 and i <= 6 and 2 or 1
        if abs(d) <= 12 then for _ = 1, iv[i] < 12 and w or 0 do pool[#pool + 1] = d end
        elseif abs(d) <= 24 then wide[#wide + 1] = d end
      end
    end
  end
  if #pool == 0 then pool = wide end
  if #pool == 0 then return end
  local p = from + pool[random(#pool)]
  if T.amt < 1 then p = cur + (p - cur) * T.amt end
  p = S.quantize(p, scale())
  local a, b = voices(v)
  for t = a, b do set(t .. "pitch", p) end
end

local AREA = {speed = "motion", seek = "motion", jitter = "texture", size = "texture", density = "texture", spread = "texture"}
local function lucky() return T.amt >= 1 or random() < T.amt end

local function randomize(v)
  local m, both, goal = glide[v], sym(), {}
  U.stop(m)
  if U.rolls("tune") and not U.locked(v, "pitch") then random_pitch(v) end
  for _, k in ipairs({"speed", "jitter", "size", "density", "spread", "seek"}) do
    local lo, hi = get(v .. "min_" .. k), get(v .. "max_" .. k)
    if U.rolls(AREA[k]) and not U.locked(v, k) and (k == "seek" or not lfo.find(v .. k)) then
      if k == "density" and sync.synced() then if lucky() then sync.randomize(v, both) end
      elseif lo < hi or k == "seek" then
        local x = k == "jitter" and random() < 0.75 and rnd(0, min(500, hi)) or rnd(lo, hi)
        if T.amt < 1 then x = get(v .. k) + (x - get(v .. k)) * T.amt end
        local a, b = voices(v)
        for t = a, b do
          if k == "seek" then T.pos[t] = x * 0.01 set(t .. k, x) else goal[t .. k] = x end
        end
      end
    end
  end
  if sync.synced() and U.rolls("lfo") and lucky() then sync.randomize_lfo(v, both) end
  if next(goal) then
    m.time, m.count = 1 / 30, -1
    m.event = function(n)
      local f, done = min(n / T.steps, 1), true
      for id, x in pairs(goal) do
        local new = get(id) + (x - get(id)) * f
        set(id, new)
        done = done and abs(new - x) < 0.01
      end
      if done or f >= 1 then
        U.stop(m)
        if linked() then for t = both and 1 or v, both and 2 or v do C.link_base(t) end end
      end
    end
    U.start(m)
  end
  if morph.amount > 0 and morph.amount < 100 then morph.commit() end
end

local function shuffle(v)
  T.undo.checkpoint()
  if U.rolls("lfo") and lucky() then
    lfo.clear(v, nil, lfo.KEEP)
    lfo.randomize(v)
  end
  randomize(v)
  T.rand.all(v)
  T.rand.recenter()
  T.autopan()
  T.flash[v] = 1
end
C.shuffle = shuffle

local RANGE = {speed = {-1.791, 1.791}, jitter = {99.95, 1899.05}, size = {172.45, 576.55}, density = {2.545, 46.555}}
local job = metro.init()

function C.macro(k)
  T.undo.checkpoint()
  U.stop(job)
  local jobs = {}
  for v = 1, 2 do
    for p, r in pairs(RANGE) do
      if not U.locked(v, p) then
        local id = v .. p
        local lo, hi = lfo.range(id)
        local x = get(id) * k
        x = k > 1 and min(x, r[2], hi) or max(x, r[1], lo)
        jobs[#jobs + 1] = {id = id, x = x, i = hi > lo and lfo.find(id), lo = lo, hi = hi}
      end
    end
  end
  job.time, job.count = 1 / 30, -1
  job.event = function(n)
    local f, done = min(n / T.steps, 1), true
    for _, j in ipairs(jobs) do
      local v = get(j.id) + (j.x - get(j.id)) * f
      if j.i then
        local w = j.hi - j.lo
        local d, off = min(0.15, min(v - j.lo, j.hi - v) * 2 / w) * 100, (v - j.lo) / w * 2 - 1
        set(K.offset[j.i], get(K.offset[j.i]) + (off - get(K.offset[j.i])) * f)
        set(K.depth[j.i], get(K.depth[j.i]) + (d - get(K.depth[j.i])) * f)
      end
      set(j.id, v)
      done = done and abs(v - j.x) < 0.01
    end
    if done or f >= 1 then U.stop(job) end
  end
  U.start(job)
end

local taps = {}
function C.tap()
  local now, n = util.time(), #taps
  if n > 0 and now - taps[n] > 2 then taps, n = {}, 0 end
  if n == 3 then table.remove(taps, 1) n = 2 end
  taps[n + 1] = now
  if n > 0 then set("delay_time", clamp((now - taps[1]) / n, 0.02, 5)) end
end

local function flip(id, label, on, sub)
  local now = get(id) ~= on
  set(id, now and on or on == 2 and 1 or 0)
  T.ui.popup(label .. (now and " ON" or " OFF"), now and sub and sub() or nil)
end

local function navigate(d)
  for i, m in ipairs(MODES) do if m == T.mode then T.mode = MODES[(i - 1 + d) % #MODES + 1] return end end
end

local function lock()
  if T.mode == "eq" then set("lock_eq", 3 - get("lock_eq")) return end
  local a, b = "1lock_" .. name(), "2lock_" .. name()
  local to = (get(a) == 2 or get(b) == 2) and 1 or 2
  set(a, to) set(b, to)
end

local COMBO = {
  [1] = {nil, function() flip("scene_mode", "MORPH", 2) end},
  [2] = {function() navigate(1) end, function() flip("global_pitch_size_density_link", "LINKED", 1) end},
  [4] = {function() navigate(-1) end, function() flip("symmetry", "SYMMETRY", 1) end},
  [3] = {function() shuffle(1) end, function() flip("clock_sync", "CLOCK SYNC", 2, function() return floor(clock.get_tempo() + 0.5) .. " BPM" end) end},
  [5] = {function() shuffle(2) end, function() flip("arp_on", "ARP", 2) end},
  [6] = {lock, function()
    if T.mode == "lpf" then
      T.filter = T.filter == "lpf" and "hpf" or "lpf"
      T.ui.popup(T.filter:upper())
    else
      T.undo.checkpoint()
      lfo.assign_row(T.mode)
      T.ui.popup("RANDOM LFO")
    end
  end},
  [7] = {function() T.undo.undo() end, function() set("arp_randomize", 1) T.ui.popup("RANDOM ARP") end}}

local function combo() return (down[1] and 1 or 0) + (down[2] and 2 or 0) + (down[3] and 4 or 0) end

function C.hold(now)
  local g = gesture
  if g and not g.done and now - g.t >= 1 then
    g.done = true
    COMBO[g.id][2]()
  end
end

function C.key(n, z)
  local now = util.time()
  down[n] = z == 1
  if z == 1 then
    commit()
    gesture = {id = combo(), t = now}
    return
  end
  local g = gesture
  if g and not g.done and COMBO[g.id][1] then COMBO[g.id][1]() end
  gesture = combo() > 0 and {id = combo(), t = g and g.t or now, done = true} or nil
end

function C.cleanup()
  C.stop()
  U.stop(job)
  commit()
  if timer then timer:stop() end
end

return C
