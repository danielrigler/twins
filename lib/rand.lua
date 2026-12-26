local T = twins
local U = T.utils
local get, set, obj, rnd, clamp, random, exp = U.get, U.set, U.obj, U.rnd, util.clamp, math.random, math.exp
local R = {}
local LOCK = {}

local EVOLVE = {
  {"granular", nil, "direction_mod=100,0,100 size_variation=100,0,100 amp_randomize=100,0,100 density_mod_amt=100,0,100 subharmonics_1=1,0,1 subharmonics_2=1,0,1 subharmonics_3=1,0,1 overtones_1=1,0,1 overtones_2=1,0,1 ratcheting_prob=25,0,100", true},
  {"eq", nil, "eq_low_gain=.4,-1,1 eq_mid_gain=.4,-1,1 eq_high_gain=.4,-1,1", true},
  {"delay", "delay_mix", "delay_feedback=100,0,100 stereo=100,0,100 wiggle_depth=40,0,100 wiggle_rate=6,0,6 delay_lowpass=10000,500,20000 delay_highpass=250,20,20000"},
  {"reverb", "reverb_mix", "rev_pre_delay=20,0,100 rev_lf_fc=300,50,1000 rev_low_time=3,.1,10 rev_mid_time=9,1,16 rev_hf_damping=7000,1500,12000 rev_decay=4,.3,30 rev_damp=30,0,100 rev_mdepth=40,0,100 rev_mrate=1,.05,3 rev_shim=50,-100,100 rev_pos=15,0,100"},
  {"tape", "wobble_mix", "wobble_amp=100,0,100 wobble_rpm=90,30,90 flutter_amp=100,0,100 flutter_freq=30,3,30 flutter_var=10,.1,10"},
  {"tape", "chew_depth", "chew_freq=50,1,60 chew_variance=50,0,70"},
  {"shimmer", "shimmer_mix1", "pitchv1=4,0,4 lowpass1=10000,100,20000 hipass1=4000,20,4000 fb1=70,0,85 fbDelay1=.5,.02,1"},
  {"bitcrush", "bitcrush_mix", "bitcrush_rate=5500,2000,5500 bitcrush_bits=2,10,16"},
  {"glitch", "glitch_ratio", "glitch_mix=40,0,100 glitch_min_length=100,10,150 glitch_max_length=100,50,300 glitch_maxstutters=5,2,20 glitch_reverse=50,0,100 glitch_pitch=50,0,100"},
  {"ringmod", "ringmod_mix", "ringmod_sweep=40,0,100"},
  {"drive", "analogdrive_mix", "analogdrive_drive=30,0,100 analogdrive_tone=30,0,100 analogdrive_mode=40,0,100"},
  {"fuzz", "fuzz_mix", "fuzz_gain=30,0,100 fuzz_bias=40,0,100 fuzz_octave=30,0,100 fuzz_up=30,0,100 fuzz_tone=30,0,100"},
  {"sub", "sub_mix", "sub_detune=40,0,100"},
  {"bass", "bass_mix", "bass_growl=40,0,100 bass_punch=40,0,100 bass_length=30,0,70"},
  {"spiral", "spiral_mix", "spiral_feedback=30,0,95 spiral_glide=40,0,100 spiral_span=40,0,100 spiral_tone=40,0,100 spiral_spin=40,0,100"},
  {"halo", "halo_mix", "halo_fb=40,0,95 halo_depth=50,0,100 halo_sat=40,0,100 halo_tone=3000,1000,8750"},
  {"prism", "prism_mix", "prism_tone=40,0,100 prism_color=40,0,100"},
  {"ws", "ws_mix", "ws_size=50,0,100 ws_repeat=6,1,16 ws_shuffle=60,0,100 ws_flip=60,0,100 ws_pitch=60,0,100 ws_melt=60,0,100 ws_grit=40,0,80"},
  {"spec", "spec_mix", "spec_blur=50,0,90 spec_thin=50,0,90 spec_scatter=60,0,100"},
  {"remap", "remap_mix", "remap_stretch=15,-200,200"}}
for _, g in ipairs(EVOLVE) do LOCK[g[1]] = "lock_" .. g[1] end

local evo, range, met, on, period = nil, 0.1, metro.init(), false, 1 / 1.5

local function center(e, v)
  e.c, e.d, e.v, e.seen = v, 0, 0, nil
  if v < e.lo then e.lo = v elseif v > e.hi then e.hi = v end
end

