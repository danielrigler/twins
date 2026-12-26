local T = twins
local U, S, lfo, fx, tape = T.utils, T.scales, T.lfo, T.fx, T.tape
local get, set, obj, exp, floor = U.get, U.set, U.obj, math.exp, math.floor
local P, seps = {}, 0
local ONOFF = {"OFF", "ON"}

local function send(id, k)
  local e = engine[id]
  return (k or 1) == 1 and function(v) e(v) end or function(v) e(v * k) end
end

local function bind(id, f)
  if f == false then return end
  params:set_action(id, type(f) == "function" and f or send(id, f))
end

local function sep(name) seps = seps + 1 params:add_separator("tw_sep" .. seps, name or " ") end
local function ctl(id, name, lo, hi, warp, step, def, unit, f) params:add_control(id, name, controlspec.new(lo, hi, warp, step, def, unit)) bind(id, f) end
local function pct(id, name, def, hi, f) ctl(id, name, 0, hi or 100, "lin", 1, def, "%", f == nil and 0.01 or f) end
local function tap(id, name, lo, hi, def, k, unit, f) params:add_taper(id, name, lo, hi, def, k, unit) bind(id, f) end
local function opt(id, name, list, def, f)
  params:add_option(id, name, list, def)
  if f == nil then local e = engine[id] f = function(v) e(v - 1) end end
  bind(id, f)
end
local function flag(id, name, def, f) opt(id, name, ONOFF, def or 1, f) end
local function toggle(id, name, f) params:add_binary(id, name, "toggle", 0) bind(id, f) end
local function trig(id, name, f) params:add_binary(id, name, "trigger", 0) bind(id, f) end
local function dice(id, f) trig(id, "RaNd0m1ze!", function() T.undo.checkpoint() f() end) end
local function lock(id, def, f) flag(id, "Lock Parameters", def, f or false) end
local function label(id, v) params:lookup_param(id).name = v == 2 and "RaNd0m1ze! (locked)" or "RaNd0m1ze!" end
local function text(id, f) local p = params:lookup_param(id) p.string = function(q) return f(q:get()) end end
local function unsave(...) for _, id in ipairs({...}) do params:set_save(id, false) end end

local FILTERS = {"1lock_cutoff", "1lock_hpf", "2lock_cutoff", "2lock_hpf"}
local function tail(k, def, f, id)
  local l = "lock_" .. k
  id = id or "randomize_" .. k
  sep()
  trig(id, "RaNd0m1ze!", function()
    if get(l) == 2 then return end
    T.undo.checkpoint()
    local go = f or T.rand.set
    go(k)
  end)
  lock(l, def, function(v) label(id, v) end)
end

local function group(id, name, f)
  params:add_group(id, name, 0)
  local at = #params.params
  f()
  params.params[at].n = #params.params - at
end

local function live_on(v, on)
  T.live[v] = on
  if on then
    if get(v .. "live_direct") == 1 then set(v .. "live_direct", 0) end
    engine.set_live_input(v, 1)
    engine.live_mono(v, get("isMono") - 1)
    T.audio[v] = true
    T.wave[v] = T.ui.live_wave(v)
    local n = get("live_buffer_length")
    if T.loading then T.dur[v] = n else tape.limits(v, n) end
  else engine.set_live_input(v, 0) end
  P.idle(v)
end

local before = {}
local function direct_on(v, on)
  T.direct[v] = on
  local sample = T.LIVE
  if on then
    before[v] = {T.audio[v], params:get(v .. "sample")}
    if get(v .. "live_input") == 1 then set(v .. "live_input", 0) end
    engine.live_direct(v, 1)
  else
    engine.live_direct(v, 0)
    local b = before[v] or {false}
    before[v], T.audio[v], sample = nil, b[1], b[2]
  end
  P.idle(v, sample)
end

function P.idle(v, sample)
  if T.loaded(v) then params:set(v .. "sample", sample or T.LIVE, sample ~= nil and sample ~= T.LIVE)
  else
    T.pos[v] = 0
    params:set(v .. "sample", "-")
    engine.pause_voice(v)
  end
  T.autopan()
end

local function sample(v, f)
  if f == T.LIVE then return end
  local ok, free = tape.usable(f), not U.locked(v, "jitter")
  if ok then
    for id, t in pairs({live_input = T.live, live_direct = T.direct}) do
      if t[v] then t[v] = false set(v .. id, 0, true) end
    end
  end
  if free then lfo.clear(v, "jitter") end
  T.audio[v] = ok
  if not ok then T.pos[v] = 0 T.autopan() return end
  T.wave[v] = nil
  tape.pending[v] = not T.loading and {jitter = free} or nil
  engine.read(v, f)
  T.autopan()
  if T.loading then tape.limits(v, tape.seconds(f)) return end
  set(v .. "seek", 0)
  T.ui.sample_popup(v)
end

local function input()
  params:add_separator("Input")
  for v = 1, 2 do
    local id = v .. "sample"
    params:add_file(id, "S" .. v, _path.audio)
    text(id, function(s)
      if type(s) ~= "string" or not tape.usable(s) then return "-" end
      local b = s:match("([^/]+)%.%w%w?%w?%w?$") or s:match("[^/]+$")
      return #b > 24 and b:sub(1, 22) .. ".." or b
    end)
    params:set_action(id, function(f) sample(v, f) end)
  end
  trig("randomtapes", "Random Tapes", function() tape.random() end)
  group("LIVE!", "LIVE!", function()
    for v = 1, 2 do toggle(v .. "live_input", "Live Buffer " .. v .. " ● ►", function(x) live_on(v, x == 1) end) end
    pct("live_buffer_mix", "Overdub", 100)
    tap("live_buffer_length", "Buffer Length", 0.05, 10, 1, 3, "s", function(n)
      engine.live_buffer_length(n)
      for v = 1, 2 do
        T.ui.live_reset(v)
        if get(v .. "live_input") == 1 then if T.loading then T.dur[v] = n else tape.limits(v, n) end end
      end
    end)
    for v = 1, 2 do params:add{type = "trigger", id = "save_live_buffer" .. v, name = "Buffer" .. v .. " to Tape", action = function() tape.save_live(v) end} end
    for v = 1, 2 do toggle(v .. "live_direct", "Direct " .. v .. " ►", function(x) direct_on(v, x == 1) end) end
    opt("isMono", "Input Mode", {"stereo", "mono"}, 1, function(x) engine.live_mono(1, x - 1) engine.live_mono(2, x - 1) end)
    toggle("dry_mode2", "Dry Mode", function(x) T.dry.voices(x == 1) end)
  end)
  params:add{type = "trigger", id = "save_preset", name = "Save Preset", action = function() T.presets.save() end}
  params:add{type = "trigger", id = "load_preset_menu", name = "Preset Browser", action = function()
    if T.presets.open_menu() then clock.run(function() clock.sleep(0.02) U.menu_close() end) end
  end}
