# SPDX-License-Identifier: MIT
"""Disarmed CET callback tests against the actual packaged Street script."""
import ctypes as c
from ctypes.util import find_library
import sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from package import script

MOCK="""
local pilot,handling,auto,damage,counter,step=nil,nil,false,100,0,true
local releases,mounted,driver,mode,focus,profile=0,true,true,0,true,'street'
local writer
local records={'Vehicle.v_sport2_quadra_type66_nomad_tribute','Vehicle.v_standard2_archer_hella_player',
 'Vehicle.v_sport2_mizutani_shion_player','Vehicle.v_sport1_rayfield_caliburn_player',
 'Vehicle.v_standard3_thorton_mackinaw_player'}
local record=records[1]
local car,api,callbacks={},nil,{}
local function no()return false end
local function yes()return true end
local function vec(x,y,z,w)return {x=x,y=y,z=z,w=w}end
local now,events=0,0
os.clock=function()return now end
io.open=function(name,mode)
    if mode=='a' then return {close=no,write=function(_,msg)
        if name=='status' and msg:find('error') then error(msg)end end}end
    if name=='profile' then return {close=no,read=function()return profile end} end
end
registerForEvent=function(n,f)callbacks[n]=f end
GetMod=function(n)if writer==n then return {} elseif n=='SilverhandAutopilot'then return pilot elseif n=='SilverhandHandling'then return handling end end
Vector4={new=vec};Vector3=Vector4
WorldPosition={ToVector4=function(p)return p end}
TweakDBID={new=function(x)return x end};CName=TweakDBID
PhysicalImpulseEvent={new=function()return {}end}
local pl={IsInCombat=no,PSIsInDriverCombat=no}
Game={FindEntityByID=function(id)if id.hash==93 then return car end end,GetSystemRequestsHandler=function()return {IsPreGame=no,IsGamePaused=no}end,
 GetPlayer=function()return pl end,
 GetBlackboardSystem=function()return {Get=function()return {GetBool=no}end}end,
 GetStatPoolsSystem=function()return {GetStatPoolValue=function()return damage end}end}
gamedataStatPoolType={}
GetAllBlackboardDefs=function()return {UI_System={},PhotoMode={}}end
GetMountedVehicle=function()if mounted then return car end end
car.IsPlayerDriver=function()return driver end
car.IsAutoDriveModeEnabled=function()return auto end
car.IsInAir=no;car.IsInQuestOrScenePhysicsState=no
car.IsVehicleForceBrakesQuickhackActive=no;car.IsVehicleAccelerateQuickhackActive=no
car.GetEntityID=function()return {hash=93}end
car.GetRecordID=function()return record end
car.GetWorldPosition=function()return vec(0,0,24)end
car.GetWorldForward=function()return vec(0,1,0)end
car.GetLinearVelocity=function()return vec(0,0,0)end
car.GetTotalMass=function()return 1800 end
car.GetWorldOrientation=function()return {i=0,j=0}end
car.FindComponentByName=function()return {GetSlotTransform=function(_,n)
  return true,{Position=vec(n:find('left') and 0 or 2,n:find('back') and 0 or 3,0)}
end} end
car.QueueEvent=function()events=events+1 end
car.SilverhandDynamics=function(_,m,b)
    if m.w==-5 then releases=releases+1;return vec(0,0,0,0) end
    if m.w==-4 then mode=b.x;assert(b.z==(mode==0 and 2.7 or 3));return vec(1.35,-1.35,0,0)end
    if m.w==-7 then assert(b.x==4 and b.y==({classic=0,street=1,sport=2})[profile]);return vec(4,0,0,1)end
    if m.w==-1 or m.w==-8 then return vec(counter,counter,1,0)end
    if m.w==0 then return vec(-.23,.73,0,focus and 0 or -1) end
    if m.w>0 then
       assert(b.x==-.23 and b.y==.73)
       if step then counter=counter+1 end
       return vec(1,2,3,4)
    end
    return vec(0,0,0,0)
end
local function tick(n)
    for i=1,n do now=now+.03;callbacks.onUpdate(.03)end
    return api.getStreetFrame('93')
end
local function boot()
"""
CHECK="""
end
pilot={}
api=boot();callbacks.onInit()
assert(not tick(8) and events==0,'legacy pilot allowed')
pilot={inputContract='street-xinput-1'}
api=boot();callbacks.onInit()
assert(not tick(2),'counters did not advance')
local row=tick(1)
assert(row and row.leased and row.turn==-.23 and row.rx==3 and events==4,'missing sample')
row.turn=100
assert(api.getStreetFrame('93').turn==-.23 and not api.getStreetFrame('94'))
step=false
assert(not tick(7),'frozen counter')
step=true;assert(tick(3).losses==1)
auto=true;assert(not tick(1),'native AutoDrive overlap')
auto=false;assert(tick(3).losses==2)
damage=95;assert(not tick(1))
assert(tick(3).losses==3)
callbacks.onOverlayOpen();assert(not tick(1))
callbacks.onOverlayClose();assert(tick(3).losses==4)
handling={};assert(not tick(1),'other writer')
local before=events
assert(not tick(4) and events==before)
pilot=nil;handling=nil;api=boot();callbacks.onInit()
assert(tick(5) and events>before,'standalone observer unavailable')
local function lost(reason,n)
    local start=events
    local old=releases
    assert(not tick(n or 1) and start==events and releases==old+1,reason)
end
driver=false;lost('passenger')
driver=true;assert(tick(3))
mounted=false;lost('exit')
mounted=true;assert(tick(3))
focus=false;lost('focus')
focus=true;assert(tick(3))
damage=19;lost('damaged',4)
damage=100;assert(tick(3))
for i,r in ipairs(records) do
    record=r
    local row=tick(3)
    assert(row and mode==i-1,'vehicle profile '..i)
end
record='Vehicle.v_sportbike1_yaiba_kusanagi_player';lost('unsupported bike',5)
record='Vehicle.v_sport2_quadra_type66_nomad';before=events
assert(not tick(5) and before==events,'unapproved variant')
record=records[1];assert(tick(3))
local prior=assert(tick(2))
now=now+.156
callbacks.onUpdate(.156)
local proof=assert(api.getStreetReset('93'),'missing frame interruption')
assert(proof.stamp==prior.stamp and proof.tick==prior.tick and proof.generation==prior.losses+1)
assert(proof.previousStamp and proof.previousStamp<proof.stamp)
assert(not api.getStreetFrame('93') and not api.getStreetReset('94'))
proof.id='94'
assert(api.getStreetReset('93').id=='93','reset history leaked')
assert(not tick(2) and api.getStreetReset('93'),'motion while reseeding')
local fresh=assert(tick(1))
assert(fresh.losses==prior.losses+1 and fresh.tick==prior.tick+1)
callbacks.onOverlayOpen()
assert(not api.getStreetReset('93'),'overlay must invalidate')
callbacks.onOverlayClose()
for _,dt in ipairs({0,-1,.35,.5}) do
    assert(tick(4))
    callbacks.onUpdate(dt)
    assert(not api.getStreetReset('93'),'invalid gap')
end
assert(tick(4))
callbacks.onUpdate(.22)
damage=damage-1
tick(1)
assert(not api.getStreetReset('93'),'damage after pause')
assert(tick(4))
callbacks.onUpdate(.22)
now=now+.501
assert(not api.getStreetReset('93'),'expired reset')
assert(tick(4))
callbacks.onUpdate(.151)
assert(not api.getStreetFrame('93'),'long update')
assert(tick(3))
local old=releases
callbacks.onShutdown()
assert(not api.getStreetFrame('93') and releases==old+1,'shutdown')
for _,name in ipairs({'SilverhandHandling','RoadPilot','CityAxlesPOC','Corsapunk','SilverhandAutopilot'}) do
    writer=nil;api=boot();callbacks.onInit();assert(tick(3))
    writer=name;lost('late writer '..name,4)
    before=events;api=boot();callbacks.onInit()
    assert(not tick(4) and events==before,'startup writer '..name)
end
writer=nil
for _,pick in ipairs({'classic','sport'}) do
    profile=pick;api=boot();callbacks.onInit()
    before=events;assert(not tick(5) and events>before,'incorrect Street claim')
    callbacks.onShutdown()
end
"""
if __name__=='__main__':
    lua=c.CDLL(find_library('lua5.4'))
    lua.luaL_newstate.restype=c.c_void_p
    lua.lua_tolstring.restype=c.c_char_p
    vm=c.c_void_p(lua.luaL_newstate())
    try:
        lua.luaL_openlibs(vm)
        if lua.luaL_loadstring(vm,MOCK.encode()+script()+CHECK.encode()) or lua.lua_pcallk(vm,0,0,0,0,None):
            raise RuntimeError(lua.lua_tolstring(vm,-1,None).decode())
        print('Street packaged Lua callback checks passed (mocked engine).')
    finally:lua.lua_close(vm)
