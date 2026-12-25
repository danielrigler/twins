local I = {ok = false}
local EXT = "/home/we/.local/share/SuperCollider/Extensions"
local OUT, ROOT = EXT .. "/twins", norns.state.path:gsub("/$", "")
local ARCH = {["1:40"] = "armv7l", ["2:183"] = "aarch64", ["2:62"] = "x86_64"}
local state, note, behind, busy, so = nil, nil, 0, false, nil

local function sh(cmd) return (util.os_capture(cmd .. " 2>/dev/null", true) or "") end

local function find()
  local b = {}
  for v in sh('od -An -tu1 -N20 "$(command -v scsynth)"'):gmatch("%d+") do b[#b + 1] = v end
  local arch = #b >= 20 and ARCH[b[5] .. ":" .. b[19]]
  so = arch and ROOT .. "/lib/plugin/" .. arch .. "/Twins.so.in"
  if not so or not util.file_exists(so) then so, state, note = nil, "failed", {"Unsupported System", "no plugin for this processor"} return end
  I.ok = sh(("cmp -s '%s/lib/plugin/Twins.sc.in' '%s/Twins.sc' && cmp -s '%s' '%s/Twins.so' && echo ok"):format(ROOT, OUT, so, OUT)):match("ok") ~= nil
  if not I.ok then state = "missing" print("twins: engine plugin not installed yet") end
end

local function install()
  state = "installing"
  norns.system_cmd(([[if python3 -c 'import ctypes,sys; ctypes.CDLL(sys.argv[1])' '%s' 2>&1; then
    find '%s' \( -name 'TwinGrain.sc' -o -name 'TwinGrain.so' -o -name 'TwinGrain_scsynth.so' -o -name 'Twins.sc' -o -name 'Twins.so' \) -type f -delete
    mkdir -p '%s' && cp '%s/lib/plugin/Twins.sc.in' '%s/Twins.sc' && cp '%s' '%s/Twins.so' && echo installed
    rm -rf '%stwins/defs' '%stwins/'skip_*
  fi; echo _done_]]):format(so, EXT, OUT, ROOT, OUT, so, OUT, _path.data, _path.data), function(out)
    if tostring(out):match("installed") then state = "restart" else
      state, note = "failed", {"Install Failed", "see maiden for details"}
      print("twins: install failed: " .. tostring(out))
    end
  end)
end

local INFO = {
  git = {"Not Installed via Git", "Reinstall from maiden"}, net = {"Can't Reach Server", "Check WiFi and try again"},
  same = {"Twins is Up to Date", "Nothing new to install"}, edited = {"Update Skipped", "Local files were modified"}, fail = {"Update Failed", "Check WiFi and try again"}}

function I.check(manual)
  if not I.ok or (state and state ~= "info" and state ~= "update") then return end
  if manual then state = "searching" end
  if busy then return end
  busy = true
  local g = "nice -n 19 git -C '" .. ROOT .. "' "
  norns.system_cmd("if " .. g .. "rev-parse --is-inside-work-tree >/dev/null 2>&1; then timeout -k 5 20 " .. g .. "fetch --quiet 2>/dev/null; echo F$?; echo B$(" .. g .. "rev-list --count HEAD..@{u} 2>/dev/null); echo D$(" .. g .. "status --porcelain --untracked-files=no 2>/dev/null | wc -l); fi; echo _done_", function(out)
    out, busy = out or "", false
    local f = out:match("F(%d+)")
    behind = tonumber(out:match("B(%d+)")) or 0
    note = not f and INFO.git or f ~= "0" and INFO.net or behind == 0 and INFO.same or (tonumber(out:match("D(%d+)")) or 0) > 0 and INFO.edited or nil
    if not note then state = "update" else
      print("twins: " .. note[1])
      state = state == "searching" and "info" or nil
    end
  end)
end

local function update()
  state = "updating"
  local g = "git -C '" .. ROOT .. "' "
  norns.system_cmd(g .. "pull --ff-only 2>&1; echo B$(" .. g .. "rev-list --count HEAD..@{u}); echo E$(" .. g .. "diff --name-only ORIG_HEAD..HEAD | grep -c -E '\\.sc|\\.so'); echo _done_", function(out)
    out = tostring(out)
    if out:match("B(%d+)") ~= "0" then state, note = "info", INFO.fail
    elseif out:match("E(%d+)") ~= "0" then install()
    else
      state = "reloading"
      clock.run(function() clock.sleep(0.4) norns.rerun() end)
    end
  end)
end

function I.busy() return not I.ok or state ~= nil end

function I.key(n, z)
  if z ~= 1 then return end
  if n == 3 then
    if state == "missing" or (state == "failed" and so) then install()
    elseif state == "update" then update()
    elseif state == "restart" then
      state = "restarting"
      I.draw()
      os.execute("sudo systemctl restart norns-jack.service norns-crone.service norns-matron.service")
      return
    end
  end
  if I.ok and (state == "info" or (n == 2 and (state == "update" or state == "restart"))) then state = nil end
end

local TEXT = {
  missing = {"Twins Engine Plugin", "needs to be installed", "K3: Install"}, installing = {"Installing..."},
  restart = {"Engine Installed", "restart to load it", "K3: Restart"}, restarting = {"Restarting..."},
  searching = {"Checking for Updates..."}, updating = {"Installing Update..."}, reloading = {"Updated - Reloading..."}}

function I.draw()
  local t = TEXT[state]
  if state == "update" then t = {"Twins Update Available", behind .. (behind == 1 and " new commit" or " new commits"), "K2: Skip   K3: Install"}
  elseif state == "info" then t = {note[1], note[2], "K2/K3: Dismiss"}
  elseif state == "failed" then t = {note[1], note[2]} end
  screen.clear()
  for i, s in ipairs(t or {}) do
    screen.level(i == 2 and 1 or 15)
    screen.move(64, ({20, 32, 48})[i])
    screen.text_center(s)
  end
  screen.update()
end

find()
return I