end

local function granular()
  local QUANT = {"5th+oct", "5th+oct 2", "1 oct", "2 oct", "chrom", "maj", "min", "penta", "whole"}
  for v = 1, 2 do
    local function add(id, name, make, k)
      local e = engine[id]
      make(v .. id, v .. " " .. name, type(k) == "function" and function(x) e(v, k(x)) end or function(x) e(v, x * k) end)
    end
    local function amount(def, lo) return function(id, name, f) ctl(id, name, lo or 0, 100, "lin", 1, def, "%", f) end end
    local function unit(id, name, f) ctl(id, name, 0, 1, "lin", 0.01, 0, "", f) end
    local function list(l, def) return function(id, name, f) opt(id, name, l, def, f) end end
    local function less(x) return x - 1 end
    params:add_separator("SAMPLE " .. v)
    amount(100)(v .. "granular_gain", v .. " Mix", function(x) engine.granular_gain(v, x * 0.01) if x < 100 then lfo.clear(v, "seek") end end)
    add("subharmonics_3", "Subharmonics -3oct", unit, 1)
    add("subharmonics_2", "Subharmonics -2oct", unit, 1)
    add("subharmonics_1", "Subharmonics -1oct", unit, 1)
    add("overtones_1", "Overtones +1oct", unit, 1)
    add("overtones_2", "Overtones +2oct", unit, 1)
    add("smoothbass", "Smooth Sub", list(ONOFF, 1), function(x) return x == 2 and 2.5 or 1 end)
    add("pitch_random_prob", "Pitch Variation", amount(0, -100), 0.01)
    add("pitch_random_scale_type", "Pitch Quantize", list(QUANT, 1), less)
    add("glide", "Grain Glide", function(id, name, f) ctl(id, name, -24, 24, "lin", 1, 0, "st", f) end, 1 / 12)
    add("slices", "Slices", function(id, name, f) params:add_option(id, name, {"OFF", "2", "4", "8", "16", "32", "64"}, 1) params:set_action(id, f) end, function(x) return x > 1 and 2 ^ (x - 1) or 0 end)
    add("size_variation", "Size Variation", amount(0), 0.01)
    add("amp_randomize", "Amp Variation", amount(0), 0.01)
    add("direction_mod", "Reverse", amount(0), 0.01)
    add("density_mod_amt", "Density Mod", amount(0), 0.01)
    add("ratcheting_prob", "Ratcheting", amount(0), 0.01)
    add("env_select", "Grain Envelope", list({"Sine", "Tukey", "Perc.", "ADSR", "Random"}, 1), less)
    add("probability", "Trigger Probability", amount(100), 0.01)
    add("pitch_mode", "Pitch Mode", list({"match speed", "independent"}, 2), less)
  end
  sep()
  dice("randomize_granular", function() T.rand.set("granular", 1) T.rand.set("granular", 2) end)
  lock("lock_granular", 1, function(v) label("randomize_granular", v) end)
end

local function lfos()
  dice("randomize_lfos", function() lfo.clear() lfo.randomize(1) if get("symmetry") ~= 1 then lfo.randomize(2) end end)
  trig("lfo.assign_to_current_row", "Assign to Selection", function() T.undo.checkpoint() lfo.assign_row(T.mode) end)
  ctl("global_lfo_freq_scale", "Freq Scale", 0.01, 10, "exp", 0.01, 1, "x", function() for i = 1, 16 do lfo.refresh_freq(i) end end)
  ctl("global_lfo_depth_scale", "Depth Scale", 0, 2, "lin", 0.01, 1, "x", lfo.set_depth_scale)
  toggle("sine_lfos", "Sine LFOs", function(v) lfo.set_sine(v == 1, "menu") end)
  toggle("lfo_pause", "Pause ⏸︎", function(v) lfo.set_pause(v == 1) end)
  opt("lfo_manual", "Manual Edit", {"stops LFO", "moves LFO"}, 1, false)
  trig("ClearLFOs", "Clear All", function() T.undo.checkpoint() lfo.clear() T.autopan() end)
  lfo.add_params()
end

local function delay()
  local RATIO = {0.25, 1 / 3, 0.5, 2 / 3, 0.75, 1, 4 / 3, 1.5, 2, 3, 4}
  pct("delay_mix", "Mix", 0)
  tap("delay_time", "Time", 0.02, 5, 0.5, 0.1, "s")
  trig("tap", "↳ TAP!", T.control.tap)
  opt("delay_ratio", "L/R Ratio", {"4:1", "3:1", "2:1", "3:2", "4:3", "1:1", "3:4", "2:3", "1:2", "1:3", "1:4"}, 6, function(x) engine.delay_ratio(RATIO[x]) end)
  tap("delay_feedback", "Feedback", 0, 120, 40, 1, "%", 0.01)
  ctl("delay_lowpass", "LPF", 20, 20000, "exp", 1, 7500, "Hz")
  ctl("delay_highpass", "HPF", 20, 20000, "exp", 1, 200, "Hz")
  tap("wiggle_depth", "Mod Depth", 0, 100, 25, 0, "%", 1e-4)
  tap("wiggle_rate", "Mod Freq", 0, 20, 2, 1, "Hz")
  pct("stereo", "Ping-Pong", 20)
  tap("delay_duck", "Ducking", 0, 100, 17, 0, "%", 0.01)
  pct("delay_series", "Delay > Reverb", 25, 100, function(v) set("rev_series", v) end)
  unsave("delay_series")
  tail("delay", 1, nil, "randomize_delay_params")
