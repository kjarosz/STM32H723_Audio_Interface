-- Project-local Neovim config, loaded when Neovim starts in this folder.
-- Needs `vim.o.exrc = true` in your own config. Neovim asks once whether to trust
-- this file, and again whenever it changes (`:trust` to accept after editing).

local root = vim.fn.fnamemodify(debug.getinfo(1, "S").source:sub(2), ":p:h")
local preset = "debug"  -- CMake preset in use: "debug" or "release"

-- gcc's "file:line:col: error: msg" with the type recorded, so quickfix shows E/W markers.
local gcc_efm = table.concat({
  "%f:%l:%c: fatal %trror: %m",
  "%f:%l:%c: %trror: %m",
  "%f:%l:%c: %tarning: %m",
  "%f:%l:%c: %m",
  "%f:%l: %tRROR: %m",  -- doctest's failed checks
}, ",") .. "," .. vim.o.errorformat

local function notify(msg, level)
  vim.notify(msg, level or vim.log.levels.INFO, { title = "pedal" })
end

-- Run a command in the background. When it finishes, compiler errors and warnings go to the
-- quickfix list (:copen, ]q / [q to jump), so the editor stays usable during the build.
local running = false
local function run_to_quickfix(label, cmd, on_success)
  if running then
    notify("A build is already running", vim.log.levels.WARN)
    return
  end
  running = true
  notify(label .. "...")
  vim.cmd("silent! wall")  -- build what's on screen, not what was last saved
  vim.system(cmd, { cwd = root, text = true }, function(result)
    vim.schedule(function()
      running = false
      local output = (result.stdout or "") .. (result.stderr or "")
      local lines = vim.split(output, "\r?\n", { trimempty = true })
      local items = vim.fn.getqflist({ lines = lines, efm = gcc_efm }).items
      items = vim.tbl_filter(function(item) return item.valid == 1 end, items)
      vim.fn.setqflist({}, " ", { title = label, items = items })

      if result.code == 0 then
        notify(label .. " done" .. (#items > 0 and (" (" .. #items .. " warnings, :copen)") or ""))
        if on_success then on_success() end
      else
        notify(label .. " failed", vim.log.levels.ERROR)
        if #items > 0 then
          vim.cmd("copen")
        else
          -- Nothing to jump to (e.g. a CMake or linker error): show the raw output instead.
          vim.fn.setqflist({}, " ", { title = label, lines = lines, efm = "%m" })
          vim.cmd("copen")
        end
      end
    end)
  end)
end

-- Long-running or interactive commands (flash progress, GDB server) get a terminal split.
local function run_in_terminal(cmd)
  vim.cmd("botright split | resize 15")
  vim.fn.jobstart(cmd, { cwd = root, term = true })
  vim.cmd("startinsert")
end

local function map(lhs, fn, desc)
  vim.keymap.set("n", lhs, fn, { desc = desc })
end

map("<leader>mc", function()
  run_to_quickfix("CMake configure (" .. preset .. ")", { "cmake", "--preset", preset })
end, "[M]ake: [c]onfigure CMake preset")

map("<leader>mb", function()
  run_to_quickfix("Build (" .. preset .. ")", { "cmake", "--build", "--preset", preset })
end, "[M]ake: [b]uild firmware")

map("<leader>mf", function()
  run_in_terminal({ "cmake", "--build", "--preset", preset, "--target", "flash" })
end, "[M]ake: build and [f]lash over ST-LINK")

map("<leader>mg", function()
  run_in_terminal({ "cmake", "--build", "--preset", preset, "--target", "gdbserver" })
end, "[M]ake: start ST-LINK [g]db server")

-- PC tests (Docs/Testing.md). Builds with the host preset, configuring it the first time.
-- Failed checks land in the quickfix list like compiler errors.
map("<leader>mt", function()
  local function check()
    run_to_quickfix("Tests", { "cmake", "--build", "--preset", "host", "--target", "check" })
  end
  if vim.uv.fs_stat(root .. "/build/host/build.ninja") then
    check()
  else
    run_to_quickfix("CMake configure (host)", { "cmake", "--preset", "host" }, check)
  end
end, "[M]ake: run PC [t]ests")

map("<leader>mp", function()
  preset = preset == "debug" and "release" or "debug"
  notify("Preset: " .. preset .. " (configure with <leader>mc if not done yet)")
end, "[M]ake: toggle [p]reset debug/release")
