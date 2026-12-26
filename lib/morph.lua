local T = twins
local U, S, lfo = T.utils, T.scales, T.lfo
local get, set, obj, clamp, abs, min = U.get, U.set, U.obj, util.clamp, math.abs, math.min
local M = {amount = 0, on = false, scenes = {{}, {}}, temp = {}, pending = false}

M.voice = {}
for k in ([[speed pitch jitter size density spread pan seek cutoff hpf lpf_gain granular_gain subharmonics_3 subharmonics_2 subharmonics_1
overtones_1 overtones_2 smoothbass ratcheting_prob size_variation amp_randomize direction_mod density_mod_amt pitch_random_scale_type
pitch_random_prob pitch_mode probability eq_low_gain eq_mid_gain eq_high_gain eq_tilt env_select volume slices glide]]):gmatch("%S+") do M.voice[#M.voice + 1] = k end

local GLOBAL = [[delay_mix delay_time delay_feedback delay_lowpass delay_highpass wiggle_depth wiggle_rate stereo reverb_mix rv_predelay
rv_lffc rv_lowtime rv_midtime rv_hfdamp rev_decay rev_damp rev_pre rev_mdepth rev_mrate rev_shim rev_pos rev_size rev_series delay_ratio tape_mix
tp_in tp_tilt tp_shape tp_flut tp_speed tp_bias tp_bump tp_freq tp_out
sine_drive_wet wobble_mix wobble_amp wobble_rpm flutter_amp flutter_freq flutter_var chew_depth chew_freq chew_variance lossdegrade_mix
Width dimension_mix haas rspeed monobass_mix bitcrush_mix bitcrush_rate bitcrush_bits evolution evolution_range evolution_rate
global_lfo_freq_scale global_lfo_depth_scale pitch_quantize_scale pitch_lag shimmer_mix1 shimmer_oct1 pitchv1 lowpass1 hipass1 fbDelay1
fb1 glitch_ratio glitch_mix glitch_min_length glitch_max_length glitch_reverse glitch_pitch glitch_gate glitch_decay sine_lfos
shimmer_mod1 bitcrush_mod clock_lfo_div clock_lfo_div2 clock_sync_delay_div clock_reseek_div resonator_mix resonator_decay
resonator_root resonator_tone wavefold_mix wavefold_drive wavefold_sym ringmod_mix ringmod_rate ringmod_sweep delay_duck
analogdrive_mix analogdrive_drive analogdrive_tone analogdrive_mode analogdrive_mod stchorus_mix spiral_mix spiral_div spiral_feedback
spiral_rise spiral_glide spiral_span spiral_tone spiral_spin genloss_mix fuzz_mix fuzz_octave fuzz_gain fuzz_tone fuzz_bias fuzz_up sub_mix super_mix sub_detune
reel_mix ott_mix bass_mix bass_range bass_punch bass_growl bass_length bass_glide max_high max_low vibe_mix vibe_drift halo_mix halo_time halo_fb halo_depth halo_rate halo_sat halo_tone halo_lowcut clock_sync_halo_div
prism_mix prism_tone prism_color prism_crisp prism_motion prism_ring
ws_mix ws_size ws_repeat ws_shuffle ws_flip ws_pitch ws_skip ws_melt ws_grit spec_mix spec_blur spec_thin spec_scatter
remap_mix remap_stretch remap_center]]

local DIV = {"1density_div", "2density_div"}
local items, item_of = {}, {}
local moving, slots, dirty = {}, {}, true
local last, stamp, pass, seen, limits = 0, 0, 0, -1, -1

local function build()
  local function add(id)
    local o = obj(id)
    if not o then return end
    local c = o.controlspec
    local it = {id = id, o = o, eps = c and (c.step or 0) == 0 and abs(c.maxval - c.minval) * 5e-4 or 0, pitch = id == "1pitch" or id == "2pitch", pass = -1}
    items[#items + 1], item_of[id] = it, it
  end
  for v = 1, 2 do for _, k in ipairs(M.voice) do add(v .. k) end end
  for id in GLOBAL:gmatch("%S+") do add(id) end
end

function M.store(s)
  if #items == 0 then build() end
  local t = {lfo_data = {}}
  for i = 1, #items do t[items[i].id] = items[i].o:get() end
  for v = 1, 2 do t[DIV[v]] = T.clocksync.index(v) end
  for i = 1, 16 do
    local d = lfo.read(i)
    t.lfo_data[i] = d.state == 2 and {enabled = true, target = d.target, shape = d.shape, freq = d.freq, depth = d.depth, offset = d.offset} or {enabled = false}
  end
  M.scenes[s], dirty = t, true
end

function M.init() M.store(1) M.store(2) end

function M.autosave(force)
  if (M.on or force) and (M.amount == 0 or M.amount == 100) and not next(M.temp) then M.store(M.amount == 0 and 1 or 2) end
end

function M.import(d)
  for s = 1, 2 do
    local a, b = d[1] and d[1][s] or {}, d[2] and d[2][s] or {}
    local t = {}
    for k, v in pairs(b) do t[k] = v end
    for k, v in pairs(a) do if t[k] == nil or k:sub(1, 1) ~= "2" then t[k] = v end end
    M.scenes[s] = t
  end
  dirty = true
end

function M.export() M.autosave(true) return {{M.scenes[1], M.scenes[2]}, {}} end

function M.clear()
  M.scenes, M.temp, dirty = {{}, {}}, {}, true
  set("morph_amount", 0, true)
  M.amount, last = 0, 0
  set("scene_mode", 1)
end

function M.recall_state(s)
  M.scenes, M.temp, dirty = {s.scenes[1], s.scenes[2]}, U.copy(s.temp), true
  set("scene_mode", s.mode, true)
  set("morph_amount", s.amount, true)
  M.on, M.amount, last = s.mode == 2, s.amount, s.amount
end

local function recall(s)
  local t = M.scenes[s]
  if not next(t) then return end
  for i = 1, 16 do lfo.set_morph_range(i) lfo.off(i) end
  for id, v in pairs(t) do
    local it = item_of[id]
    if it then it.o:set(v) end
  end
  for i, e in pairs(t.lfo_data or {}) do if e.enabled then lfo.write(i, e.target, e.shape, e.freq, e.depth, e.offset, 2) end end
  if T.clocksync.synced() then for v = 1, 2 do if t[DIV[v]] then T.clocksync.set_index(v, t[DIV[v]]) end end end
end

local function blend(a, b, t)
  if a == nil then return b elseif b == nil then return a end
  return a + (b - a) * t
end

function M.restore_divisions()
  if not T.clocksync.synced() then return end
  for v = 1, 2 do
    local i = blend(M.scenes[1][DIV[v]], M.scenes[2][DIV[v]], M.amount * 0.01)
    if i then T.clocksync.set_index(v, (i + 0.5) // 1) end
  end
end

local function resolve()
  if not dirty then return end
  dirty, seen, moving, slots = false, -1, {}, {}
  local A, B = M.scenes[1], M.scenes[2]
  for i = 1, #items do
    local it = items[i]
    it.a, it.b = A[it.id], B[it.id]
    if it.a ~= it.b then moving[#moving + 1] = it end
  end
  local by = {}
  for side, s in ipairs({A, B}) do
    for _, e in pairs(s.lfo_data or {}) do
      local id = e.enabled and lfo.targets[e.target]
      if id and id ~= "none" then
        local k = by[id]
        if not k then
          k = {id = id, index = e.target, it = item_of[id], div = id:sub(2) == "density" and DIV[tonumber(id:sub(1, 1))]}
          by[id], slots[#slots + 1] = k, k
        end
        k[side] = k[side] or e
      end
    end
  end
end

local function chase(v, a, b, dir)
  local goal, dist = dir > 0 and b or a, dir > 0 and 100 - M.amount or M.amount
  if dist <= 0 then return goal, true end
  return v + (goal - v) * min(abs(dir) / dist, 1)
end

local function one_sided(k, e, side, w, dir)
  local other = 3 - side
  k.lo = nil
  local off, goal = e.offset * w, nil
  if k.div and T.clocksync.synced() then
    local d = M.scenes[other][k.div]
    goal = d and T.clocksync.norm_of(d) * 2 - 1
  end
  if not goal then
    local c = k.it[other == 1 and "a" or "b"]
    local held = M.temp[k.id]
    if held then c = chase(held, k.it.a, k.it.b, dir) end
    if limits ~= lfo.limits_gen or not k.min then k.min, k.max = lfo.range(k.id) end
    local lo, hi = k.min, k.max
    if c and hi > lo then
      if c < lo then lo = lo + (c - lo) * (1 - w) k.lo, k.hi = lo, hi
      elseif c > hi then hi = hi + (c - hi) * (1 - w) k.lo, k.hi = lo, hi end
      goal = lfo.to_norm(k.id, lo, hi, clamp(c, lo, hi)) * 2 - 1
    end
  end
  k.offset = clamp(off + (goal or 0) * (1 - w), -1, 1)
  k.index, k.shape, k.freq, k.depth = e.target, e.shape, e.freq, e.depth * w
end

local function deeper(x, y) if x.depth ~= y.depth then return x.depth > y.depth end return x.id < y.id end

local function place(n)
  local map, used = lfo.map(), {}
  for i = 1, #slots do
    local s = i <= n and map[slots[i].id] or nil
    slots[i].slot = s
    if s then used[s] = true end
  end
  local f = 1
  for i = 1, n do
    if not slots[i].slot then
      while used[f] do f = f + 1 end
      slots[i].slot, used[f] = f, true
    end
  end
  for i = 1, 16 do if not used[i] then lfo.set_morph_range(i) lfo.off(i) end end
end

local function morph_lfos(t, dir)
  for i = 1, #slots do
    local k = slots[i]
    local a, b = k[1], k[2]
    if a and b then
      k.lo, k.index, k.shape = nil, a.target, t < 0.5 and a.shape or b.shape
      k.freq, k.depth, k.offset = blend(a.freq, b.freq, t), blend(a.depth, b.depth, t), blend(a.offset, b.offset, t)
    elseif a then one_sided(k, a, 1, 1 - t, dir)
    else one_sided(k, b, 2, t, dir) end
  end
  limits = lfo.limits_gen
  local n = min(#slots, 16)
  if #slots > 16 then table.sort(slots, deeper) end
  if #slots > 16 or seen ~= lfo.slots_gen then place(n) end
  for i = 1, n do
    local k = slots[i]
    if k.it then k.it.pass = pass end
    lfo.write(k.slot, k.index, k.shape, k.freq, k.depth, k.offset, 2)
    lfo.set_morph_range(k.slot, k.lo, k.hi)
  end
  seen = lfo.slots_gen
end

function M.apply()
  M.pending = false
  local dir = M.amount - last
  if M.amount <= 0 or M.amount >= 100 then
    last = M.amount
    recall(M.amount <= 0 and 1 or 2)
    U.clear(M.temp)
    return
  end
  if dir == 0 then return end
  local now = util.time()
  if now - stamp < 0.03 then M.pending = true return end
  stamp, last, pass = now, M.amount, pass + 1
  resolve()
  local t, temp, synced = M.amount * 0.01, M.temp, T.clocksync.synced()
  local scale = obj("pitch_quantize_scale"):string()
  morph_lfos(t, dir)
  if synced then
    for v = 1, 2 do
      local it = item_of[v .. "density"]
      if it.pass ~= pass then
        it.pass = pass
        local i = blend(M.scenes[1][DIV[v]], M.scenes[2][DIV[v]], t)
        if i then T.clocksync.set_index(v, (i + 0.5) // 1) end
      end
    end
  end
  for i = 1, #moving do
    local it = moving[i]
    if it.pass ~= pass and not temp[it.id] then
      local v = blend(it.a, it.b, t)
      it.o:set(it.pitch and S.quantize(v, scale) or v)
    end
  end
  for id, held in pairs(temp) do
    local it = item_of[id]
    if it and it.pass ~= pass then
      if it.a == nil or it.b == nil then
        local v = blend(it.a, it.b, t)
        if v ~= nil then it.o:set(v) end
      else
        local v, done = chase(held, it.a, it.b, dir)
        if not done and it.pitch then v = S.quantize(v, scale) end
        it.o:set(v)
        temp[id] = not done and abs(v - (dir > 0 and it.b or it.a)) >= 0.01 and v or nil
      end
    end
  end
end

function M.set_amount(v)
  local was = M.amount
  if (was == 0 or was == 100) and v ~= was and not T.loading then M.autosave(true) end
  M.amount = v
  M.apply()
end

function M.enable(on)
  M.on = on
  if on and not next(M.scenes[1]) and not next(M.scenes[2]) then M.init() end
end

function M.commit()
  if M.amount <= 0 or M.amount >= 100 then return M.autosave() end
  resolve()
  local t, driven = M.amount * 0.01, lfo.map()
  for i = 1, #items do
    local it = items[i]
    if not driven[it.id] then
      local v, want = it.o:get(), blend(it.a, it.b, t)
      M.temp[it.id] = (want == nil or abs(v - want) > it.eps) and v or nil
    end
  end
end

return M
