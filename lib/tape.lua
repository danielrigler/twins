local T = twins
local U = T.utils
local get, set, min, random = U.get, U.set, math.min, math.random
local M = {pending = {}}
local DIR, LIST = _path.tape .. "twins/", "/tmp/twins_audio_files.txt"
local files, busy, again, want, job = nil, false, false, nil, nil
T.LIVE = _path.tape .. "live!"

function M.usable(f) return f ~= nil and f ~= "" and f ~= "none" and f ~= "-" and f:sub(-1) ~= "/" end

function M.seconds(f)
  if not util.file_exists(f) then return 0 end
  local _, n, sr = audio.file_info(f)
  return n and sr and sr > 0 and min(n, 16777216) / sr or 0
end

function M.limits(v, secs)
  if secs <= 0 then return false end
  local ms = secs * 1000
  T.dur[v] = secs
  local top = min(ms, 99999)
  set(v .. "max_jitter", top)
  set(v .. "min_jitter", min(get(v .. "min_jitter"), top))
  top = min(ms, 999)
  set(v .. "max_size", top)
  if get(v .. "min_size") > top then set(v .. "min_size", top) end
  return true
end

function M.loaded(v, secs)
  local p = M.pending[v]
  M.pending[v] = nil
  if not p or not M.limits(v, secs) or not p.jitter then return end
  local i, ms = T.lfo.find(v .. "jitter"), secs * 1000
  if i then T.lfo.off(i) end
  set(v .. "jitter", random() * (random() < 0.75 and min(500, ms) or min(ms, 99999)))
end

function M.put(v, f) if get(v .. "live_input") ~= 1 then params:set(v .. "sample", f) end end

local function pick(v)
  if #files == 0 then return end
  local f = files[random(#files)]
  if v ~= 0 then return M.put(v, f) end
  M.put(1, f)
  M.put(2, random() < 0.5 and f or files[random(#files)])
end

function M.scan()
  if busy then again = true return end
  busy, again = true, false
  norns.system_cmd("nice -n 10 find '" .. _path.audio .. "' -type f -not -path '*/.*' \\( -iname '*.wav' -o -iname '*.aif' -o -iname '*.aiff' -o -iname '*.flac' \\) > " .. LIST .. " 2>/dev/null; echo _done_", function()
    busy = false
    if T.closed then return end
    if again then return M.scan() end
    files = {}
    local f = io.open(LIST)
    if f then for l in f:lines() do files[#files + 1] = l end f:close() end
    local v = want
    want = nil
    if v then pick(v) end
  end)
end

function M.random(v)
  if files then return pick(v or 0) end
  want = v or 0
  M.scan()
end

function M.changed() files = nil if busy then again = true end end

function M.bounce()
  local now = util.time()
  if job and now - job.t < job.len + 5 then return end
  local place = get("bounce_mode") == 2
  local mode = place and 2 or get("bounce_source") - 1
  if place and get("bounce_source") == 2 then T.ui.popup("IN PLACE = DRY") end
  local len, xf, name = get("bounce_length"), get("bounce_xfade"), "bounce_" .. os.date("%Y%m%d_%H%M%S")
  util.make_dir(DIR)
  job = {t = now, len = len + xf, mode = mode, paths = place and {DIR .. name .. "_1.wav", DIR .. name .. "_2.wav"} or {DIR .. name .. ".wav"}}
  T.job = job
  engine.bounce(mode, len, name, (get("bounce_volume") == 1 and mode ~= 1) and 1 or 0, xf)
end

function M.bounced()
  local b = job
  job, T.job = nil, nil
  if not b then return end
  M.changed()
  if not b.paths[2] then set("unload_all", 1) end
  for v, f in ipairs(b.paths) do params:set(v .. "sample", f) end
  local r = get("bounce_reset")
  if r > 1 then T.dry.reset(r ~= 3, r ~= 2, r == 4 or b.mode == 1) end
  T.bounced = util.time()
end

function M.save_live(v)
  engine.save_live_buffer(v, "live" .. v .. "_" .. os.date("%Y%m%d_%H%M%S") .. ".wav")
  T.saving = util.time() + get("live_buffer_length") + 3
end

function M.saved()
  T.saving = nil
  M.changed()
  T.ui.popup("SAVED TO TAPE")
end

function M.clean()
  local used, n = {[params:get("1sample")] = true, [params:get("2sample")] = true}, 0
  for _, name in ipairs(T.presets.list()) do
    local d = T.presets.read(name)
    if not d then T.ui.popup("CAN'T READ " .. name:sub(1, 12)) return end
    for v = 1, 2 do local s = d.params and d.params[v .. "sample"] if s then used[s] = true end end
  end
  for _, f in ipairs(util.file_exists(DIR) and util.scandir(DIR) or {}) do
    if f:match("^bounce_.*%.wav$") and not used[DIR .. f] then os.remove(DIR .. f) n = n + 1 end
  end
  M.changed()
  T.ui.popup("Deleted " .. n .. " files")
end

local KEEP, PATH, saved = {"auto_update", "lfo_manual", "grain_limit", "limiter", "rev_kind", "binaural"}, _path.data .. "twins/settings", nil
local LIMITS, own, seen = {}, {}, {}

function M.load_settings()
  local ok, t = pcall(loadfile(PATH, "t", {}) or error)
  t = ok and type(t) == "table" and t or {}
  if not t.rev_kind and t.rev_type then t.rev_kind = ({2, 1, 3})[t.rev_type] end
  for _, id in ipairs(T.sticky) do KEEP[#KEEP + 1] = id end
  for _, p in ipairs(params.params) do if p.id and p.id:find("^[12]m[ia][nx]_") then LIMITS[#LIMITS + 1] = p.id end end
  for _, list in ipairs({KEEP, LIMITS}) do for _, id in ipairs(list) do if t[id] then set(id, t[id]) end end end
  for _, id in ipairs(LIMITS) do own[id], seen[id] = t[id] or get(id), get(id) end
  saved = t
end

function M.keep_limits() for _, id in ipairs(LIMITS) do seen[id] = get(id) end end

function M.save_settings()
  if not saved or T.loading then return end
  local t, diff = {}, false
  for _, id in ipairs(KEEP) do t[id] = get(id) end
  for _, id in ipairs(LIMITS) do
    local v = get(id)
    if v ~= seen[id] then own[id], seen[id] = v, v end
    t[id] = own[id]
  end
  for id, v in pairs(t) do diff = diff or v ~= saved[id] end
  if not diff then return end
  util.make_dir(_path.data .. "twins")
  local f = io.open(PATH, "w")
  if f then f:write("return " .. T.presets.serialize(t)) f:close() saved = t end
end

return M
