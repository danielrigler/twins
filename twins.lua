--
--
--   __ __|         _)          
--      | \ \  \  / |  \ |  (_< 
--      |  \_/\_/ _| _| _| __/ 
--            by: @dddstudio                       
-- 
--                          
--                           v1.15
-- E1: Master Volume
-- K1+E2/E3: Volume
-- K1+E1: Crossfade/Morph
-- K2/K3: Navigate
-- E2/E3: Adjust Parameters
-- K1+K2/K3: Randomize
-- K2+K3: Lock Parameters
-- Hold K1: Morphing
-- Hold K2: Linked Mode
-- Hold K3: Symmetry
-- K2+K3+E1/E2/E3: Effect Mix
-- K2/K3+E1/E2/E3: Adjust LFO
-- Hold K2+K3: HPF/LPF
-- Hold K2+K3: Add Random LFOs
-- Hold K1+K2: Clock Sync
-- Hold K1+K3: Arp Mode
-- Hold K1+K2+K3: Randomize Arp
-- K1+K2+K3 (tap): Undo
--
--
--
--
--              
--
--
--
--
-- Thanks to:
-- @infinitedigits @cfdrake
-- @justmat @artfwo @nzimas
-- @sonoCircuit @graymazes
-- @Higaru @NiklasKramer
-- @xmacex @vehka @Quixotic7
-- @Aktsom @Boorch
--
-- If you like this,
-- buy them a beer :)
--
--                    Daniel Rigler
engine.name = nil
twins = {loading = false, mode = "seek", filter = "lpf", steps = 20, amt = 1, master_log = 0, vol_dirty = true,
  pos = {0, 0}, peak = {0, 0}, dur = {1, 1}, wave = {}, flash = {0, 0}, held = {false, false},
  audio = {false, false}, live = {false, false}, direct = {false, false}}
local T = twins
for _, m in ipairs({"installer", "utils", "scales", "lfo", "clocksync", "arp", "midi", "morph", "rand", "undo", "presets", "fx", "dry", "tape", "control", "ui", "params"}) do T[m] = include("lib/" .. m) end
if T.installer.ok then engine.name = "twins" end

local U, lfo, ui, control, presets, installer = T.utils, T.lfo, T.ui, T.control, T.presets, T.installer
local get, set, log, sqrt, abs, max = U.get, U.set, math.log, math.sqrt, math.abs, math.max
local SPEED, SEEK, VOL = {"1speed", "2speed"}, {"1seek", "2seek"}, {"1volume", "2volume"}
local count, pushed, sent, gain, master = {}, {-1, -1}, {-1, -1}, {0, 0}, -1
local frame, ticks, rate, menu, voices, timers, restore = 0, 0, 0, nil, nil, {}, {}

function T.loaded(v) return T.audio[v] or T.live[v] or T.direct[v] end
function T.speed(v) return get(SPEED[v]) * (T.dry.direct and 1 or T.clocksync.speed_scale()) end

function T.autopan()
  if T.loading then return end
  local pan = {U.pans(T.loaded(1) and T.loaded(2))}
  for v = 1, 2 do if T.loaded(v) and not U.locked(v, "pan") and not lfo.find(v .. "pan") then set(v .. "pan", pan[v]) end end
end

function T.transport(what)
  if get("midi_transport") ~= 2 then return end
  if what == "start" and T.clocksync.synced() then lfo.reset_phases() end
  for v = 1, 2 do
    if what == "stop" then engine.run_voice(v, 0)
    elseif T.loaded(v) then if what == "start" then engine.run_voice(v, 1) else engine.voice_run(v, 1) end end
  end
end

local function volumes()
  T.vol_dirty = false
  local sum, n = 0, 0
  for v = 1, 2 do
    local db = get(VOL[v])
    gain[v] = db <= -70 and 0 or 10 ^ (db / 20)
    if T.loaded(v) then sum, n = sum + gain[v] * gain[v], n + 1 end
  end
  local m = n > 0 and sqrt(sum / n) * 5.6234133 or 1
  if m < 1e-6 then m = 0 end
  for v = 1, 2 do
    local g = m > 0 and gain[v] / m or 0
    if abs(g - sent[v]) > g * 1e-4 + 1e-7 then sent[v] = g engine.volume(v, g) end
  end
  if abs(m - master) > m * 1e-4 + 1e-7 then
    master, T.master_log = m, m > 0 and log(m) * 9 or 0
    engine.master(m)
  end
end

