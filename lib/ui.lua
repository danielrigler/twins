local T = twins
local U, lfo, sync, arp, fx, morph = T.utils, T.lfo, T.clocksync, T.arp, T.fx, T.morph
local get, obj, abs, floor, max, min, log, sqrt, sin, cos, exp, pi, clamp = U.get, U.obj, math.abs, math.floor, math.max, math.min, math.log, math.sqrt, math.sin, math.cos, math.exp, math.pi, util.clamp
local V = {force = true}
local W, WAVE = 30, 59
local X, PX, VX = {51, 92}, {52, 93}, {0, 126}
local VOL, PAN = {"1volume", "2volume"}, {"1pan", "2pan"}

local rb, rn, tb, tn, cb, cn = {}, {}, {}, {}, {}, 0
for l = 1, 15 do rb[l], rn[l], tb[l], tn[l] = {}, 0, {}, 0 end
local regions, buf, n = {}, nil, 0

local function region(x, y, w, h)
  local r = {x = x, y = y, w = w, h = h, cur = {}, old = {}, n = -1}
  regions[#regions + 1] = r
  return r
end
local function open(r) buf, n = r.cur, 0 end
local function R(l, x, y, w, h) local b, i = buf, n b[i + 1], b[i + 2], b[i + 3], b[i + 4], b[i + 5], n = l, x, y, w, h, i + 5 end
local function Tx(l, x, y, s, c) local b, i = buf, n b[i + 1], b[i + 2], b[i + 3], b[i + 4], b[i + 5], n = l, x, y, s, c or false, i + 5 end

local function wipe(x, y, w, h) cb[cn + 1], cb[cn + 2], cb[cn + 3], cb[cn + 4], cn = x, y, w, h, cn + 4 end
local function rect(l, x, y, w, h) local b, i = rb[l], rn[l] b[i + 1], b[i + 2], b[i + 3], b[i + 4], rn[l] = x, y, w, h, i + 4 end

local pop, pop_hit = nil, false
local function hits(y, h) if pop and y < pop.y + pop.h + 1 and y + h > pop.y - 1 then pop_hit = true end end

local function close(r)
  local a, b, same = r.cur, r.old, n == r.n
  if same and not V.full then
    for i = 1, n do if a[i] ~= b[i] then same = false break end end
    if same then return end
  end
  r.cur, r.old, r.n = b, a, n
  if not V.full then wipe(r.x, r.y, r.w, r.h) end
  hits(r.y, r.h)
  for i = 1, n, 5 do
    local l, s = a[i], a[i + 3]
    if type(s) == "string" then
      local t, k = tb[l], tn[l]
      t[k + 1], t[k + 2], t[k + 3], t[k + 4], tn[l] = a[i + 1], a[i + 2], s, a[i + 4], k + 4
    else rect(l, a[i + 1], a[i + 2], s, a[i + 4]) end
  end
end

local function flush()
  local level, box, fill, move, text, mid = screen.level, screen.rect, screen.fill, screen.move, screen.text, screen.text_center
  local drew = cn > 0
  if drew then
    level(0)
    for i = 1, cn, 4 do box(cb[i], cb[i + 1], cb[i + 2], cb[i + 3]) end
    fill()
    cn = 0
  end
  for l = 1, 15 do
    local a, b = rn[l], tn[l]
    if a > 0 or b > 0 then
      drew = true
      level(l)
      if a > 0 then
        local t = rb[l]
        for i = 1, a, 4 do box(t[i], t[i + 1], t[i + 2], t[i + 3]) end
        fill()
      end
      local t = tb[l]
      for i = 1, b, 4 do
        move(t[i], t[i + 1])
        if t[i + 3] then mid(t[i + 2]) else text(t[i + 2]) end
      end
      rn[l], tn[l] = 0, 0
    end
  end
  return drew
end

function V.popup(s, sub)
  local w = max(#s, sub and #sub or 0) * 5 + 8
  pop = {s = s, sub = sub, t = util.time(), w = w, x = 64 - w // 2, y = sub and 22 or 26, h = sub and 20 or 12}
  pop_hit = true
  if V.popped then V.force = true end
end

local recent
function V.sample_popup(v)
  local s, now, was = params:string(v .. "sample"), util.time(), recent
  s = v .. ": " .. (#s > 19 and s:sub(1, 18) .. "." or s)
  recent = {v = v, t = now, s = s}
  if was and was.v ~= v and now - was.t < 0.3 then V.popup(v == 2 and was.s or s, v == 2 and s or was.s) else V.popup(s) end
end

local function draw_popup()
  screen.level(0) screen.rect(pop.x - 1, pop.y - 1, pop.w + 2, pop.h + 2) screen.fill()
  screen.level(1) screen.rect(pop.x, pop.y, pop.w, pop.h) screen.fill()
  screen.level(15)
  screen.move(64, pop.y + 8) screen.text_center(pop.s)
  if pop.sub then screen.move(64, pop.y + 16) screen.text_center(pop.sub) end
end

local ENV, FADE, SPOT = {}, {}, {}
local function lut(f)
  local t = {peak = 0}
  for i = 0, 255 do t[i] = f((i + 0.5) / 256) * 14 t.peak = max(t.peak, t[i]) end
  return t
end
for i = 0, 256 do
  local a = i / 256
  FADE[i], SPOT[i] = sin(pi * min(i + 0.5, 255.5) / 256), (24 * a * (1 - a) + 0.5) // 1 + (a > 0.25 and a < 0.75 and 8 or 0) | 0
end
ENV[1] = lut(function(p) return sin(pi * p) end)
ENV[2] = lut(function(p) return p < 0.25 and 0.5 - 0.5 * cos(pi * p * 4) or p > 0.75 and 0.5 - 0.5 * cos(pi * (1 - p) * 4) or 1 end)
ENV[3] = lut(function(p) return p < 0.08 and p * 12.5 or exp(-4 * (p - 0.08) / 0.92) end)
ENV[4] = lut(function(p) return p < 0.1 and p * 10 or p < 0.3 and 1 - 1.75 * (p - 0.1) or p < 0.75 and 0.65 or 2.6 * (1 - p) end)
ENV[5] = lut(function(p) return sin(pi * p) * (0.6 + 0.4 * sin(p * 11.3 + 2.7)) end)

local LAYERS = {{"subharmonics_1", 0.5}, {"subharmonics_2", 0.25}, {"subharmonics_3", 0.125}, {"overtones_1", 2}, {"overtones_2", 4}}
local grains, spare, acc = {{}, {}}, {}, {}
local look = {{gen = 0}, {gen = 0}}
local glow, span, pans = {{}, {}}, {{W, -1}, {W, -1}}, {{}, {}}

local function smear(a, w, fwd, env, k)
  local l, r = floor(a * W), -(-(a + w) * W // 1) - 1
  if r <= l or w * W <= 1 then
    local c = (a + w * 0.5) * W // 1 % W
    acc[c] = max(acc[c], env.peak * k)
    return
  end
  for c = l, r do
    local p = clamp(((c + 0.5) / W - a) / w, 0, 0.999)
    local v, i = env[(fwd and p or 1 - p) * 255.99 // 1] * k, c % W
    if v > acc[i] then acc[i] = v end
  end
end

local function shape(g, L)
  for i = 0, W - 1 do acc[i] = 0 end
  local fwd = L.fwd ~= (g.rv < L.reverse)
  local env = ENV[L.env == 5 and g.rv * 4 // 1 + 1 or L.env]
  local base = g.size * g.pitch / L.dur
  for i = 0, #L.layers, 2 do
    local w = min(base * (i == 0 and 1 or L.layers[i - 1]), 1)
    smear(fwd and g.pos or g.pos - w, w, fwd, env, i == 0 and 1 or L.layers[i])
  end
  local k = 0
  for i = 0, W - 1 do if acc[i] > 0 then g[k + 1], g[k + 2] = i, acc[i] k = k + 2 end end
  g.n, g.gen, g.lo, g.hi = k, L.gen, g[1], g[k - 1]
end

local function refresh_look(v)
  local L, same, t = look[v], true, {T.dur[v], T.speed(v) >= -0.01, get(v .. "direction_mod") * 0.01, get(v .. "env_select"), get(v .. "smoothbass") == 2 and 2.5 or 1}
  for i, h in ipairs(LAYERS) do t[i + 5] = get(v .. h[1]) end
  for i = 1, 10 do same = same and t[i] == L[i] L[i] = t[i] end
  if same then return end
  L.dur, L.fwd, L.reverse, L.env, L.layers, L.gen = t[1], t[2], t[3], t[4], {}, L.gen + 1
  for i, h in ipairs(LAYERS) do
    if t[i + 5] > 0.001 then
      L.layers[#L.layers + 1] = h[2] * (i < 4 and t[5] or 1)
      L.layers[#L.layers + 1] = t[i + 5] * 0.55
    end
  end
end

function V.grain(v, pos, size, rv, pitch, pan)
  local list = grains[v]
  if #list >= 64 then return end
  local g = table.remove(spare) or {}
  g.pos, g.size, g.rv, g.pitch, g.t, g.gen, g.rate, g.spot = pos, size, rv, pitch, util.time(), -1, 256 / max(size, 0.15), 0
  g.x = (clamp((pan + 1) * 12.5, 0, 25) + 0.5) // 1 + 1 | 0
  list[#list + 1] = g
end

local function age_grains(v, now)
  local list, p, k = grains[v], pans[v], 0
  local n = #list
  for i = 1, n do
    local g = list[i]
    local f = (now - g.t) * g.rate // 1 | 0
    if f > 256 then spare[#spare + 1] = g
    else
      if f < 0 then f = 0 end
      k = k + 1
      list[k], g.f = g, f
      if SPOT[f] ~= g.spot then g.spot, p.dirty = SPOT[f], true end
    end
  end
  for i = k + 1, n do list[i] = nil end
end

local function light(v)
  local list, col, L, was = grains[v], glow[v], look[v], span[v]
  local a, b, lo, hi = was[1], was[2], W, -1
  for i = a, b do col[i] = 0 end
  if #list > 0 and (L.dur ~= T.dur[v] or L.fwd ~= (T.speed(v) >= -0.01)) then refresh_look(v) end
  for i = 1, #list do
    local g = list[i]
    if g.gen ~= L.gen then shape(g, L) end
    local f = FADE[g.f]
    if g.lo < lo then lo = g.lo end
    if g.hi > hi then hi = g.hi end
    for k = 1, g.n, 2 do
      local c, x = g[k], g[k + 1] * f
      if x > col[c] then col[c] = x end
    end
  end
  was[1], was[2] = lo, hi
  return col, a < lo and a or lo, b > hi and b or hi
end
for v = 1, 2 do for i = 0, W - 1 do glow[v][i] = 0 end end

local live = {}
function V.live_reset(v)
  local t = live[v] or {raw = {}, norm = {}}
  for c = 0, W - 1 do t.raw[c], t.norm[c] = 0, 0 end
  t.col, t.max, live[v] = -1, 0, t
end
V.live_reset(1) V.live_reset(2)
function V.live_wave(v) live[v].col = -1 return live[v].norm end

function V.record(v, pos, peak)
  local t = live[v]
  local raw, norm, c, moved = t.raw, t.norm, min(pos * W // 1, W - 1), false
  t.pos = pos
  if c ~= t.col then
    local i = t.col >= 0 and (t.col + 1) % W or c
    while true do raw[i] = 0 if i == c then break end i = (i + 1) % W end
    t.col, moved = c, true
  end
  if peak <= raw[c] and not moved then return end
  raw[c] = max(raw[c], peak)
  local m = 0
  for i = 0, W - 1 do m = max(m, raw[i]) end
  local k = m > 0 and 4 / m or 0
  for i = 0, W - 1 do norm[i] = (raw[i] * k + 0.5) // 1 end
  norm.rev = (norm.rev or 0) + 1
end

local start, off, pan_off, drop, grow = nil, 128, 80, 120, 0
local function intro(now)
  if off == 0 and grow == 1 then return false end
  start = start or now
  local t = (now - start) * 2.5
  local a, b = 1 - min(t, 1), 1 - clamp(t - 0.4, 0, 1)
  off, pan_off, drop, grow = a ^ 3 * 128, b * b * 80, b * b * 120, 1 - b * b
  if t >= 1.4 then off, pan_off, drop, grow = 0, 0, 0, 1 end
  return true
end

local function lit(v, l)
  local f = T.held[v] and 1 or T.flash[v]
  return f > 0.001 and min(l + f * 12 // 1, 15) or l
end

local function padlock(x, y) R(9, x - 3, y, 1, 1) R(9, x - 4, y - 2, 1, 3) end
local LINK = {}
for y = 23, 37, 2 do
  local i = (y + 5) // 10
  LINK[i] = LINK[i] or {}
  LINK[i][#LINK[i] + 1] = {y, floor(10 * (1 - abs(y - 30) / 8))}
end

local function pick(f)
  local v0, a0, s = {}, {}, {}
  return function(t, v, a)
    if v0[t] ~= v or a0[t] ~= a then v0[t], a0[t], s[t] = v, a, f(v, a) end
    return s[t]
  end
end
local fmt = string.format
local ROWS = {
  {"jitter", pick(function(x) return x > 999 and fmt("%.1f s", x / 1000) or fmt("%.0f ms", x) end)},
  {"size", pick(function(x) return x > 999 and fmt("%.2f s", x / 1000) or fmt("%.0f ms", x) end)},
  {"density", pick(function(x) return fmt(x < 99.95 and "%.1f Hz" or "%.0f Hz", x) end)},
  {"pitch", pick(function(x, r) return fmt(x > 0 and "+%.0f%s" or "%.0f%s", x, r and ".. st" or " st") end)},
  {"spread", pick(function(x) return fmt("%.0f%%", x) end)}}
local percent = pick(function(x) return x .. "%" end)
local speed_text = pick(function(q)
  local a = abs(q)
  if a < 1 then return ".00x" end
  return a < 100 and fmt("%s.%02dx", q < 0 and "-" or "", a) or fmt("%.2fx", q / 100)
end)
local hertz = pick(function(x) return x < 1000 and fmt("%d", (x + 0.5) // 1) or fmt("%.1fk", (x / 100 + 0.5) // 1 / 10) end)

local ends = {}
local function bar(v, id, x, y, val)
  local s = ends[id]
  if not s then s = {} ends[id] = s end
  if s.gen ~= lfo.limits_gen then
    s.gen = lfo.limits_gen
    s[1], s[2] = lfo.range(id, true)
    s[3] = select(2, lfo.range(id))
  end
  local a, b, top = s[1], s[2], s[3]
  R(11, x, y, clamp(floor((val - a) / (b - a) * W), 0, W), 1)
  if val > b and top > b then R(15, x, y, max(1, sqrt(clamp((val - b) / (top - b), 0, 1)) * W // 1), 1) end
end

for i, r in ipairs(ROWS) do
  local y = i * 10 + 2
  r.y, r.label, r.upper, r.ids = y, r[1] .. ":", r[1]:upper() .. ":", {"1" .. r[1], "2" .. r[1]}
  r.name = region(6, y - 7, 41, 10)
  r.cell = {region(X[1] - 4, y - 7, 38, i < 5 and 10 or 9), region(X[2] - 4, y - 7, 38, i < 5 and 10 or 9)}
end

local function draw_rows(all, hint)
  local synced, linked = sync.synced(), get("global_pitch_size_density_link") == 1
  for i = 1, 5 do
    local r = ROWS[i]
    local k, y, on = r[1], r.y, r[1] == T.mode
    if all then
      open(r.name)
      Tx(15, 6 - off, y, on and (hint or r.upper) or r.label)
      close(r.name)
    end
    for v = 1, 2 do
      local id = r.ids[v]
      local val = get(id)
      if all or val ~= r[v + 2] then
        local x, label = X[v] + (v == 1 and -off or off), k == "density" and synced and sync.label(v)
        r[v + 2] = val
        open(r.cell[v])
        if k == "size" then val = min(val, arp.max_size(v)) end
        if linked and LINK[i] then for _, p in ipairs(LINK[i]) do R(p[2], x - 4, p[1], 1, 1) end end
        if U.locked(v, k) then padlock(x, y - 1) end
        Tx(lit(v, on and 15 or 2), x, y, label or r[2](v, val, k == "pitch" and get(v .. "pitch_random_prob") ~= 0))
        if k ~= "spread" and lfo.find(id) then
          if label then R(11, x, y + 1, sync.norm(v) * W // 1, 1) else bar(v, id, x, y + 1, val) end
        end
        close(r.cell[v])
      end
    end
  end
end

local LABEL, UPPER = {}, {}
for _, m in ipairs({"lpf", "hpf", "pan", "speed", "seek", "eq"}) do LABEL[m], UPPER[m] = m .. ":", m:upper() .. ":" end
local bottom = {name = region(6, 55, 41, 9), lock = {region(X[1] - 4, 55, 3, 9), region(X[2] - 4, 55, 3, 9)}, cell = {region(X[1] - 1, 54, 35, 10), region(X[2] - 1, 54, 35, 10)}}

local curve = {{}, {}, {}, {}}
local function trace(v, l, x, key, f)
  local c = curve[v]
  if c.key ~= key then
    c.key, c.n = key, 0
    local was, sx, sa, sb
    for i = 0, W do
      local y = i < W and f(i) or nil
      local a, b = y and min(y, was or y), y and max(y, was or y)
      if a ~= sa or b ~= sb then
        if sa then c[c.n + 1], c[c.n + 2], c[c.n + 3], c[c.n + 4], c.n = sx, sa, i - sx, sb - sa + 1, c.n + 4 end
        sx, sa, sb = i, a, b
      end
      was = y
    end
  end
  for i = 1, c.n, 4 do R(l, x + c[i], c[i + 1], c[i + 2], c[i + 3]) end
end

local function tanh(z) local e = exp(2 * z) return (e - 1) / (e + 1) end
local BAND = {{}, {}, {}, {}}
local KNEE, RATIO = {}, {}
for c = 0, W - 1 do
  local p = c / (W - 1)
  BAND[1][c], BAND[2][c], BAND[3][c], BAND[4][c] = 0.5 - 0.5 * tanh((p - 0.247) / 0.09), exp(-((p - 0.566) / 0.12) ^ 2), 0.5 + 0.5 * tanh((p - 0.826) / 0.09), tanh((p - 0.53) / 0.3)
end
for d = 1 - W, W - 1 do KNEE[d], RATIO[d] = 0.5 - 0.5 * tanh(d / 3.5), exp(2 * log(1000) / (W - 1) * d) end

local function draw_eq(v, x, l)
  local a, b, c, t = get(v .. "eq_low_gain"), get(v .. "eq_mid_gain"), get(v .. "eq_high_gain"), get(v .. "eq_tilt")
  R(2, x, 59, W, 1)
  trace(v, l, x, a + b * 1e3 + c * 1e6 + t * 1e9, function(i)
    return 59 - floor(clamp(a * BAND[1][i] + b * BAND[2][i] + c * BAND[3][i] + t * BAND[4][i], -1, 1) * 5 + 0.5)
  end)
end

local function draw_filter(v, x)
  local low = T.filter == "lpf"
  local f, q = get(v .. (low and "cutoff" or "hpf")), low and get(v .. "lpf_gain") or 0
  trace(v + 2, lit(v, 1), x, (low and f or -f) + q * 1e6, function(i)
    local d = i - floor(clamp(log(f / 20) / log(1000), 0, 1) * (W - 1) + 0.5)
    if not low then return 63 - floor(KNEE[-d] * 8 + 0.5) end
    local res = sqrt(q)
    local pass, peak = 1 - res * 0.34, min(res * 2.2, 1)
    local m = pass * KNEE[d]
    if peak > 0 then m = m + peak * (pass / sqrt((1 - RATIO[d]) ^ 2 + RATIO[d] * (pass / 1.14) ^ 2) - m) end
    return 63 - floor(min(m, 1) * 8 + 0.5)
  end)
  Tx(15, x + 15, 62, hertz(v, f), true)
end

local strip = {{lv = {}, hh = {}, mk = {}}, {lv = {}, hh = {}, mk = {}}}

local function marks(x, b)
  if b & 1 == 1 then rect(15, x, 55, 1, 9)
  elseif b & 2 == 2 then for y = 55, 63, 2 do rect(15, x, y, 1, 1) end end
  if b & 4 == 4 then rect(15, x, 55, 1, 1) rect(15, x, 63, 1, 1) end
end

local function draw_wave(v, x, wave, on)
  local s, full, wide, base = strip[v], V.full, W * grow // 1, lit(v, 1)
  local lv, hh, mk = s.lv, s.hh, s.mk
  local col, a, b = light(v)
  if full or not s.on then
    s.on, s.head, bottom.cell[v].n = true, nil, -1
    for c = -1, W do lv[c], hh[c], mk[c] = 0, 0, 0 end
    if not full then wipe(X[v] - 1, 54, 35, 10) end
  end
  local head, rec = -9, -9
  if wide > 0 then
    head = min(T.pos[v] * wide // 1, W - 1)
    if T.live[v] then rec = min((live[v].pos or 0) * wide // 1, W - 1) end
  end
  if head ~= s.head or rec ~= s.rec or on ~= s.lead then
    s.head, s.rec, s.lead, s.wave = head, rec, on, nil
    for c = -1, W do
      local m = c == head and (on and 1 or 2) or on and (c == head - 1 or c == head + 1) and 4 or 0
      if c == rec or c == rec + 1 then m = m | 1 end
      if m ~= mk[c] then
        mk[c] = m
        if not full then wipe(x + c, 55, 1, 9) end
        if c >= 0 and c < wide then lv[c] = -1 elseif m > 0 then marks(x + c, m) end
      end
    end
  end
  if s.wave ~= wave or s.rev ~= wave.rev or s.base ~= base then
    s.wave, s.rev, s.base, a, b = wave, wave.rev, base, 0, W
  end
  if b >= wide then b = wide - 1 end
  for c = a, b do
    local l, h = col[c], wave[c]
    if l > base then l = -(-l // 1) else l = base end
    if l ~= lv[c] or h ~= hh[c] then
      if h ~= hh[c] and not full then wipe(x + c, 55, 1, 9) end
      lv[c], hh[c] = l, h
      local r, i = rb[l], rn[l]
      if i > 0 and r[i] == h + h + 1 and r[i - 2] == WAVE - h and r[i - 3] + r[i - 1] == x + c then r[i - 1] = r[i - 1] + 1
      else r[i + 1], r[i + 2], r[i + 3], r[i + 4], rn[l] = x + c, WAVE - h, 1, h + h + 1, i + 4 end
      if mk[c] > 0 then marks(x + c, mk[c]) end
    end
  end
end

local function arrow(v, x, l)
  local s = T.speed(v)
  Tx(l, (v == 1 and 77 or 118) + x - X[v], 62, abs(s) < 0.01 and "⏸" or s > 0 and "▶" or "◀")
end

local function draw_line(v, x, l)
  if not T.direct[v] then R(1, x, 63, W * grow // 1, 1) arrow(v, x, l) end
  local col = light(v)
  local a, l = 0, -(-col[0] // 1)
  for i = 1, W do
    local k = i < W and -(-col[i] // 1) or 0
    if k ~= l then
      if l > 0 then R(l, x + a, 63, i - a, 1) end
      a, l = i, k
    end
  end
  if T.loaded(v) and not T.direct[v] then R(15, x + T.pos[v] * W * grow // 1, 62, 1, 2) end
end

local function draw_speed(v, x)
  local s = T.speed(v)
  Tx(lit(v, 15), x, 62, speed_text(v, floor(s * 100 + 0.5)))
  R(1, x, 63, W, 1)
  if not T.loaded(v) then return end
  local o = floor(clamp(s * 0.5, -1, 1) * 14)
  R(9, x + 15 + min(o, 0), 63, abs(o) + 1, 1)
  R(15, x + 15 + o, 62, 1, 2)
  if not T.direct[v] then arrow(v, x, 15) end
end

local function draw_bottom(all, rev, hint, now)
  local at = LABEL[T.mode] ~= nil
  local mode = at and T.mode or "seek"
  local evolving = get("evolution") == 1
  if all or evolving then
    local m = mode == "lpf" and T.filter or mode
    open(bottom.name)
    Tx(15, 6 - off, 62, at and (hint or UPPER[m]) or LABEL[m])
    if evolving then for i = 0, 2 do R(floor(8 + 7 * sin(now * 4 - i * 0.8)), i * 2 + 6, 63, 1, 1) end end
    close(bottom.name)
  end
  for v = 1, 2 do
    local x, s, wave = X[v] + (v == 1 and -off or off), strip[v], T.wave[v]
    if all then
      open(bottom.lock[v])
      if U.locked(v, mode == "lpf" and (T.filter == "lpf" and "cutoff" or "hpf") or mode) then padlock(x, 61) end
      close(bottom.lock[v])
    end
    if mode == "seek" and wave and T.audio[v] and not T.direct[v] then draw_wave(v, x, wave, at)
    elseif all or rev or s.on or mode == "seek" then
      if s.on then s.on, bottom.cell[v].n = false, -1 end
      open(bottom.cell[v])
      if mode == "seek" then
        local l = at and 15 or 2
        if T.loaded(v) then
          Tx(lit(v, l), x, 62, T.direct[v] and "direct" or percent(v, floor(T.pos[v] * 100 + 0.5)))
          draw_line(v, x, l)
        elseif grow > 0.04 then Tx(lit(v, l), x, 62, "empty") end
      elseif mode == "speed" then draw_speed(v, x)
      elseif mode == "pan" then Tx(lit(v, 15), x, 62, percent(v, floor(get(PAN[v]) + 0.5)))
      elseif mode == "eq" then draw_eq(v, x, 15)
      else draw_filter(v, x) end
      close(bottom.cell[v])
    end
  end
end

local meter = {region(0, 0, 2, 64), region(126, 0, 2, 64)}
local function draw_meters(all)
  for v = 1, 2 do
    local r, p = meter[v], T.peak[v]
    if all or p ~= r.peak then
      local x, vol = VX[v] + (v == 1 and -off or off), get(VOL[v])
      local h = clamp(((vol + 70) * 0.8 + 0.5) // 1, 0, 64)
      local top = p > 0 and T.loaded(v) and (clamp((log(p) * 9 - vol + T.master_log + 70) / 70, 0, 1) * h + 0.5) // 1 or 0
      r.peak = p
      if all or top ~= r.top then
        r.top = top
        open(r)
        if h > 0 then R(6, x, 64 - h + drop, 2, h) end
        if top > 0 then R(14, x, 64 - top + drop, 2, top) end
        close(r)
      end
    end
  end
end

local tops = {region(2, 0, 49, 5), region(51, 0, 29, 3), region(80, 0, 12, 3), region(92, 0, 29, 3), region(121, 0, 5, 3)}
local icons, icons_end, drawn_at = {n = 0}, 0, -1
local spots = {}
for i = 0, 28 do spots[i] = 0 end

local function spill(r)
  if icons_end <= r.x then return end
  for k = 1, icons.n, 4 do
    local x = max(icons[k + 1], r.x)
    local w = min(icons[k + 1] + icons[k + 3], r.x + r.w) - x
    if w > 0 then R(icons[k], x, icons[k + 2], w, 1) end
  end
end

local function draw_pan(v, r)
  local list, x, lo, hi = grains[v], PX[v] + (v == 1 and -off - pan_off or off + pan_off), 28, 0
  for i = 1, #list do
    local g = list[i]
    local l, c, w = g.spot, g.x, 0
    if l > 0 then
      if l > 8 then l, w = l - 8, 1 end
      if c - w < lo then lo = c - w end
      if c + w > hi then hi = c + w end
      for k = c - w, c + w do if l > spots[k] then spots[k] = l end end
    end
  end
  local a, l = lo, 0
  for i = lo, hi + 1 do
    local k = spots[i]
    spots[i] = 0
    if k ~= l then
      if l > 0 then R(l, x - 1 + a, 1, i - a, 1) end
      a, l = i, k
    end
  end
  R(15, floor(x + (get(PAN[v]) + 100) * 0.125 + 0.5), 0, 1, 3)
end

local function draw_top(all, now)
  local tick, job, done = now * 10 // 1, T.job, T.bounced and now - T.bounced < 2
  local fresh = all or tick ~= drawn_at
  if fresh then
    drawn_at = tick
    if job then icons, icons_end = fx.text("BOUNCING", 9)
    elseif done then icons, icons_end = fx.text("BOUNCED", 15)
    else icons, icons_end = fx.icons(now) end
  end
  if fresh or job then
    open(tops[1])
    if job then
      R(1, 7, 3, icons_end - 8, 1)
      R(15, 7, 3, min((now - job.t) / job.len, 1) * (icons_end - 8) // 1, 1)
    elseif morph.on and not done then
      R(1, 7 - off, 4, 22, 1)
      R(15, 7 - off, 4, (morph.amount * 0.22 + 0.5) // 1, 1)
    end
    if get("dry_mode") == 1 then for x = 7, 15, 4 do R(15, x, 0, 1, 1) end end
    spill(tops[1])
    close(tops[1])
    for i = 3, 5, 2 do open(tops[i]) spill(tops[i]) close(tops[i]) end
  end
  for v = 1, 2 do
    local r, p, pan = tops[v * 2], pans[v], get(PAN[v])
    if fresh or p.dirty or pan ~= p.pan then
      p.dirty, p.pan = false, pan
      open(r)
      if T.loaded(v) then draw_pan(v, r) end
      spill(r)
      close(r)
    end
  end
end

local spine, SPINE = region(85, 4, 1, 60), {}
for y = 4, 62, 2 do SPINE[#SPINE + 1] = {y, max(1, floor(10 * (1 - abs(y - 34) / 32)))} end

local seen = {}
local function changed(k, v) if seen[k] ~= v then seen[k] = v return true end return false end

function V.draw()
  local now = util.time()
  local moving = intro(now)
  local flashing = false
  for v = 1, 2 do
    age_grains(v, now)
    if T.flash[v] > 0.001 or T.held[v] then flashing = true end
  end
  if pop and now - pop.t >= 1 then pop, V.popped, V.force = nil, false, true end
  if not pop then
    if T.saving and now < T.saving then V.popup("SAVING...")
    elseif T.stale and now < T.stale then V.popup("ENGINE UPDATED", "SYSTEM > RESTART") end
  end
  V.full = V.force or moving
  V.force = false
  if V.full then
    screen.clear()
    pop_hit = pop ~= nil
  end
  local hint, all = T.control.hint(now), V.full
  all = changed("mode", T.mode) or all
  all = changed("filter", T.filter) or all
  all = changed("hint", hint) or all
  all = changed("flash", flashing and now) or all
  all = changed("clock", sync.index(1) * 32 + sync.index(2)) or all
  all = changed("on", (T.loaded(1) and 1 or 0) + (T.loaded(2) and 2 or 0)) or all
  all = changed("cap", arp.max_size(1) + arp.max_size(2)) or all
  draw_top(changed("amount", morph.amount) or all, now)
  if changed("slow", U.slow) then all = true refresh_look(1) refresh_look(2) end
  local rev = changed("rev", U.rev)
  if all or rev then draw_rows(all, hint) end
  draw_bottom(all, rev, hint, now)
  draw_meters(all or rev)
  if all then
    open(spine)
    if get("symmetry") == 1 then for i = 1, #SPINE do R(SPINE[i][2], 85, SPINE[i][1], 1, 1) end end
    close(spine)
  end
  local drew = flush()
  if pop and pop_hit then draw_popup() V.popped, drew = true, true end
  pop_hit = false
  if drew or V.full then screen.update() end
end

return V
