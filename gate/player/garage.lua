-- SPDX-License-Identifier: MIT
-- Player record allowlist
local records={
  Hoon='Vehicle.v_sport2_quadra_type66_nomad_tribute',
  Hella='Vehicle.v_standard2_archer_hella_player',
  Shion='Vehicle.v_sport2_mizutani_shion_player',
  Caliburn='Vehicle.v_sport1_rayfield_caliburn_player',
  Mackinaw='Vehicle.v_standard3_thorton_mackinaw_player',
  Kusanagi='Vehicle.v_sportbike1_yaiba_kusanagi_player'
}
local function readOne(name)
    local file=io.open(name,'r')
    if not file then return end
    local line=file:read('*l')
    file:close()
    return line
end
local function report(path,line)
    local f=assert(io.open(path,'a'))
    f:write(line,'\n')
    f:close()
end