local function tick()
  local now, up = util.time(), U.menu_up()
  ticks = ticks + 1
  if ticks % 60 == 0 then T.tape.save_settings() end
  local on = (T.loaded(1) and 1 or 0) + (T.loaded(2) and 2 or 0)
  if on ~= voices or T.vol_dirty then voices = on volumes() end
  local want = up and 6 or on > 0 and 60 or 15
  if want ~= rate then rate = want engine.report_rate(want) end
  if up ~= menu then menu, ui.force = up, true end
  T.fx.order(now, up)
  if T.morph.pending then T.morph.apply() end
  if up then return end
  if T.loading or presets.open or installer.busy() then
    frame = frame + 1
    if frame % 6 == 0 then redraw() end
    return
  end
  control.hold(now)
  ui.draw()
  for v = 1, 2 do if not T.held[v] and T.flash[v] > 0.001 then T.flash[v] = T.flash[v] * 0.9 end end
end

function redraw()
  ui.force = true
  if installer.busy() then installer.draw()
  elseif presets.open then presets.draw()
  elseif T.loading then
    screen.clear()
    screen.level(15)
    screen.move(64, 32)
    screen.text_center("Loading...")
    screen.update()
  elseif installer.ok then ui.draw() end
end

function enc(n, d)
  if installer.busy() then return end
  if presets.open then presets.enc(n, d) else control.enc(n, d) end
end

function key(n, z)
  if z == 1 then T.stale = nil end
  if installer.busy() then installer.key(n, z) redraw()
  elseif presets.open then presets.key(n, z)
  else control.key(n, z) end
end

local handlers = {
  ["/twins/state"] = function(a)
    for v = 1, 2 do
      local k = v * 11 - 11
      T.peak[v] = max(abs(a[k + 2]), abs(a[k + 3]))
      if T.loaded(v) then
        local pos = a[k + 1]
        T.pos[v] = pos
        if a[k + 4] ~= count[v] and count[v] then ui.grain(v, a[k + 5], a[k + 6], a[k + 7], a[k + 8], a[k + 9]) end
        if abs(pos * 100 - pushed[v]) >= 0.34 then
          pushed[v] = pos * 100
          set(SEEK[v], pushed[v], true)
        end
        if T.live[v] and a[k + 10] >= 0 then ui.record(v, a[k + 10], a[k + 11]) end
      end
      count[v] = a[k + 4]
    end
    T.fx.duck = a[24]
  end,
  ["/twins/waveform"] = function(a)
    local t, m = {}, 0
    for c = 0, 29 do m = max(m, a[c + 2]) end
    for c = 0, 29 do t[c] = m > 0 and (a[c + 2] * 4 / m + 0.5) // 1 or 0 end
    T.wave[a[1] + 1] = t
  end,
  ["/twins/duration"] = function(a) T.tape.loaded(a[1] + 1, a[2]) end,
  ["/twins/bounce_done"] = T.tape.bounced,
  ["/twins/save_complete"] = T.tape.saved,
  ["/twins/hello"] = function(a)
    if a[1] > 0 then
      T.stale = util.time() + 12
      print("twins: engine changed since norns started, use SYSTEM > RESTART")
    end
  end}

function init()
  if not installer.ok then
    timers[1] = metro.init(function() redraw() end, 0.1)
    timers[1]:start()
    return
  end
  for _, id in ipairs({"rev_eng_input", "rev_pre_delay", "rev_lf_fc", "rev_low_time", "rev_mid_time", "rev_hf_damping", "reverb", "monitor_level"}) do
    if params.lookup[id] then restore[id] = params:get(id) end
  end
  params:set("reverb", 1)
  params:set("monitor_level", -math.huge)
  T.midi.set_device(1)
  T.params.add()
  U.watch(lfo.index)
  T.arp.randomize()
  T.morph.init()
  T.tape.load_settings()
  osc.event = function(path, args) local h = handlers[path] if h then h(args) end end
  engine.hello()
  for v = 1, 2 do params:set(v .. "sample", _path.audio, true) end
  clock.transport.start = function() T.transport("start") end
  clock.transport.stop = function() T.transport("stop") end
  clock.transport.reset = clock.transport.start
  T.tape.scan()
  if get("auto_update") == 2 then clock.run(function() clock.sleep(10) installer.check() end) end
  timers[1] = metro.init(tick, 1 / 60)
  timers[1]:start()
end

function cleanup()
  T.closed = true
  for _, m in ipairs(timers) do m:stop() end
  clock.tempo_change_handler, osc.event = nil, nil
  clock.transport.start, clock.transport.stop, clock.transport.reset = nil, nil, nil
  if not installer.ok then return end
  for _, m in ipairs({control, lfo, T.clocksync, T.arp, T.midi, T.rand}) do m.cleanup() end
  for id, v in pairs(restore) do params:set(id, v) end
  T.tape.save_settings()
end
