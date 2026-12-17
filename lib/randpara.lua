local randomize_metro = metro.init()
local evolution_metro = metro.init()
local interpolation_speed = 1 / 30

local exp, random = math.exp, math.random
local utils = include("lib/utils")
local random_float      = utils.random_float
local stop_metro_safe   = utils.stop_metro_safe
local clear_table       = utils.clear_table
local mirror_param_name = utils.mirror_param_name

local PARAM_SPECS = {
  ["1direction_mod"]      = {100, {0,100},   "granular"}, ["2direction_mod"]   = {100, {0,100},   "granular"},
  ["1size_variation"]     = {100, {0,100},   "granular"}, ["2size_variation"]  = {100, {0,100},   "granular"},
  ["1amp_randomize"]      = {100, {0,100},   "granular"}, ["2amp_randomize"]   = {100, {0,100},   "granular"},
  ["1density_mod_amt"]    = {100, {0,100},   "granular"}, ["2density_mod_amt"] = {100, {0,100},   "granular"},
  ["1subharmonics_1"]     = {1,   {0,1},     "granular"}, ["2subharmonics_1"]  = {1,   {0,1},     "granular"},
  ["1subharmonics_2"]     = {1,   {0,1},     "granular"}, ["2subharmonics_2"]  = {1,   {0,1},     "granular"},
  ["1subharmonics_3"]     = {1,   {0,1},     "granular"}, ["2subharmonics_3"]  = {1,   {0,1},     "granular"},
  ["1overtones_1"]        = {1,   {0,1},     "granular"}, ["2overtones_1"]     = {1,   {0,1},     "granular"},
  ["1overtones_2"]        = {1,   {0,1},     "granular"}, ["2overtones_2"]     = {1,   {0,1},     "granular"},
  ["1ratcheting_prob"]    = {25,  {0,100},   "granular"}, ["2ratcheting_prob"] = {25,  {0,100},   "granular"},
  ["delay_feedback"]      = {100, {0,100},   "delay", "delay_mix"},
  ["stereo"]              = {100, {0,100},   "delay", "delay_mix"},
  ["wiggle_depth"]        = {40,  {0,100},   "delay", "delay_mix"},
  ["wiggle_rate"]         = {6,   {0,6},     "delay", "delay_mix"},
  ["delay_lowpass"]       = {10000,{500,20000},"delay", "delay_mix"},
  ["delay_highpass"]      = {250, {20,20000},"delay", "delay_mix"},
  ["rev_pre_delay"]       = {20,  {0,100},   "reverb", "reverb_mix", -40},
  ["rev_lf_fc"]           = {300, {50,1000}, "reverb", "reverb_mix", -40},
  ["rev_low_time"]        = {3,   {0.1,10},  "reverb", "reverb_mix", -40},
  ["rev_mid_time"]        = {9,   {1,16},    "reverb", "reverb_mix", -40},
  ["rev_hf_damping"]      = {7000,{1500,12000},"reverb", "reverb_mix", -40},
  ["rev_decay"]           = {4,   {0.3,30},  "reverb", "reverb_mix", -40},
  ["rev_damp"]            = {30,  {0,100},   "reverb", "reverb_mix", -40},
  ["rev_mdepth"]          = {40,  {0,100},   "reverb", "reverb_mix", -40},
  ["rev_mrate"]           = {1,   {0.05,3},  "reverb", "reverb_mix", -40},
  ["rev_shim"]            = {50,  {0,100},   "reverb", "reverb_mix", -40},
  ["rev_pos"]             = {15,  {0,100},   "reverb", "reverb_mix", -40},
  ["wobble_amp"]          = {100, {0,100},   "tape", "wobble_mix"},
  ["wobble_rpm"]          = {90,  {30,90},   "tape", "wobble_mix"},
  ["flutter_amp"]         = {100, {0,100},   "tape", "wobble_mix"},
  ["flutter_freq"]        = {30,  {3,30},    "tape", "wobble_mix"},
  ["flutter_var"]         = {10,  {0.1,10},  "tape", "wobble_mix"},
  ["chew_freq"]           = {50,  {1,60},    "tape", "chew_depth"},
  ["chew_variance"]       = {50,  {0,70},    "tape", "chew_depth"},
  ["pitchv1"]             = {4,   {0,4},     "shimmer", "shimmer_mix1"},
  ["lowpass1"]            = {10000,{100,20000},"shimmer", "shimmer_mix1"},
  ["hipass1"]             = {4000,{20,4000}, "shimmer", "shimmer_mix1"},
  ["fb1"]                 = {70,  {0,85},    "shimmer", "shimmer_mix1"},
  ["fbDelay1"]            = {0.5, {0.02,1},  "shimmer", "shimmer_mix1"},
  ["bitcrush_rate"]       = {5500,{2000,5500},"bitcrush", "bitcrush_mix"},
  ["bitcrush_bits"]       = {2,   {10,16},   "bitcrush", "bitcrush_mix"},
  ["1eq_low_gain"]        = {0.4, {-1,1},    "eq"}, ["2eq_low_gain"]    = {0.4, {-1,1},"eq"},
  ["1eq_mid_gain"]        = {0.4, {-1,1},    "eq"}, ["2eq_mid_gain"]    = {0.4, {-1,1},"eq"},
  ["1eq_high_gain"]       = {0.4, {-1,1},    "eq"}, ["2eq_high_gain"]   = {0.4, {-1,1},"eq"},
  ["glitch_mix"]          = {40,  {0,100},   "glitch", "glitch_ratio"},
  ["glitch_min_length"]   = {100, {10,150},  "glitch", "glitch_ratio"},
  ["glitch_max_length"]   = {100, {50,300},  "glitch", "glitch_ratio"},
  ["glitch_maxstutters"]  = {5,   {2,20},    "glitch", "glitch_ratio"},
  ["glitch_reverse"]      = {50,  {0,100},   "glitch", "glitch_ratio"},
  ["glitch_pitch"]        = {50,  {0,100},   "glitch", "glitch_ratio"},
  ["ringmod_sweep"]       = {40,  {0,100},   "ringmod", "ringmod_mix"},
  ["fuzz_gain"]           = {30,  {0,100},   "fuzz",    "fuzz_mix"},
  ["fuzz_octave"]         = {30,  {0,100},   "fuzz",    "fuzz_mix"},
  ["fuzz_tone"]           = {30,  {0,100},   "fuzz",    "fuzz_mix"},
  ["sub_detune"]          = {40,  {0,100},   "sub",     "sub_mix"},
  ["spiral_feedback"]     = {30,  {0,95},    "spiral",  "spiral_mix"},
  ["spiral_glide"]        = {40,  {0,100},   "spiral",  "spiral_mix"},
  ["spiral_span"]         = {40,  {0,100},   "spiral",  "spiral_mix"},
  ["spiral_tone"]         = {40,  {0,100},   "spiral",  "spiral_mix"},
  ["halo_fb"]             = {40,  {0,95},    "halo",    "halo_mix"},
  ["halo_depth"]          = {50,  {0,100},   "halo",    "halo_mix"},
  ["halo_sat"]            = {40,  {0,100},   "halo",    "halo_mix"},
  ["halo_tone"]           = {3000,{1000,8750},"halo",   "halo_mix"},
  ["prism_tone"]          = {40,  {0,100},   "prism",   "prism_mix"},
}