end

local PROXY = {{"rv_predelay", "rev_pre_delay", "Pre-delay"}, {"rv_lffc", "rev_lf_fc", "LPF"}, {"rv_lowtime", "rev_low_time", "Low Time"}, {"rv_midtime", "rev_mid_time", "Mid Time"}, {"rv_hfdamp", "rev_hf_damping", "Damping"}}
local ANY, MOVING = {2, 3, 4, 5}, {2, 3, 5}
local SHOWN = {rev_freeze = ANY, rev_decay = ANY, rev_pre = ANY, rev_series = ANY, delay_series = ANY, rev_damp = MOVING, rev_mdepth = MOVING, rev_mrate = MOVING, rev_shim = {3}, rev_pos = {4}, rev_size = {5}}
for _, p in ipairs(PROXY) do SHOWN[p[1]] = {1} end
local route_kind, route_mix, route_sel

local function reverb_route()
  local db, kind = get("reverb_mix"), get("rev_kind")
  local on = db > -40
  local w, sel = on and kind > 1 and 10 ^ (db / 20) or 0, math.max(kind - 2, 0)
  if (kind == 1 or not on or route_kind ~= kind) and get("rev_freeze") == 1 then set("rev_freeze", 0) end
  route_kind = kind
  if route_sel ~= sel then route_sel = sel engine.rev_sel(sel) end
  if route_mix ~= w then route_mix = w engine.rev_mix(w) end
  local sys = on and kind == 1
  params:set("reverb", sys and 2 or 1)
  if sys then params:set("rev_eng_input", db) end
end

local function reverb_show()
  local kind = get("rev_kind")
  U.menu_keep(function()
    for id, kinds in pairs(SHOWN) do
      if params.lookup[id] then
        local show = false
        for _, k in ipairs(kinds) do show = show or k == kind end
        if show then params:show(id) else params:hide(id) end
      end
    end
  end)
end

local function reverb()
  opt("rev_kind", "Type", {"system", "dattorro", "bib", "cybercity", "galactic"}, 2, function() reverb_route() reverb_show() tape.save_settings() end)
  tap("reverb_mix", "Mix", -40, 18, -40, 0, "dB", reverb_route)
  toggle("rev_freeze", "Freeze", function(v)
    if v == 1 and (get("reverb_mix") <= -40 or get("rev_kind") == 1) then set("rev_freeze", 0) else engine.rev_freeze(v) end
  end)
  ctl("rev_decay", "Decay", 0.3, 60, "exp", 0, 4, "s", function(v) engine.rev_decay(10 ^ (-0.468 / v)) end)
  pct("rev_damp", "Damping", 40, 100, function(v) engine.rev_damp(exp(-2.356194 * (1 / 30) ^ (v * 0.01))) end)
  ctl("rev_pre", "Pre Delay", 0, 250, "lin", 1, 20, "ms", 0.001)
  pct("rev_mdepth", "Mod Depth", 30)
  ctl("rev_mrate", "Mod Rate", 0.05, 5, "exp", 0, 0.5, "Hz")
  ctl("rev_shim", "Shimmer", -100, 100, "lin", 1, 50, "%", 0.01)
  params:lookup_param("rev_shim").controlspec.quantum = 0.005
  pct("rev_pos", "Position", 100)
  pct("rev_size", "Size", 100)
  local busy = false
  for _, p in ipairs(PROXY) do
    local own, id = p[1], p[2]
    if params.lookup[id] then
      local sys = params:lookup_param(id)
      params:add{type = "control", id = own, name = p[3], controlspec = sys.controlspec}
      params:set(own, sys:get(), true)
      local act = sys.action
      params:set_action(own, function(v) if not busy then busy = true sys:set(v) busy = false end end)
      sys.action = function(v)
        act(v)
        if not busy and not T.closed then params:set(own, v, true) end
      end
    end
  end
  pct("rev_series", "Delay > Reverb", 25, 100, function(v) engine.rev_series(v * 0.01) set("delay_series", v, true) end)
  for _, id in ipairs({"rev_series", "delay_series"}) do text(id, function(v) return v <= 0 and "parallel" or v >= 100 and "series" or string.format("%d%%", floor(v + 0.5)) end) end
  tail("reverb")
end

local function halo()
  pct("halo_mix", "Mix", 0)
  ctl("halo_time", "Time", 0.05, 2, "exp", 0, 0.48, "s")
  text("halo_time", function(v) return v < 1 and string.format("%d ms", floor(v * 1000 + 0.5)) or string.format("%.2f s", v) end)
  pct("halo_fb", "Feedback", 43)
  pct("halo_depth", "Depth", 46)
  ctl("halo_rate", "Rate", 0.1, 10, "exp", 0, 0.252, "Hz")
  pct("halo_sat", "Saturation", 64)
  ctl("halo_tone", "Tone", 1000, 8750, "exp", 1, 4350, "Hz")
  ctl("halo_lowcut", "Low Cut", 0, 300, "lin", 1, 40, "Hz")
  tail("halo")
end

local function shimmer()
  pct("shimmer_mix1", "Mix", 0)
  flag("shimmer_mod1", "Mix Mod")
  opt("shimmer_oct1", "Pitch Shift", {"-2 oct", "-1 oct", "0", "+1 oct", "+2 oct"}, 4, function(x) engine.shimmer_oct1(2 ^ (x - 3)) end)
  pct("pitchv1", "Variance", 2)
  ctl("lowpass1", "LPF", 20, 20000, "lin", 1, 13000, "Hz")
  ctl("hipass1", "HPF", 20, 20000, "exp", 1, 1400, "Hz")
  ctl("fbDelay1", "Delay", 0.01, 0.5, "lin", 0.01, 0.2, "s")
  pct("fb1", "Feedback", 20)
  tail("shimmer")
end