local function build()
  evo = {}
  local by = {}
  for _, g in ipairs(EVOLVE) do
    local gate = g[2] and obj(g[2])
    for id, s, lo, hi in g[3]:gmatch("([%w_]+)=([^,]+),([^,]+),(%S+)") do
      for v = 1, g[4] and 2 or 1 do
        local name = g[4] and v .. id or id
        local o = obj(name)
        if o then
          local e = {o = o, group = g[1], key = "evolve_" .. g[1], gate = gate, off = g[2] == "reverb_mix" and -40 or 0, span = tonumber(s), lo = tonumber(lo), hi = tonumber(hi), keep = rnd(0.92, 0.98), turn = rnd(0.03, 0.08)}
          center(e, o:get())
          evo[#evo + 1], by[name] = e, e
          if v == 2 and g[4] then by["1" .. id].twin, e.follow = e, true end
        end
      end
    end
  end
end

local function drift(e)
  local o, cur, m = e.o, e.o:get(), e.span * range
  if e.seen and cur ~= e.seen then center(e, cur) end
  local v = random() < e.turn and rnd(-m, m) / 50 or e.v
  v = v * e.keep + (random() * 2 - 1) * m / 30
  local d = clamp(e.d + v, -m, m)
  local x = e.c + d
  if x < e.lo or x > e.hi then
    x = clamp(x, e.lo, e.hi)
    d, v = x - e.c, -v * rnd(0.3, 0.7)
  end
  e.v, e.d = v, d
  if x ~= cur then o:set(x) end
  e.seen = o:get()
end

local function evolve()
  local sym, open = get("symmetry") == 1, {}
  for k, id in pairs(LOCK) do open[k] = get(id) ~= 2 end
  for i = 1, #evo do
    local e = evo[i]
    if open[e.group] and get(e.key) == 2 and not (e.gate and e.gate:get() <= e.off) and not (sym and e.follow) then
      drift(e)
      if sym and e.twin then e.twin.o:set(e.seen) center(e.twin, e.seen) end
    end
  end
end

function R.evolve(run)
  if run == on then return end
  on = run
  if on then
    build()
    met.time, met.event = period, evolve
    U.start(met)
  else U.stop(met) end
end
function R.recenter() if on then for i = 1, #evo do center(evo[i], evo[i].o:get()) end end end
function R.set_range(p) range = clamp(p * 0.01, 0.001, 1) end
function R.set_rate(hz) period = 1 / hz if on then met.time = period end end

local function int(a, b) return function() return random(a, b) end end
local function flt(a, b) return function() return rnd(a, b) end end
local function pow(a, b) return function() return a * b ^ random() end end
local function kind(...) local k = {} for _, i in ipairs({...}) do k[i] = true end return function() return k[get("rev_kind")] end end
local function free() return get("clock_sync") ~= 2 end
local sys, plate, city, bib, moving, space = kind(1), kind(2, 3, 4, 5), kind(4), kind(3), kind(2, 3, 5), kind(5)
local STEP = true
local bits = 0
local function any(n) return function() bits = random((1 << n) - 1) end end
local function few(n, most) return function() bits = 0 for _ = 1, random(most) do bits = bits | 1 << random(0, n - 1) end end end
local function some(k, roll, a, b, off) return function()
  if roll then roll() end
  return bits >> (k - 1) & 1 == 1 and random(a, b) or off or 0
end end
local function pick(...)
  local t = {...}
  return function() return t[random(#t)] end
end

local SETS = {
  tape = {"lock_tape", {"wobble_amp", 0.75, 20, int(5, 50)}, {"wobble_rpm", 0.75, 33, int(30, 60)}, {"flutter_amp", 0.75, 35, int(10, 60)}, {"flutter_freq", 0.75, 6, pow(3, 4)}, {"flutter_var", 0.75, 2, pow(0.5, 8)}},
  deck = {"lock_tape", {"tape_mix", 1, 1, some(1, few(7, 3), 2, 2, 1), STEP}, {"reel_mix", 1, 0, some(2, nil, 5, 25)}, {"sine_drive_wet", 1, 0, some(3, nil, 3, 9)}, {"wobble_mix", 1, 0, some(4, nil, 10, 50)},
    {"genloss_mix", 1, 0, some(5, nil, 10, 50)}, {"chew_depth", 1, 0, some(6, nil, 10, 35)}, {"lossdegrade_mix", 1, 0, some(7, nil, 10, 40)}, {"tp_tilt", 0.75, 60, int(30, 85)}, {"tp_shape", 0.75, 60, int(30, 85)}, {"tp_flut", 0.75, 60, int(20, 90)},
    {"tp_speed", 0.75, 40, int(15, 80)}, {"tp_bias", 0.75, 57, int(35, 75)}, {"tp_bump", 0.75, 66, int(30, 95)}, {"tp_freq", 0.75, 60, pow(40, 3)}, {"chew_freq", 0.75, 60, int(20, 60)}, {"chew_variance", 0.75, 60, int(20, 70)}},
  delay = {"lock_delay", {"delay_time", 0.75, 0.5, flt(0.1, 1), STEP, free}, {"delay_feedback", 1, 35, int(5, 90)}, {"stereo", 1, 20, int(0, 100)}, {"delay_lowpass", 0.6, 5000, int(400, 16000)}, {"delay_highpass", 0.6, 200, int(20, 800)}, {"wiggle_depth", 0.3, 20, int(0, 100), STEP}, {"wiggle_rate", 0.75, 2, flt(0.4, 4)}},
  reverb = {"lock_reverb", {"rev_pre_delay", 0.5, 20, int(20, 100), STEP, sys}, {"rev_lf_fc", 0.5, 50, int(50, 1000), nil, sys}, {"rev_low_time", 0.5, 0.1, flt(0.1, 9), nil, sys}, {"rev_mid_time", 0.5, 11, flt(1, 16), nil, sys}, {"rev_hf_damping", 0.5, 4500, int(1500, 12000), nil, sys},
    {"rev_decay", 0.5, 4, flt(1.5, 12), nil, plate}, {"rev_damp", 0.5, 40, int(10, 70), nil, moving}, {"rev_pre", 0.5, 20, int(0, 80), STEP, plate}, {"rev_mdepth", 0.3, 30, int(10, 70), nil, moving}, {"rev_mrate", 0.3, 0.5, flt(0.2, 1.5), nil, moving}, {"rev_shim", 0.5, 50, int(0, 70), nil, bib}, {"rev_pos", 0.5, 100, int(20, 100), nil, city}, {"rev_size", 0.5, 100, int(40, 100), nil, space}},
  shimmer = {"lock_shimmer", {"shimmer_oct1", 0.15, 4, int(3, 5), STEP}, {"pitchv1", 0.5, 0, int(0, 2), STEP}, {"lowpass1", 0.5, 13000, int(5000, 15000)}, {"hipass1", 0.5, 1300, int(300, 1600)}, {"fb1", 0.3, 20, int(10, 35)}, {"fbDelay1", 0.3, 0.2, flt(0.1, 0.3)}},
  halo = {"lock_halo", {"halo_time", 0.5, 0.48, flt(0.3, 0.7), STEP, free}, {"halo_fb", 0.75, 43, int(25, 60)}, {"halo_depth", 0.75, 46, int(20, 70)}, {"halo_rate", 0.5, 0.25, pow(0.15, 8)}, {"halo_sat", 0.5, 64, int(30, 85)}, {"halo_tone", 0.5, 4350, pow(2500, 2.6)}, {"halo_lowcut", 0.3, 40, int(20, 120)}},
  prism = {"lock_prism", {"prism_tone", 0.75, 50, int(20, 90)}, {"prism_color", 0.75, 50, int(0, 100)}, {"prism_crisp", 0.75, 40, int(10, 80)}, {"prism_motion", 0.75, 30, int(10, 80)}, {"prism_ring", 0.5, 1, pow(0.2, 12.5)}},
  drive = {"lock_drive", {"analogdrive_drive", 0.75, 60, int(15, 90)}, {"analogdrive_tone", 0.75, 65, int(30, 90)}, {"analogdrive_mode", 1, 40, int(0, 100)}},
  fuzz = {"lock_fuzz", {"fuzz_gain", 0.75, 60, int(20, 90)}, {"fuzz_bias", 0.75, 30, int(0, 85)}, {"fuzz_octave", 0.4, 0, int(10, 60)}, {"fuzz_up", 0.4, 0, int(10, 60)}, {"fuzz_tone", 0.75, 50, int(15, 85)}},
  stereo = {"lock_stereo", {"Width", 0.75, 100, int(60, 180)}, {"haas", 0.3, 1, pick(2), STEP}, {"rspeed", 0.4, 0, pow(0.03, 10)}},
  chorus = {"lock_chorus", {"dimension_mix", 1, 0, some(1, any(3), 20, 70)}, {"stchorus_mix", 1, 0, some(2, nil, 20, 70)}, {"vibe_mix", 1, 0, some(3, nil, 20, 70)}, {"vibe_drift", 0.75, 50, int(20, 80)}},
  bitcrush = {"lock_bitcrush", {"bitcrush_rate", 0.75, 4500, pow(2000, 12)}, {"bitcrush_bits", 0.75, 14, int(6, 16)}},
  reso = {"lock_reso", {"resonator_type", 1, 1, int(1, 2), STEP}, {"resonator_decay", 0.75, 2, pow(0.3, 10)}, {"resonator_root", 1, 28, pick(28, 35, 40, 47, 52), STEP}, {"resonator_tone", 0.75, 8000, int(2000, 14000)}, {"resonator_voicing", 1, 2, int(1, 9), STEP}},
  wavefold = {"lock_wavefold", {"wavefold_drive", 1, 75, int(30, 90)}, {"wavefold_sym", 0.5, 0, int(5, 50)}},
  ringmod = {"lock_ringmod", {"ringmod_rate", 1, 800, pow(5, 300)}, {"ringmod_sweep", 0.75, 30, int(0, 60)}},
  spiral = {"lock_spiral", {"spiral_div", 0.75, 5, int(3, 7), STEP}, {"spiral_feedback", 0.75, 50, int(20, 70)}, {"spiral_rise", 0.75, -67, int(-100, 100), STEP}, {"spiral_glide", 0.75, 50, int(0, 60)}, {"spiral_span", 0.75, 50, int(20, 80)}, {"spiral_tone", 0.75, 50, int(30, 80)}, {"spiral_spin", 0.75, 40, int(20, 80)}},
  sub = {"lock_sub", {"super_mix", 1, 0, some(1, any(2), 10, 40)}, {"sub_mix", 1, 0, some(2, nil, 10, 45)}, {"sub_detune", 0.75, 65, int(30, 90)}},
  bass = {"lock_bass", {"bass_range", 0.5, 34, int(28, 45)}, {"bass_punch", 0.75, 40, int(0, 90)}, {"bass_growl", 0.75, 40, int(10, 85)}, {"bass_length", 0.75, 30, int(10, 60)}, {"bass_glide", 0.75, 25, int(0, 70)}},
  ott = {"lock_ott", {"ott_mix", 1, 0, int(10, 50)}},
  max = {"lock_max", {"max_high", 1, 0, some(1, any(2), 15, 50)}, {"max_low", 1, 0, some(2, nil, 10, 45)}},
  ws = {"lock_ws", {"ws_size", 1, 30, int(5, 90)}, {"ws_repeat", 1, 6, int(2, 12)}, {"ws_shuffle", 0.75, 30, int(0, 80)}, {"ws_flip", 0.75, 25, int(0, 70)}, {"ws_pitch", 0.75, 35, int(0, 70)}, {"ws_skip", 0.3, 0, int(5, 25)}, {"ws_melt", 0.75, 30, int(0, 90)}, {"ws_grit", 0.5, 20, int(0, 70)}},
  spec = {"lock_spec", {"spec_blur", 0.75, 60, int(10, 85)}, {"spec_thin", 0.75, 20, int(0, 85)}, {"spec_scatter", 0.75, 40, int(0, 90)}},
  remap = {"lock_remap", {"remap_stretch", 1, -100, pick(-100, -100, -100, 75, 115, 130, 150)}, {"remap_center", 1, 62, int(50, 72)}},
  glitch = {"lock_glitch", {"glitch_min_length", 1, 75, int(10, 200), STEP}, {"glitch_max_length", 1, 200, int(100, 500), STEP}, {"glitch_reverse", 1, 0, int(0, 100), STEP}, {"glitch_pitch", 1, 0, int(0, 100), STEP}},
  scale = {"lock_pitch", {"pitch_quantize_scale", 0.3, 2, int(1, 9), STEP}},
  sync = {"lock_sync", {"clock_sync_delay_div", 0.75, 13, int(9, 18), STEP, function() return not free() end}},
  eq = {"lock_eq", {"eq_low_gain", 0.5, 0, flt(-0.2, 0.2)}, {"eq_mid_gain", 0.5, 0, flt(-0.2, 0.2)}, {"eq_high_gain", 0.5, 0.25, flt(0, 0.5)}, voice = true},
  granular = {"lock_granular", {"direction_mod", 0.4, 0, int(0, 40)}, {"size_variation", 0.4, 0, int(0, 35)}, {"amp_randomize", 0.35, 0, int(0, 40)}, {"density_mod_amt", 0.25, 0, int(0, 40)}, {"subharmonics_1", 0.4, 0, flt(0, 0.4)}, {"subharmonics_2", 0.4, 0, flt(0, 0.4)}, {"subharmonics_3", 0.4, 0, flt(0, 0.4)}, {"overtones_1", 0.4, 0, flt(0, 0.4)}, {"overtones_2", 0.4, 0, flt(0, 0.4)}, {"env_select", 0.5, 1, int(1, 5)}, {"ratcheting_prob", 0.25, 0, int(1, 25)}, voice = true},
  pitch = {"%dlock_pitch", {"pitch_random_prob", 0.2, 0, int(10, 75)}, {"pitch_random_scale_type", 1, 1, int(1, 9), nil, function() return get("lock_pitch") == 1 and get("1lock_pitch") == 1 and get("2lock_pitch") == 1 end}, voice = true}}

local AREA = {tape = "effects", delay = "effects", reverb = "effects", shimmer = "effects", halo = "effects", scale = "tune", sync = "effects", eq = "eq", granular = "granular", pitch = "tune"}
local MORE = {"deck", "prism", "drive", "fuzz", "stereo", "chorus", "bitcrush", "reso", "wavefold", "ringmod", "spiral", "sub", "bass", "ws", "spec", "remap", "glitch"}
local MIX_MAX = 4
local MIX = {
  {"reverb_mix", "reverb", 45, -24, -6, -40}, {"delay_mix", "delay", 40, 10, 45, 0}, {"halo_mix", "halo", 15, 30, 60, 0}, {"shimmer_mix1", "shimmer", 20, 10, 40, 0}, {"prism_mix", "prism", 15, 25, 65, 0},
  {"tape_mix", "tape", 15, 2, 2, 1}, {"reel_mix", "tape", 15, 5, 25, 0}, {"wobble_mix", "tape", 15, 10, 50, 0}, {"sine_drive_wet", "tape", 8, 3, 9, 0}, {"genloss_mix", "tape", 8, 10, 50, 0},
  {"chew_depth", "tape", 4, 10, 35, 0}, {"lossdegrade_mix", "tape", 4, 10, 40, 0}, {"dimension_mix", "chorus", 15, 20, 70, 0}, {"stchorus_mix", "chorus", 12, 20, 70, 0}, {"vibe_mix", "chorus", 12, 20, 70, 0},
  {"spiral_mix", "spiral", 12, 15, 50, 0}, {"ott_mix", "ott", 12, 10, 50, 0}, {"max_high", "max", 10, 15, 50, 0}, {"max_low", "max", 8, 10, 45, 0}, {"resonator_mix", "reso", 10, 10, 45, 0},
  {"sub_mix", "sub", 10, 10, 40, 0}, {"super_mix", "sub", 6, 10, 35, 0}, {"bass_mix", "bass", 10, 10, 25, 0}, {"glitch_ratio", "glitch", 8, 10, 45, 0}, {"bitcrush_mix", "bitcrush", 6, 5, 35, 0}, {"wavefold_mix", "wavefold", 6, 5, 35, 0},
  {"ringmod_mix", "ringmod", 5, 5, 30, 0}, {"ws_mix", "ws", 9, 20, 60, 0}, {"spec_mix", "spec", 9, 25, 70, 0}, {"remap_mix", "remap", 7, 25, 70, 0}, {"analogdrive_mix", "drive", 9, 10, 30, 0}, {"fuzz_mix", "fuzz", 6, 8, 30, 0}}
local IS_MIX = {}
for _, m in ipairs(MIX) do IS_MIX[m[1]] = true end

local job, list, by = metro.init(), {}, {}

function R.stop() U.stop(job) list, by = {}, {} end

local function aim(id, v)
  local o = obj(id)
  if not o then return end
  if not by[id] then by[id] = {} list[#list + 1] = by[id] end
  local e = by[id]
  e.o, e.v, e.near, e.snap, e.done = o, v, math.max(math.abs(v) * 0.01, 0.001), o.t == 2, false
end

local function lucky() return T.amt >= 1 or random() < T.amt end
local function reso() return get("resonator_type") == 1 and random(3, 9) or random(10, 45) end

local function draw(name, v, keep_mix, rest)
  local s, hit = SETS[name], false
  if get(s[1]:format(v or 0)) == 2 then return true end
  local was = name == "reso" and get("resonator_type")
  for i = 2, #s do
    local p = s[i]
    if (not p[6] or p[6]()) and not (keep_mix and IS_MIX[p[1]]) then
      local id, x = s.voice and v .. p[1] or p[1], not rest and random() < p[2] and p[4]() or p[3]
      local o = obj(id)
      if p[5] or o and o.t < 3 then
        if not lucky() then x = nil end
      elseif o and T.amt < 1 then x = o:get() + (x - o:get()) * T.amt end
      local c = o and o.controlspec
      hit = hit or x and o and math.abs(x - o:get()) > math.max((c and c.step or 0) * 0.5, 1e-6) and params:visible(params.lookup[id])
      if x and p[5] then set(id, x) elseif x then
        aim(id, x)
        if s.voice and get("symmetry") == 1 then aim(U.mirror(id), x) end
      end
    end
  end
  if was and get("resonator_type") ~= was and get("resonator_mix") > 0 then
    if keep_mix and not U.rolls("mixes") then set("resonator_type", was) else set("resonator_mix", reso()) end
  end
  return hit
end

local function glide(n)
  local steps, left = T.steps, false
  local force, a = n >= steps * 4, 1 - exp(-4 * n / steps)
  for i = 1, #list do
    local e = list[i]
    if not e.done then
      local d = e.v - e.o:get()
      e.done = force or e.snap or (d < e.near and d > -e.near)
      e.o:set(e.done and e.v or e.v - d * (1 - a))
      left = left or not e.done
    end
  end
  if not left then R.stop() end
end

local function run()
  if #list == 0 then return end
  job.time, job.count, job.event = 1 / 30, -1, glide
  U.start(job)
end

function R.set(name, v)
  U.stop(job)
  for _ = 1, 8 do if draw(name, v) then break end end
  if not v or v == 2 then run() end
end

local function filters(v, open)
  local function go(id, x, linear)
    local c = get(id)
    if T.amt < 1 then x = linear and c + (x - c) * T.amt or c * (x / c) ^ T.amt end
    aim(id, x)
    if get("symmetry") == 1 then aim(U.mirror(id), x) end
  end
  local band, r = 2 ^ (2 + random() * 5), random()
  local fixed = U.locked(v, "cutoff") or T.lfo.find(v .. "cutoff")
  local hpf = 20 * (math.max((fixed and get(v .. "cutoff") or 19999) / band, 20) / 20) ^ r
  if not fixed then
    go(v .. "cutoff", open and 20000 or clamp(hpf * band, 20, 19999))
    go(v .. "lpf_gain", open and 0 or random() * 0.85, true)
  end
  if not U.locked(v, "hpf") and not T.lfo.find(v .. "hpf") then go(v .. "hpf", open and 20 or hpf) end
end

function R.filter()
  U.stop(job)
  for v = 1, get("symmetry") == 1 and 1 or 2 do filters(v) end
  run()
end

local function mixes()
  local n, flip = 0, {}
  for i = #MIX, 2, -1 do local j = random(i) MIX[i], MIX[j] = MIX[j], MIX[i] end
  for i, m in ipairs(MIX) do
    flip[i] = get("lock_" .. m[2]) ~= 2 and lucky()
    if not flip[i] and get("lock_" .. m[2]) ~= 2 and get(m[1]) > m[6] then n = n + 1 end
  end
  for i, m in ipairs(MIX) do
    if flip[i] then
      local on = n < MIX_MAX and random(100) <= m[3]
      if on then n = n + 1 end
      aim(m[1], not on and m[6] or m[1] == "resonator_mix" and reso() or random(m[4], m[5]))
    end
  end
end

function R.all(v)
  R.stop()
  for _, k in ipairs({"tape", "delay", "reverb", "shimmer", "halo", "scale", "sync"}) do if U.rolls(AREA[k]) then draw(k) end end
  if U.rolls("others") then for _, k in ipairs(MORE) do draw(k, nil, true, k == "stereo" and random() < 0.75) end end
  if U.rolls("mixes") then mixes() end
  if get("symmetry") == 1 then v = 1 end
  for _, k in ipairs({"eq", "granular", "pitch"}) do if U.rolls(AREA[k]) then draw(k, v) end end
  if U.rolls("filter") then filters(v, random() < 0.5) end
  run()
end

function R.cleanup() R.evolve(false) R.stop() end

return R