local GROUP_LOCK = {
  granular = "lock_granular", delay   = "lock_delay",
  reverb   = "lock_reverb",   tape    = "lock_tape",
  shimmer  = "lock_shimmer",  eq      = "lock_eq",
  glitch   = "lock_glitch",   halo    = "lock_halo",
}

local GROUP_IDS, GROUP_ID_OF = {}, {}
for group in pairs(GROUP_LOCK) do GROUP_IDS[#GROUP_IDS + 1] = group end
table.sort(GROUP_IDS)
for i = 1, #GROUP_IDS do GROUP_ID_OF[GROUP_IDS[i]] = i end
local NGROUPS = #GROUP_IDS

local evolution_active      = false
local evolution_range       = 0.15
local evolution_states      = {}
local evolution_update_rate = 1 / 8
local cache_dirty           = true
local evolution_group_enabled = {
  granular = true, delay = true, reverb = true, tape = true,
  shimmer = true, eq = true, glitch = true, bitcrush = true,
  ringmod = true, fuzz = true, sub = true, spiral = true, halo = true, prism = true}

local evo_names, evo_pobjs, evo_mirror_idx, evo_gate, evo_gate_off = {}, {}, {}, {}, {}
local evo_gid = {}
local evo_count = 0
local evo_index_of = {}
local lock_pobj_by_id = {}
local evo_states = {}
local sym_pobj

local function set_group_evolution(group, enabled)
  if evolution_group_enabled[group] ~= nil then
    evolution_group_enabled[group] = enabled
    cache_dirty = true
  end
end

local function build_evolvable_params_cache()
  if not cache_dirty then return end
  local pp, lk = params.params, params.lookup
  local n = 0
  for param, spec in pairs(PARAM_SPECS) do
    local group = spec[3]
    local idx = lk[param]
    if evolution_group_enabled[group] and idx then
      n = n + 1
      evo_names[n]  = param
      evo_gid[n]    = GROUP_ID_OF[group] or 0
      evo_pobjs[n]  = pp[idx]
      evo_gate[n]   = spec[4] and lk[spec[4]] and pp[lk[spec[4]]] or false
      evo_gate_off[n] = spec[5] or 0
    end
  end
  for i = n + 1, evo_count do
    evo_names[i]      = nil
    evo_gid[i]        = nil
    evo_pobjs[i]      = nil
    evo_gate[i]       = nil
    evo_gate_off[i]   = nil
    evo_mirror_idx[i] = nil
  end
  evo_count = n
  clear_table(evo_index_of)
  for i = 1, n do evo_index_of[evo_names[i]] = i end
  for i = 1, n do
    local name = evo_names[i]
    evo_mirror_idx[i] = name:match("^%d")
      and evo_index_of[mirror_param_name(name)] or false
  end
  for g = 1, NGROUPS do
    local li = lk[GROUP_LOCK[GROUP_IDS[g]]]
    lock_pobj_by_id[g] = li and pp[li] or nil
  end
  for i = 1, n do evo_states[i] = evolution_states[evo_names[i]] end
  for i = n + 1, #evo_states do evo_states[i] = nil end
  local si = lk["symmetry"]
  sym_pobj = si and pp[si] or nil
  for name in pairs(evolution_states) do
    if not evo_index_of[name] then evolution_states[name] = nil end
  end
  cache_dirty = false
end

local function set_drift_range(state, mx)
  state.max_drift_range = mx
  state.kick   = mx / 50
  state.jitter = mx / 30
end

local function recenter(state, v)
  state.center_value  = v
  state.current_drift = 0
  state.velocity      = 0
  local lo = state.bound_lo
  if lo then
    if v < lo then state.bound_lo = v elseif v > state.bound_hi then state.bound_hi = v end
  end
end

local function init_evolution_state(name, cur, slot)
  local spec = PARAM_SPECS[name]
  local max_range = spec and spec[1] or 1
  local bounds = spec and spec[2]
  local state = {
    center_value         = cur,
    current_drift        = 0,
    velocity             = 0,
    momentum_decay       = random_float(0.92, 0.98),
    direction_change_prob= random_float(0.03, 0.08),
    bound_lo             = bounds and bounds[1] or nil,
    bound_hi             = bounds and bounds[2] or nil,
    range_base           = max_range}
  set_drift_range(state, max_range * evolution_range)
  recenter(state, cur)
  evolution_states[name] = state
  if slot then evo_states[slot] = state end
  return state
end

local function evolve_parameter(state)
  local mx = state.max_drift_range
  local v  = state.velocity
  if random() < state.direction_change_prob then
    local k = state.kick
    v = random_float(-k, k)
  end
  v = v * state.momentum_decay + (random() * 2 - 1) * state.jitter
  local d = state.current_drift + v
  if d > mx then d = mx elseif d < -mx then d = -mx end
  local new_value = state.center_value + d
  local lo = state.bound_lo
  if lo then
    if new_value < lo then
      new_value = lo
      v = -v * random_float(0.3, 0.7)
      d = lo - state.center_value
    elseif new_value > state.bound_hi then
      new_value = state.bound_hi
      v = -v * random_float(0.3, 0.7)
      d = state.bound_hi - state.center_value
    end
  end
  state.velocity      = v
  state.current_drift = d
  return new_value
end

local evo_updated, evo_locked_by_id = {}, {}
local evo_gen = 0
local function evolution_update()
  if not evolution_active then return end
  build_evolvable_params_cache()
  local n = evo_count
  if n == 0 then return end
  local symmetry = sym_pobj ~= nil and sym_pobj:get() == 1
  for g = 1, NGROUPS do
    local obj = lock_pobj_by_id[g]
    evo_locked_by_id[g] = obj ~= nil and obj:get() == 2
  end
  evo_gen = evo_gen + 1
  local gen = evo_gen
  for i = 1, n do
    local gid = evo_gid[i]
    local gate = evo_gate[i]
    if evo_updated[i] ~= gen and not (gid ~= 0 and evo_locked_by_id[gid]) and not (gate and gate:get() <= evo_gate_off[i]) then
      local obj   = evo_pobjs[i]
      local state = evo_states[i]
      local forced = false
      if not state then
        state = init_evolution_state(evo_names[i], obj:get(), i)
        forced = true
      elseif state.last_get ~= nil then
        local cur = obj:get()
        if cur ~= state.last_get then
          recenter(state, cur)
          forced = true
        end
      end
      local nv = evolve_parameter(state)
      if forced or nv ~= state.last_nv then
        obj:set(nv)
        state.last_nv = nv
      end
      state.last_get = obj:get()
      evo_updated[i] = gen
      local mi = evo_mirror_idx[i]
      if symmetry and mi and evo_updated[mi] ~= gen then
        local set_value = obj:get()
        local mobj = evo_pobjs[mi]
        local ms = evo_states[mi] or init_evolution_state(evo_names[mi], set_value, mi)
        recenter(ms, set_value)
        if mobj:get() ~= set_value then mobj:set(set_value) end
        ms.last_nv  = set_value
        ms.last_get = mobj:get()
        evo_updated[mi] = gen
      end
    end
  end
end

local function start_evolution()
  if evolution_active then return end
  evolution_active = true
  cache_dirty      = true
  clear_table(evolution_states)
  evolution_metro.time  = evolution_update_rate
  evolution_metro.event = evolution_update
  utils.metro_start(evolution_metro)
end

local function stop_evolution()
  if not evolution_active then return end
  evolution_active = false
  stop_metro_safe(evolution_metro)
end

local function reset_evolution_centers()
  for name, state in pairs(evolution_states) do
    recenter(state, params:get(name))
    state.last_nv  = nil
    state.last_get = nil
  end
end

local function set_evolution_range(range_pct)
  evolution_range = util.clamp(range_pct / 100, 0.001, 1.0)
  for _, state in pairs(evolution_states) do
    set_drift_range(state, state.range_base * evolution_range)
  end
end

local function set_evolution_rate(rate)
  evolution_update_rate = rate
  if evolution_active then evolution_metro.time = rate end
end

local interp_list, interp_index = {}, {}
local interp_count = 0
local interp_steps, interp_max = 30, 120

local function queue_target(name, val)
  local li = params.lookup[name]
  if not li then return end
  local idx = interp_index[name]
  if not idx then
    interp_count = interp_count + 1
    idx = interp_count
    interp_index[name] = idx
  end
  local e = interp_list[idx]
  if not e then e = {} interp_list[idx] = e end
  e.name      = name
  e.pobj      = params.params[li]
  e.target    = val
  e.threshold = val * 0.01
  if e.threshold < 0 then e.threshold = -e.threshold end
  if e.threshold < 0.001 then e.threshold = 0.001 end
  e.done      = false
  e.mobj      = nil
  e.opt       = e.pobj.t == 2
end

local function clear_interpolation()
  for i = 1, interp_count do
    local e = interp_list[i]
    e.pobj = nil
    e.mobj = nil
  end
  clear_table(interp_index)
  interp_count = 0
end

local function interp_step(obj, target, thr, alpha, force)
  local nv
  if force then
    nv = target
  else
    local d = target - obj:get()
    nv = (d < thr and d > -thr) and target or target - d + d * alpha
  end
  obj:set(nv)
  local diff = nv - target
  return diff < thr and diff > -thr
end

local function interp_event(count)
  local alpha = 1 - exp(-4 * count / interp_steps)
  local force = count >= interp_max
  local all_done = true
  for i = 1, interp_count do
    local e = interp_list[i]
    if not e.done then
      local target, thr = e.target, e.threshold
      local f = force or e.opt
      e.done = interp_step(e.pobj, target, thr, alpha, f)
      if not e.done then all_done = false end
      local mobj = e.mobj
      if mobj and not interp_step(mobj, target, thr, alpha, f) then
        all_done = false
        e.done = false
      end
    end
  end
  if all_done or force then
    stop_metro_safe(randomize_metro)
    clear_interpolation()
  end
end

local function start_interpolation(steps, symmetry)
  if interp_count == 0 then return end
  interp_steps = steps or 30
  if interp_steps < 1 then interp_steps = 1 end
  interp_max   = interp_steps * 4
  local pp, lk = params.params, params.lookup
  for i = 1, interp_count do
    local e = interp_list[i]
    e.mobj = nil
    if symmetry and e.name:match("^%d") then
      local mname = mirror_param_name(e.name)
      if not interp_index[mname] then
        local li = lk[mname]
        if li then e.mobj = pp[li] end
      end
    end
  end
  randomize_metro.time  = interpolation_speed
  randomize_metro.count = -1
  randomize_metro.event = interp_event
  utils.metro_start(randomize_metro)
end

local function stop_interpolation()
  stop_metro_safe(randomize_metro)
  clear_interpolation()
end

local function set_param(name, prob, default, random_fn, direct, condition)
  if condition and not condition() then return end
  local val
  if random() < prob then
    val = random_fn()
  else
    val = type(default) == "function" and default() or default
  end
  if direct then
    params:set(name, val)
  else
    queue_target(name, val)
  end
end

local function randomize_param_group(config)
  if params:get(config.lock_param) == 2 then return end
  for _, p in ipairs(config.params) do
    set_param(p.name, p.prob, p.default, p.random, p.direct_set, p.condition)
  end
end

local PITCH_LOCK_KEYS = { "lock_pitch", "1lock_pitch", "2lock_pitch" }
local function pitch_scale_allowed()
  for i = 1, #PITCH_LOCK_KEYS do
    local key = PITCH_LOCK_KEYS[i]
    if params.lookup[key] and params:get(key) == 2 then return false end
  end
  return true
end

local function rev_sys() return params:get("rev_kind") == 1 end
local function rev_plate() return params:get("rev_kind") ~= 1 end
local function rev_bib() return params:get("rev_kind") == 3 end
local function rev_mod() local t = params:get("rev_kind") return t == 2 or t == 3 end
local function rev_city() return params:get("rev_kind") == 4 end

local param_configs = {
  dverb = { lock_param = "lock_reverb", params = {
    {name="rev_pre_delay",  prob=0.5,  default=20,   random=function() return random(20,100)        end, direct_set=true, condition=rev_sys},
    {name="rev_lf_fc",      prob=0.5,  default=50,   random=function() return random(50,1000)       end, condition=rev_sys},
    {name="rev_low_time",   prob=0.5,  default=0.1,  random=function() return random_float(0.1,9)   end, condition=rev_sys},
    {name="rev_mid_time",   prob=0.5,  default=11,   random=function() return random_float(1,16)    end, condition=rev_sys},
    {name="rev_hf_damping", prob=0.5,  default=4500, random=function() return random(1500,12000)    end, condition=rev_sys},
    {name="rev_decay",      prob=0.5,  default=4,    random=function() return random_float(1.5,12)  end, condition=rev_plate},
    {name="rev_damp",       prob=0.5,  default=40,   random=function() return random(10,70)         end, condition=rev_mod},
    {name="rev_pre",        prob=0.5,  default=20,   random=function() return random(0,80)          end, direct_set=true, condition=rev_plate},
    {name="rev_mdepth",     prob=0.3,  default=30,   random=function() return random(10,70)         end, condition=rev_mod},
    {name="rev_mrate",      prob=0.3,  default=0.5,  random=function() return random_float(0.2,1.5) end, condition=rev_mod},
    {name="rev_shim",       prob=0.5,  default=50,   random=function() return random(0,70)          end, condition=rev_bib},
    {name="rev_pos",        prob=0.5,  default=100,  random=function() return random(20,100)        end, condition=rev_city},
  }},
  shimmer = { lock_param = "lock_shimmer", params = {
    {name="shimmer_oct1", prob=0.15, default=4,     random=function() return random(3,5)          end, direct_set=true},
    {name="pitchv1",      prob=0.5,  default=0,     random=function() return random(0,2)          end, direct_set=true},
    {name="lowpass1",     prob=0.5,  default=13000, random=function() return random(5000,15000)   end},
    {name="hipass1",      prob=0.5,  default=1300,  random=function() return random(300,1600)     end},
    {name="fb1",          prob=0.3,  default=20,    random=function() return random(10,35)        end},
    {name="fbDelay1",     prob=0.3,  default=0.2,   random=function() return random_float(0.1,0.3) end},
  }},
  delay = { lock_param = "lock_delay", params = {
    {name="delay_time",     prob=0.75, default=0.5,  random=function() return random_float(0.1,1)  end, direct_set=true, condition=function() return params:get("clock_sync") ~= 2 end},
    {name="delay_feedback", prob=1.0,  default=35,   random=function() return random(5,90)         end},
    {name="stereo",         prob=1.0,  default=20,   random=function() return random(0,100)        end},
    {name="delay_lowpass",  prob=0.6,  default=5000, random=function() return random(400,16000)    end},
    {name="delay_highpass", prob=0.6,  default=200,  random=function() return random(20,800)       end},
    {name="wiggle_depth",   prob=0.3,  default=20,   random=function() return random(0,100)        end, direct_set=true},
    {name="wiggle_rate",    prob=0.75, default=2,    random=function() return random_float(0.4,4)  end},
  }},
  tape = { lock_param = "lock_tape", params = {
    {name="wobble_amp",  prob=0.75, default=20, random=function() return random(5,50)              end},
    {name="wobble_rpm",  prob=0.75, default=33, random=function() return random(30,60)             end},
    {name="flutter_amp", prob=0.75, default=35, random=function() return random(10,60)             end},
    {name="flutter_freq",prob=0.75, default=6,  random=function() return 3 * 4 ^ random()          end},
    {name="flutter_var", prob=0.75, default=2,  random=function() return 0.5 * 8 ^ random()        end},
  }},
  halo = { lock_param = "lock_halo", params = {
    {name="halo_time",   prob=0.5,  default=0.48, random=function() return random_float(0.3,0.7)  end, direct_set=true, condition=function() return params:get("clock_sync") ~= 2 end},
    {name="halo_fb",     prob=0.75, default=43,   random=function() return random(25,60)          end},
    {name="halo_depth",  prob=0.75, default=46,   random=function() return random(20,70)          end},
    {name="halo_rate",   prob=0.5,  default=0.25, random=function() return 0.15 * 8 ^ random()    end},
    {name="halo_sat",    prob=0.5,  default=64,   random=function() return random(30,85)          end},
    {name="halo_tone",   prob=0.5,  default=4350, random=function() return 2500 * 2.6 ^ random()  end},
    {name="halo_lowcut", prob=0.3,  default=40,   random=function() return random(20,120)         end},
  }},
  pitch = { lock_param = "lock_pitch", params = {
    {name="pitch_quantize_scale", prob=0.3, default=2, random=function() return random(1,9) end, direct_set=true},
  }},
  sync = { lock_param = "lock_sync", params = {
    {name="clock_sync_delay_div", prob=0.75, default=13, random=function() return random(9,18) end, direct_set=true, condition=function() return params:get("clock_sync") == 2 end},
  }},
}

local GLOBAL_GROUP_ORDER = {
  param_configs.tape, param_configs.delay, param_configs.dverb,
  param_configs.shimmer, param_configs.halo, param_configs.pitch, param_configs.sync }

local track_param_configs = {
  granular = function(track) return { lock_param = "lock_granular", params = {
    {name=track.."direction_mod",    prob=0.4,  default=0, random=function() return random(0,40)         end},
    {name=track.."size_variation",   prob=0.4,  default=0, random=function() return random(0,35)         end},
    {name=track.."amp_randomize",    prob=0.35, default=0, random=function() return random(0,40)         end},
    {name=track.."density_mod_amt",  prob=0.25, default=0, random=function() return random(0,40)         end},
    {name=track.."subharmonics_1",   prob=0.4,  default=0, random=function() return random_float(0,0.4)  end},
    {name=track.."subharmonics_2",   prob=0.4,  default=0, random=function() return random_float(0,0.4)  end},
    {name=track.."subharmonics_3",   prob=0.4,  default=0, random=function() return random_float(0,0.4)  end},
    {name=track.."overtones_1",      prob=0.4,  default=0, random=function() return random_float(0,0.4)  end},
    {name=track.."overtones_2",      prob=0.4,  default=0, random=function() return random_float(0,0.4)  end},
    {name=track.."env_select",       prob=0.5,  default=1, random=function() return random(1,5)          end},
    {name=track.."ratcheting_prob",  prob=0.25, default=0, random=function() return random(1,25)         end},
  }} end,
  pitch = function(track) return { lock_param = track.."lock_pitch", params = {
    {name=track.."pitch_random_prob",       prob=0.2, default=0, random=function() return random(10,75) end},
    {name=track.."pitch_random_scale_type", prob=1.0, default=1, condition=pitch_scale_allowed, random=function() return random(1,9) end},
  }} end,
  eq = function(track) return { lock_param = "lock_eq", params = {
    {name=track.."eq_low_gain",  prob=0.5, default=0,    random=function() return random_float(-0.2,0.2) end},
    {name=track.."eq_mid_gain",  prob=0.5, default=0,    random=function() return random_float(-0.2,0.2) end},
    {name=track.."eq_high_gain", prob=0.5, default=0.25, random=function() return random_float(0,0.5)    end},
  }} end,
}

local TRACK_CONFIGS = {}
for key, fn in pairs(track_param_configs) do
  TRACK_CONFIGS[key] = { fn(1), fn(2) }
end
local TRACK_GROUP_ORDER = { TRACK_CONFIGS.eq, TRACK_CONFIGS.granular, TRACK_CONFIGS.pitch }

local function randomize_track(track)
  for i = 1, #TRACK_GROUP_ORDER do
    randomize_param_group(TRACK_GROUP_ORDER[i][track])
  end
end

local function randomize_params(steps, track_num)
  track_num = track_num or 1
  stop_metro_safe(randomize_metro)
  clear_interpolation()
  local symmetry = params:get("symmetry") == 1
  for i = 1, #GLOBAL_GROUP_ORDER do randomize_param_group(GLOBAL_GROUP_ORDER[i]) end
  if symmetry then
    randomize_track(1)
    local n = interp_count
    for i = 1, n do
      local e = interp_list[i]
      if e.name:sub(1, 1) == "1" then
        queue_target(mirror_param_name(e.name), e.target)
      end
    end
  else
    randomize_track(track_num)
  end
  start_interpolation(steps, symmetry)
end

local function create_randomizer(group)
  local config = param_configs[group]
  return function(steps)
    stop_metro_safe(randomize_metro)
    randomize_param_group(config)
    start_interpolation(steps, params:get("symmetry") == 1)
  end
end

local function create_track_randomizer(configs)
  return function(track, steps)
    stop_metro_safe(randomize_metro)
    randomize_param_group(configs[track])
    start_interpolation(steps, params:get("symmetry") == 1)
  end
end

local function cleanup()
  stop_evolution()
  stop_interpolation()
  clear_table(evolution_states)
  clear_table(evo_names)
  clear_table(evo_gid)
  clear_table(evo_pobjs)
  clear_table(evo_mirror_idx)
  clear_table(evo_gate_off)
  clear_table(evo_index_of)
  clear_table(evo_updated)
  evo_count = 0
  cache_dirty = true
end

return {
  randomize_params          = randomize_params,
  randomize_delay_params    = create_randomizer("delay"),
  randomize_tape_params     = create_randomizer("tape"),
  randomize_halo_params     = create_randomizer("halo"),
  randomize_granular_params = create_track_randomizer(TRACK_CONFIGS.granular),
  randomize_eq_params       = create_track_randomizer(TRACK_CONFIGS.eq),
  start_evolution           = start_evolution,
  stop_evolution            = stop_evolution,
  set_evolution_range       = set_evolution_range,
  set_evolution_rate        = set_evolution_rate,
  reset_evolution_centers   = reset_evolution_centers,
  cleanup                   = cleanup,
  stop_interpolation        = stop_interpolation,
  set_group_evolution       = set_group_evolution,
}