local seen = {}
local function reveal(on, ...)
  local ids = {...}
  if seen[ids[1]] == on then return end
  seen[ids[1]] = on
  U.menu_keep(function() for _, id in ipairs(ids) do if on then params:show(id) else params:hide(id) end end end)
end

local function tapes()
  flag("tape_mix", "Tape Sim", 1, function(v)
    engine.tape_mix(v - 1)
    reveal(v == 2, "tp_in", "tp_tilt", "tp_shape", "tp_flut", "tp_speed", "tp_bias", "tp_bump", "tp_freq", "tp_out")
  end)
  ctl("tp_in", "Tape Input", -24, 12, "lin", 0.5, 4, "dB", function(v) engine.tp_in(10 ^ (v / 20)) end)
  pct("tp_tilt", "Tape Tilt", 60)
  pct("tp_shape", "Tape Shape", 60)
  pct("tp_flut", "Tape Flutter", 60)
  pct("tp_speed", "Tape Flutter Speed", 40)
  pct("tp_bias", "Tape Bias", 57)
  pct("tp_bump", "Head Bump", 66)
  ctl("tp_freq", "Head Freq", 25, 200, "exp", 1, 60, "Hz")
  ctl("tp_out", "Tape Output", -24, 6, "lin", 0.5, -3, "dB", function(v) engine.tp_out(10 ^ (v / 20)) end)
  pct("reel_mix", "Saturation", 0)
  pct("sine_drive_wet", "Shaper Drive", 0)
  pct("wobble_mix", "Wobble", 0, 100, function(v)
    engine.wobble_mix(v * 0.01)
    reveal(v > 0, "wobble_amp", "wobble_rpm", "flutter_amp", "flutter_freq", "flutter_var")
  end)
  pct("wobble_amp", "Wow Depth", 20)
  ctl("wobble_rpm", "Wow Speed", 30, 90, "lin", 1, 33, "rpm")
  pct("flutter_amp", "Flutter Depth", 35)
  ctl("flutter_freq", "Flutter Speed", 3, 30, "lin", 0.01, 6, "Hz")
  ctl("flutter_var", "Flutter Var", 0.1, 10, "lin", 0.01, 2, "Hz")
  pct("genloss_mix", "More Tape", 0)
  pct("chew_depth", "Chew", 0, 50, function(v)
    engine.chew_depth(v * 0.01)
    reveal(v > 0, "chew_freq", "chew_variance")
  end)
  pct("chew_freq", "Chew Freq.", 60, 60)
  pct("chew_variance", "Chew Var.", 60, 70)
  pct("lossdegrade_mix", "Loss / Degrade", 0)
  opt("tape_pos", "Position", {"before reverb", "after reverb"}, 1)
  tail("tape", 1, function() T.rand.set("deck") T.rand.set("tape") end)
end

local function eq()
  for v = 1, 2 do
    for _, b in ipairs({{"eq_low_gain", "Bass"}, {"eq_mid_gain", "Mid"}, {"eq_high_gain", "Treble"}}) do
      local id, e = v .. b[1], engine[b[1]]
      ctl(id, v .. " " .. b[2], -1, 1, "lin", 0.01, 0, "", function(x) e(v, x * 20) end)
      text(id, function(x) return x == 0 and "0 dB" or string.format("%+.1f dB", x * 20) end)
    end
    ctl(v .. "eq_tilt", v .. " Tilt", -1, 1, "lin", 0.01, 0, "", function(x) engine.eq_tilt(v, x * 12) end)
  end
  opt("tilt_pos", "Tilt Position", {"before effects", "after effects"}, 1)
  tail("eq", 1, function() T.rand.set("eq", 1) T.rand.set("eq", 2) end)
end

local function filters_locked()
  for _, id in ipairs(FILTERS) do if get(id) ~= 2 then return false end end
  return true
end

local function filter()
  opt("filter_pos", "Position", {"before effects", "after effects"}, 1)
  for v = 1, 2 do
    ctl(v .. "cutoff", v .. " LPF", 20, 20000, "exp", 0, 20000, "Hz", function(x) engine.cutoff(v, x) end)
    ctl(v .. "hpf", v .. " HPF", 20, 20000, "exp", 0, 20, "Hz", function(x) engine.hpf(v, x) end)
    tap(v .. "lpf_gain", v .. " Q", 0, 1, 0, 1, "", function(x) engine.lpf_gain(v, 4 * x) end)
  end
  trig("resetfilters", "Reset", function() for v = 1, 2 do set(v .. "cutoff", 20000) set(v .. "hpf", 20) set(v .. "lpf_gain", 0) end end)
  tail("filter", 1, function() T.rand.filter() end, "randomizefilters")
  params:set_action("lock_filter", function(v)
    label("randomizefilters", v)
    if (v == 2) ~= filters_locked() then for _, id in ipairs(FILTERS) do set(id, v) end end
  end)
end

local FIFTHS = {{0.5, "oct down", -12}, {2 / 3, "5th down", -7}, {0.75, "4th down", -5}, {1, "unison", 0}, {4 / 3, "4th up", 5}, {1.5, "5th up", 7}, {2, "oct up", 12}}
local VOICINGS = {{0, 7, 12, 19, 24}, {0, 7, 14, 21, 28}, {0, 4, 7, 12, 16}, {0, 3, 7, 12, 15}, {0, 4, 7, 11, 14}, {0, 3, 7, 10, 14}, {0, 12, 19.0196, 24, 27.8631}, {0, 12, 24, 36, 48}}
local risen, fifth

local function scale() return obj("pitch_quantize_scale"):string() end

local function in_scale(st)
  local iv = S.intervals(scale())
  if not iv then return true end
  for i = 1, #iv do if iv[i] % 12 == st % 12 then return true end end
  return false
end

local function rise(v)
  local k = floor((v + 100) * 0.03 + 0.5) + 1
  while not in_scale(FIFTHS[k][3]) do k = k + (k > 4 and -1 or 1) end
  return FIFTHS[k]
end

local function send_rise()
  local r = rise(get("spiral_rise"))[1]
  if r ~= risen then risen = r engine.spiral_rise(r >= 1 and r * 0.5 or r - 0.5) end
end

local function tune_resonator()
  if get("resonator_mix") <= 0 then return end
  local d, iv = VOICINGS[get("resonator_voicing")], nil
  if not d then
    iv, d = S.intervals(scale()), VOICINGS[1]
    if iv then
      local n = #iv - (iv[#iv] >= 12 and 1 or 0)
      local s = math.max(n // 3, 1)
      d = {}
      for i = 0, 4 do d[i + 1] = iv[i * s % n + 1] + 12 * (i * s // n) end
    end
  end
  local f = {}
  for i = 1, 5 do f[i] = 440 * 2 ^ ((get("resonator_root") - 69 + d[i]) / 12) end
  engine.resonator_freqs(table.unpack(f))
end

local function rescale()
  send_rise()
  local f = in_scale(7)
  if f ~= fifth then fifth = f engine.glitch_ratios(0.5, f and 0.7491535 or 0.5, f and 1.4983071 or 2, 2) end
  if get("resonator_voicing") == 9 then tune_resonator() end
end

local function effects()
  group("tw_delay", "DELAY", delay)
  group("tw_reverb", "R3VERB", reverb)
  group("tw_halo", "HALO", halo)
  group("tw_shimmer", "SHIMMER", shimmer)
  group("tw_prism", "PRISM", function()
    pct("prism_mix", "Mix", 0)
    pct("prism_tone", "Tone", 50)
    pct("prism_color", "Color", 50)
    pct("prism_crisp", "Crisp", 40)
    pct("prism_motion", "Motion", 30)
    ctl("prism_ring", "Ring", 0.05, 4, "exp", 0, 1, "s")
    tail("prism")
  end)
  group("tw_drive", "DRIVE", function()
    pct("analogdrive_mix", "Mix", 0)
    flag("analogdrive_mod", "Mix Mod")
    pct("analogdrive_drive", "Drive", 60)
    pct("analogdrive_tone", "Tone", 65)
    pct("analogdrive_mode", "Style", 40)
    tail("drive")
  end)
  group("tw_fuzz", "FUZZ", function()
    pct("fuzz_mix", "Mix", 0)
    pct("fuzz_gain", "Gain", 60)
    pct("fuzz_bias", "Bias", 30)
    pct("fuzz_octave", "Sub Octave", 0)
    pct("fuzz_up", "Octave Up", 0)
    pct("fuzz_tone", "Tone", 50)
    tail("fuzz")
  end)
  group("tw_tape", "TAPE", tapes)
  group("tw_eq", "EQ", eq)
  group("tw_filter", "FILTER", filter)
  group("tw_stereo", "STEREO", function()
    ctl("Width", "Stereo Width", 0, 200, "lin", 2, 100, "%", function(v) engine.width(v * 0.01) end)
    flag("haas", "Haas Effect")
    flag("binaural", "Binaural Pan")
    tap("rspeed", "Rotation", 0, 1, 0, 1, "Hz")
    flag("monobass_mix", "Mono Bass")
    tail("stereo")
  end)
  group("tw_chorus", "CHORUS", function()
    ctl("dimension_mix", "Dimension", 0, 100, "lin", 2, 0, "%", 0.01)
    pct("stchorus_mix", "Stereo Chorus", 0)
    pct("vibe_mix", "Vibe", 0, 100, function(v)
      engine.vibe_mix(v * 0.01)
      reveal(v > 0, "vibe_drift")
    end)
    pct("vibe_drift", "Vibe Drift", 50)
    tail("chorus")
  end)
  group("tw_bitcrush", "BITCRUSH", function()
    tap("bitcrush_mix", "Mix", 0, 100, 0, 0, "%", 0.01)
    flag("bitcrush_mod", "Mix Mod")
    tap("bitcrush_rate", "Rate", 1, 48000, 4500, 3, "Hz")
    tap("bitcrush_bits", "Bits", 1, 24, 14, 1)
    tail("bitcrush")
  end)
  group("tw_reso", "RESONATE", function()
    pct("resonator_mix", "Mix", 0, 100, function(v) engine.resonator_mix(v * 0.01) tune_resonator() end)
    opt("resonator_type", "Type", {"sines", "strings"}, 1)
    ctl("resonator_decay", "Decay", 0.01, 5, "exp", 0, 2, "s")
    params:add_number("resonator_root", "Root", 24, 128, 28, function(p) return require("musicutil").note_num_to_name(floor(p:get() + 0.5), true) end)
    params:set_action("resonator_root", tune_resonator)
    ctl("resonator_tone", "LPF", 200, 16000, "exp", 0, 8000, "Hz")
    opt("resonator_voicing", "Voicing", {"5th+oct", "fifths", "major", "minor", "maj7", "min7", "harmonic", "octaves", "scale"}, 2, tune_resonator)
    tail("reso")
  end)
  group("tw_wavefold", "WAVEFOLD", function()
    pct("wavefold_mix", "Mix", 0)
    pct("wavefold_drive", "Drive", 75)
    pct("wavefold_sym", "Symmetry", 0)
    tail("wavefold")
  end)
  group("tw_ringmod", "RINGMOD", function()
    pct("ringmod_mix", "Mix", 0)
    ctl("ringmod_rate", "Freq", 0.1, 4000, "exp", 0, 800, "Hz")
    pct("ringmod_sweep", "Sweep", 30)
    tail("ringmod")
  end)
  group("tw_spiral", "SPIRAL", function()
    local DIVS = {0.125, 1 / 6, 0.25, 1 / 3, 0.5, 0.75, 1, 1.5}
    pct("spiral_mix", "Mix", 0)
    opt("spiral_div", "Division", {"1/32", "1/16T", "1/16", "1/8T", "1/8", "1/8.", "1/4", "1/4."}, 5, function(v) engine.spiral_bpm(clock.get_tempo()) engine.spiral_div(DIVS[v]) end)
    pct("spiral_feedback", "Feedback", 50)
    ctl("spiral_rise", "Rise", -100, 100, "lin", 1, -67, "%", send_rise)
    text("spiral_rise", function(v) return rise(v)[2] end)
    pct("spiral_glide", "Glide", 50)
    pct("spiral_span", "Span", 50)
    pct("spiral_tone", "Tone", 50)
    pct("spiral_spin", "Spin", 40)
    clock.tempo_change_handler = function(bpm) engine.spiral_bpm(bpm) end
    tail("spiral")
  end)
  group("tw_sub", "OCTAVER", function()
    pct("super_mix", "Up", 0)
    pct("sub_mix", "Down", 0)
    pct("sub_detune", "Detune", 65)
    tail("sub")
  end)
  group("tw_bass", "SUB BASS", function()
    pct("bass_mix", "Mix", 0)
    opt("bass_note", "Note", {"follow", "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"}, 1)
    ctl("bass_range", "Range", 25, 60, "lin", 1, 34, "Hz", 1)
    text("bass_range", function(v) return string.format("%d-%d Hz", floor(v + 0.5), floor(v * 2 + 0.5)) end)
    pct("bass_punch", "Punch", 40)
    pct("bass_growl", "Growl", 40)
    pct("bass_length", "Length", 30)
    pct("bass_glide", "Glide", 25)
    tail("bass")
  end)
  group("tw_ott", "MULTIBAND", function()
    pct("ott_mix", "Comp", 0)
    tail("ott")
  end)
  group("tw_max", "MAXIMIZER", function()
    pct("max_high", "Process", 0)
    pct("max_low", "Lo Contour", 0)
    tail("max")
  end)
  group("tw_ws", "WAVESETS", function()
    pct("ws_mix", "Mix", 0)
    pct("ws_size", "Size", 30)
    ctl("ws_repeat", "Repeat", 1, 16, "lin", 1, 6, "")
    pct("ws_shuffle", "Shuffle", 30)
    pct("ws_flip", "Flip", 25)
    pct("ws_pitch", "Pitch", 35)
    pct("ws_skip", "Skip", 0)
    pct("ws_melt", "Melt", 30)
    pct("ws_grit", "Grit", 20)
    tail("ws")
  end)
  group("tw_spec", "SPECTRAL", function()
    pct("spec_mix", "Mix", 0, 100, function(v)
      engine.spec_mix(v * 0.01)
      if v <= 0 and get("spec_freeze") == 1 then set("spec_freeze", 0) end
    end)
    pct("spec_blur", "Blur", 60)
    pct("spec_thin", "Thin", 20)
    pct("spec_scatter", "Scatter", 40)
    toggle("spec_freeze", "Freeze", function(v)
      if v == 1 and get("spec_mix") <= 0 then set("spec_freeze", 0) else engine.spec_freeze(v) end
    end)
    tail("spec")
  end)
  group("tw_remap", "REMAP", function()
    pct("remap_mix", "Mix", 0)
    ctl("remap_stretch", "Stretch", -200, 200, "lin", 1, -100, "%", 0.01)
    text("remap_stretch", function(v) return ({[-100] = "mirror", [0] = "one note", [100] = "normal"})[v // 1] or string.format("%d %%", v // 1) end)
    ctl("remap_center", "Center", 36, 84, "lin", 0.5, 62, "")
    text("remap_center", function(v)
      local note, a = require("musicutil").note_num_to_name, v // 1
      return v - a < 0.25 and note(a, true) or note(a, true) .. "/" .. note(a + 1, true)
    end)
    tail("remap")
  end)
  group("tw_glitch", "GLITCH", function()
    pct("glitch_ratio", "Glitch", 0, 100, function(v) engine.glitch_ratio((v * 0.01) ^ 2) end)
    pct("glitch_mix", "Mix", 100)
    ctl("glitch_min_length", "Min Length", 10, 500, "lin", 1, 75, "ms", 0.001)
    ctl("glitch_max_length", "Max Length", 20, 500, "lin", 1, 200, "ms", 0.001)
    ctl("glitch_maxstutters", "Max Stutters", 2, 20, "lin", 1, 5, "")
    pct("glitch_reverse", "Reverse Prob", 0)
    pct("glitch_pitch", "Pitch Prob", 0)
    ctl("glitch_gate", "Gate", 5, 100, "lin", 1, 100, "%", 0.01)
    pct("glitch_decay", "Decay", 0)
    tail("glitch")
  end)
  for id in ([[delay_mix reverb_mix halo_mix shimmer_mix1 prism_mix ws_mix spec_mix remap_mix analogdrive_mix fuzz_mix reel_mix sine_drive_wet wobble_mix genloss_mix chew_depth lossdegrade_mix
  rspeed dimension_mix stchorus_mix vibe_mix bitcrush_mix resonator_mix wavefold_mix ringmod_mix spiral_mix sub_mix super_mix bass_mix ott_mix max_high max_low glitch_ratio glitch_mix]]):gmatch("%S+") do
    local p, low = params:lookup_param(id), id == "reverb_mix" and -40 or 0
    local str = p.string
    p.string = function(q) return q:get() <= low and "OFF" or str(q) end
  end
end

local function areas()
  for v = 1, 2 do trig("randomize_voice" .. v, "RaNd0m1ze! " .. v, function() T.control.shuffle(v) end) end
  trig("undo_action", "UNDO", T.undo.undo)
  trig("redo_action", "REDO", T.undo.redo)
  ctl("roll_amt", "Roll Amount", 1, 100, "lin", 1, 100, "%", function(v) T.amt = v * 0.01 end)
  text("roll_amt", function(v) return v >= 100 and "full" or string.format("%d%%", floor(v + 0.5)) end)
  local STEPS = {20, 300, 800}
  opt("steps", "Roll Time", {"short", "medium", "long"}, 1, function(v) T.steps = STEPS[v] end)
  sep()
  for id, name, def in ("tune=tune=1 motion=motion=1 texture=texture=1 granular=granular=1 lfo=LFOs=1 eq=EQ=1 filter=filter=1 effects=effects=1 others=more effects=1 mixes=effect mix=1"):gmatch("(%l+)=([%a ]-)=(%d)") do
    opt("roll_" .. id, name, {"roll", "hold"}, tonumber(def), false)
  end
end

local function evolve()
  toggle("evolution", "Evolve!", function(v) T.rand.evolve(v == 1) end)
  pct("evolution_range", "Evolution Range", 10, 100, T.rand.set_range)
  local RATES = {0.5, 1.5, 4, 8, 15, 30}
  opt("evolution_rate", "Evolution Rate", {"slowest", "slow", "moderate", "medium", "fast", "crazy"}, 2, function(v) T.rand.set_rate(RATES[v]) end)
  sep()
  for id, name, def in ("granular=Granular=2 delay=Delay=1 reverb=Reverb=1 tape=Tape=2 shimmer=Shimmer=2 eq=EQ=2 bitcrush=Bitcrush=2 glitch=Glitch=2 ringmod=Ringmod=2 drive=Drive=2 fuzz=Fuzz=2 sub=Octaver=2 bass=Bass=2 spiral=Spiral=2 halo=Halo=2 prism=Prism=2 ws=Wavesets=2 spec=Spectral=2 remap=Remap=2"):gmatch("(%w+)=(%w+)=(%d)") do
    flag("evolve_" .. id, "Evolve " .. name, tonumber(def), false)
  end
end

local function copy_voice(from, to)
  T.pos[to] = T.pos[from]
  lfo.copy_voice(from, to, function()
    for _, k in ipairs(T.morph.voice) do set(to .. k, k == "pan" and -get(from .. k) or get(from .. k)) end
  end)
end

local function symmetry()
  toggle("symmetry", "Symmetry", function(v) lfo.symmetry(v == 1) end)
  sep("Copy")
  local WAYS = {{1, 2, " 1 → 2"}, {2, 1, " 1 ← 2"}}
  for _, w in ipairs(WAYS) do trig("copy_" .. w[1] .. "_to_" .. w[2], "Params" .. w[3], function() copy_voice(w[1], w[2]) end) end
  for _, w in ipairs(WAYS) do
    trig("copy_buffer_" .. w[1] .. "_to_" .. w[2], "Sample" .. w[3], function()
      local f = params:get(w[1] .. "sample")
      if tape.usable(f) and f ~= T.LIVE then tape.put(w[2], f) end
    end)
  end
end

local function locks()
  for v = 1, 2 do
    for id, name, def in ("jitter=Jitter=1 size=Size=1 density=Density=1 spread=Spread=1 pitch=Pitch=1 speed=Speed=1 seek=Seek=1 pan=Pan=1 cutoff=LPF=1 hpf=HPF=1"):gmatch("(%w+)=(%w+)=(%d)") do
      flag(v .. "lock_" .. id, v .. " Lock " .. name, tonumber(def), false)
    end
  end
  for _, id in ipairs(FILTERS) do params:set_action(id, function() set("lock_filter", filters_locked() and 2 or 1) end) end
end

local function limits()
  for v = 1, 2 do
    params:add_separator("Voice " .. v)
    for _, l in ipairs({{"jitter", 0, 999999, 0, 4999, 5, "ms"}, {"size", 20, 999, 40, 999, 5, "ms"}, {"density", 0.1, 250, 0.25, 50, 5, "Hz"}, {"spread", 0, 100, 0, 100, 0, "%"}, {"pitch", -48, 48, -31, 31}, {"speed", -2, 2, -0.1, 0.25, 0, "x"}, {"seek", 0, 100, 0, 100, 0, "%"}}) do
      for i, side in ipairs({"min", "max"}) do
        local id, name = v .. side .. "_" .. l[1], v .. " " .. l[1] .. " (" .. side .. ")"
        if l[6] then tap(id, name, l[2], l[3], l[3 + i], l[6], l[7], lfo.limits_changed)
        else ctl(id, name, l[2], l[3], "lin", 1, l[3 + i], "st", lfo.limits_changed) end
      end
    end
  end
end

local function midi_sync()
  local m = T.midi
  flag("midi_gate", "Drone Mode", 2, m.refresh)
  opt("midi_voice_mode", "MIDI control", {"both", "paraphonic", "voice 1", "voice 2"}, 2, m.refresh)
  ctl("midi_attack", "Attack", 0.001, 20, "exp", 0, 2.5, "s", m.push_ad)
  ctl("midi_decay", "Release", 0.005, 20, "exp", 0, 5, "s", m.push_ad)
  flag("midi_velocity", "Velocity", 2, function(v) if v == 1 then engine.vel_amp(1, 1) engine.vel_amp(2, 1) end end)
  opt("midi_cc1_dest", "Mod Wheel to", {"OFF", "morph", "reverb", "delay"}, 2, false)
  local devs, chans = {}, {"all"}
  for i = 1, 16 do
    devs[i], chans[i + 1] = i .. ": " .. (midi.vports[i] and midi.vports[i].name or "none"):sub(1, 14), tostring(i)
  end
  opt("midi_device", "MIDI Device", devs, 1, m.set_device)
  opt("midi_channel", "MIDI Channel", chans, 1, function(v) m.set_channel(v - 1) end)
  params:add_number("midi_bend", "Bend Range", 0, 24, 2, function(p) return p:get() .. " st" end)
  params:set_action("midi_bend", m.set_bend_range)
  sep()
  T.clocksync.add_params()
  flag("midi_transport", "Transport", 2, false)
  sep()
  lock("lock_sync")
end

local function other()
  toggle("dry_mode", "Dry Mode", function(x) T.dry.all(x == 1) end)
  for v = 1, 2 do trig("randomtape" .. v, "Random Tape " .. v, function() tape.random(v) end) end
  trig("unload_all", "Unload All Audio", function()
    for v = 1, 2 do
      set(v .. "seek", 0)
      set(v .. "live_input", 0)
      set(v .. "live_direct", 0)
      params:set(v .. "sample", "-")
      T.audio[v], T.pos[v] = false, 0
      T.ui.live_reset(v)
    end
    engine.unload_all()
    T.autopan()
  end)
  flag("norm_load", "Normalize Load", 2)
  flag("limiter", "Output Limiter", 2)
  opt("grain_limit", "Grain Limit", {"64", "128", "256", "OFF"}, 2, function(x) engine.grain_budget(({64, 128, 256, 1e6})[x]) end)
  toggle("global_pitch_size_density_link", "Linked Mode", function(v) if v == 1 then T.control.link_base(1) T.control.link_base(2) end end)
  trig("check_update", "Check for Updates", function() U.menu_close() T.installer.check(true) end)
  flag("auto_update", "Auto Update Check", 1, false)
  unsave("auto_update", "rev_freeze", "spec_freeze", "lfo_manual", "grain_limit")
  sep()
  for v = 1, 2 do
    tap(v .. "volume", v .. " volume", -70, 6, -20, 0, "dB", function() T.vol_dirty = true end)
    tap(v .. "pan", v .. " pan", -100, 100, 0, 0, "%", function(x) engine.pan(v, x * 0.01) end)
    tap(v .. "speed", v .. " speed", -2, 2, 0, 0, nil, function(x)
      engine.speed(v, math.abs(x) < 0.01 and 0 or T.dry.direct and x or x * T.clocksync.speed_scale())
    end)
    tap(v .. "density", v .. " density", 0.1, 250, v == 1 and 5 or 2.5, 5, nil, function(x) engine.density(v, T.clocksync.density(v) or x) end)
    ctl(v .. "pitch", v .. " pitch", -48, 48, "lin", 1, 0, "st", function(x) engine.pitch_offset(v, 2 ^ (S.quantize(x, scale()) / 12) * T.arp.ratio(v) * T.midi.bend(v)) end)
    tap(v .. "jitter", v .. " jitter", 0, 999900, 250, 10, "ms", function(x) engine.jitter(v, x * 0.001) end)
    tap(v .. "size", v .. " size", 20, 5000, v == 1 and 500 or 1000, 1, "ms", function(x) engine.size(v, T.arp.size(v, x) * 0.001) end)
    tap(v .. "spread", v .. " spread", 0, 100, 75, 0, "%", function(x) engine.spread(v, x * 0.01) end)
    ctl(v .. "seek", v .. " seek", 0, 100, "lin", 0.01, 0, "%", function(x) engine.seek(v, x * 0.01) end)
    unsave(v .. "seek")
  end
end

function P.add()
  T.sys = {}
  for _, p in ipairs(params.params) do if p.id then T.sys[p.id] = true end end
  for id in ([[arp_steps arp_mode arp_twin arp_octaves midi_device midi_channel delay_series rev_freeze spec_freeze auto_update lfo_manual grain_limit limiter binaural rev_kind]]):gmatch("%S+") do T.sys[id] = true end
  input()
  local first = #params.params + 1
  params:add_separator("fx_active", " ")
  trig("do_fx_clear", "Clear All", fx.clear)
  params:add_separator("Settings")
  group("GRANULAR", "GRANULAR", granular)
  group("LFO", "LFO", lfos)
  local split = #params.params + 1
  effects()
  fx.order_init(first, split, #params.params)
  group("EVOLVE", "EVOLVE", evolve)
  group("SYMMETRY", "SYMMETRY", symmetry)
  group("LOCKING", "LOCKING", locks)
  group("LIMITS", "LIMITS", limits)
  group("ACTIONS", "ACTIONS", function()
    trig("macro_more", "More+", function() T.control.macro(1.5) end)
    trig("macro_less", "Less-", function() T.control.macro(0.66) end)
  end)
  group("MORPHING", "MORPHING", function()
    flag("scene_mode", "Morph Mode", 1, function(v) T.morph.enable(v == 2) end)
    pct("morph_amount", "Morph", 0, 100, T.morph.set_amount)
    params:add{type = "trigger", id = "save_to_scene1", name = "Morph Target A", action = function() T.morph.store(1) end}
    params:add{type = "trigger", id = "save_to_scene2", name = "Morph Target B", action = function() T.morph.store(2) end}
    params:add{type = "trigger", id = "delete_morph_data", name = "Delete Morph Data", action = T.morph.clear}
  end)
  group("PITCH", "PITCH", function()
    opt("pitch_quantize_scale", "Pitch Quantize", {"OFF", "major", "minor", "dorian", "phrygian", "lydian", "mixolydian", "locrian", "major pent.", "minor pent.", "blues", "whole tone"}, 2, function()
      rescale()
      for v = 1, 2 do set(v .. "pitch", S.quantize(get(v .. "pitch"), scale())) end
    end)
    opt("pitch_lag", "Pitch Lag", {"OFF", "very small", "small", "medium", "high", "very high"}, 1, function(v)
      for t = 1, 2 do engine.pitch_lag(t, v > 1 and 2 ^ (v - 2) or 0) end
    end)
    sep()
    lock("lock_pitch")
  end)
  group("MIDI/SYNC", "MIDI/SYNC", midi_sync)
  group("ARP!", "ARP!", T.arp.add_params)
  group("BOUNCE", "BOUNCE", function()
    trig("bounce", "Bounce!", tape.bounce)
    opt("bounce_mode", "Bounce to", {"voice 1", "in place"}, 1, false)
    opt("bounce_source", "Source", {"dry", "final mix"}, 2, false)
    opt("bounce_volume", "Volume", {"pre", "post"}, 1, false)
    tap("bounce_length", "Length", 0.1, 60, 5, 0, "s", false)
    tap("bounce_xfade", "Crossfade", 0, 5, 1, 0, "s", false)
    opt("bounce_reset", "Reset After", {"OFF", "voice 1", "voice 2", "both"}, 2, false)
    sep()
    trig("delete_unused_bounces", "Delete Unused Files", tape.clean)
  end)
  group("RANDOMIZE", "RANDOMIZE", areas)
  group("OTHER", "OTHER", other)
  T.sticky = {}
  for _, p in ipairs(params.params) do
    local id = p.id
    if id and (id == "steps" or id:find("^roll_")) then T.sys[id], T.sticky[#T.sticky + 1] = true, id
    elseif id and id:find("^[12]?lock_") then T.sys[id] = true end
  end
  params:bang()
  for id, v in pairs({rv_predelay = 20, rv_lffc = 50, rv_lowtime = 0.1, rv_midtime = 11, rv_hfdamp = 4500}) do set(id, v) end
  T.presets.record_defaults()
end

return P
