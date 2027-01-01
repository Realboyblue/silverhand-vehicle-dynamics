-- SPDX-License-Identifier: MIT
-- The private stager prepends garage.lua, including the allowed record list.
local profiles={Hoon=0,Hella=1,Shion=2,Caliburn=3,Mackinaw=4}
local function tag(n) return Vector4.new(0,0,0,n) end
local zero,diag,inputs,extras,configure,release
local elapsed,prev,owned,overlay,audit,enabled,lastReady=0,nil,nil,false,false,false,nil
local rawTurn,rawBrake=0,0
local rotation
local requested,checkAt,initial='hybrid',0,'hybrid'
local patches={0,0,0,0}
local tires,index,command={},{},{}
local activeRig=false
local agility={classic=0,hybrid=0,street=1,sport=2}
local layer,defs
local function query(scene,a,b,group)
    local ok,r=scene:SyncRaycastByCollisionGroup(a,b,group,false,false)
    if ok and r.normal.z>.67 then return r.position.z end
end
local function patch(car,p,f)
    local right=car:GetWorldRight()
    local scene=Game.GetSpatialQueriesSystem()
    for i=1,4 do
        local u=i<=2 and owned.front or owned.rear
        local v=i%2==1 and -owned.half or owned.half
        local x,y,z=p.x+u*f.x+v*right.x,p.y+u*f.y+v*right.y,p.z+u*f.z+v*right.z
        local a,b=Vector4.new(x,y,z+.55,1),Vector4.new(x,y,z-1.37,1)
        local height=query(scene,a,b,layer[1]) or query(scene,a,b,layer[2]) or query(scene,a,b,layer[3])
        patches[i]=height and height-z or 9
    end
    car:SilverhandDynamics(command[10],Vector4.new(patches[1],patches[2],patches[3],patches[4]))
end
-- The driver can read this snapshot but cannot supply a force, a pose or an input.
-- Only the original plugin's ordinary keyboard/XInput sampler supplies controls.
local api={streetContract='street-xinput-1'}
local snapshot,lastTick,losses=nil,0,0
local lastDrive,lastMask,driveTime,maskTime
local resetProof,previousStamp
local function expire()
    previousStamp=nil
    resetProof=nil
    if snapshot then losses=losses+1 end
    snapshot=nil
    lastDrive,lastMask,driveTime,maskTime=nil,nil,nil,nil
end
function api.getStreetFrame(id)
    local s=snapshot
    if not s or s.vehicle~=id or not enabled or overlay then return end
    local age=os.clock()-s.stamp
    if age<0 or age>=.15 then return end
    local copy={}
    for k,v in pairs(s) do copy[k]=v end
    return copy
end
local incompatible={'SilverhandHandling','RoadPilot','CityAxlesPOC','Corsapunk'}
-- Only a frame interruption can create this signal. It conveys no lease.
function api.getStreetReset(id)
    local r=resetProof
    if not r or not enabled or overlay or r.id~=id or
       os.clock()>=r.stamp+.50 or losses~=r.generation then return end
    local copy={}
    for k,v in pairs(r) do copy[k]=v end
    return copy
end
local function conflict()
    for _,name in ipairs(incompatible) do
        if GetMod(name) then return name end
    end
    local pilot=GetMod('SilverhandAutopilot')
    if pilot and (type(pilot)~='table' or pilot.inputContract~=api.streetContract) then
        return 'SilverhandAutopilot'
    end
end
registerForEvent('onInit',function()
    zero,diag,inputs,extras,configure,release=tag(0),tag(-1),tag(-2),tag(-3),tag(-4),tag(-5)
    rotation=tag(-6)
    for k=7,13 do command[k]=tag(-k) end
    for k=1,4 do index[k]=Vector4.new(k-1,0,0,0) end
    layer={CName.new('Static'),CName.new('Terrain'),CName.new('Dynamic')}
    audit=readOne('audit')~=nil
    local other=conflict()
    if other then report('status','Conflict '..other);return end
    if audit then
        Observe('AutoDriveController','OnAction',function(_, action)
            local name=Game.NameToString(action:GetName(action))
            if name=='TurnX' then rawTurn=action:GetValue(action) end
            if name=='Decelerate' then rawBrake=action:GetValue(action) end
        end)
    end
    local profile=readOne('profile')
    if agility[profile] then initial=profile;requested=initial end
    if readOne('rig') then requested='rig';initial='rig' end
    enabled=true
    report('status','Silverhand Vehicle Dynamics 0.5.0')
end)
local function reset(car)
    expire()
    local old,wasReady=owned,lastReady
    prev,owned,lastReady,activeRig=nil,nil,nil,false
    if old then
        -- Resolve the prior entity on exit, never hold its native pointer.
        -- During world teardown the native lease also expires on its own.
        pcall(function()
            local vehicle=car
            if not vehicle or tostring(vehicle:GetEntityID().hash)~=old.id then
                vehicle=Game.FindEntityByID(old.entity)
            end
            if vehicle and tostring(vehicle:GetEntityID().hash)==old.id then
                vehicle:SilverhandDynamics(release,zero)
            end
        end)
    end
    if wasReady then report('status','inactive') end
end
registerForEvent('onOverlayOpen',function() overlay=true;reset() end)
registerForEvent('onOverlayClose',function() overlay=false end)
local function identify(car)
    local rid=car:GetRecordID()
    for name,record in pairs(records) do
        if rid==TweakDBID.new(record) then return name end
    end
end
local function setup(car,name,m,id)
    local slots=car:FindComponentByName('vehicle_slots')
    local function wheel(n)
        local found,w=slots:GetSlotTransform(n)
        if found then return WorldPosition.ToVector4(w.Position) end
    end
    local function dist(a,b)
        return math.sqrt((a.x-b.x)^2+(a.y-b.y)^2+(a.z-b.z)^2)
    end
    if not slots then return end
    local l,r,b=wheel('wheel_front_left'),wheel('wheel_front_right'),wheel('wheel_back_left')
    if not l or not r or not b then return end
    local wheelbase,track=dist(l,b),dist(l,r)
    -- Preserve the approved Hoon's effective moment arm irrespective of slot positions.
    local wb=name=='Hoon' and 2.7 or wheelbase
    local a=car:SilverhandDynamics(configure,Vector4.new(profiles[name],m,wb,track))
    if a.x<=0 then return end
    activeRig=name=='Hoon' and requested=='rig'
    local mode=activeRig and 5 or 4
    local preset=car:SilverhandDynamics(command[7],Vector4.new(mode,agility[requested] or 0,0,0))
    if preset.w~=1 or preset.x~=mode then error('Incompatible Silverhand adapter') end
    report('geometry',table.concat({name,m,wheelbase,track,a.x,a.y,a.z,a.w},','))
    owned={id=id,entity=car:GetEntityID(),record=car:GetRecordID(),mass=m,front=a.x,rear=a.y,name=name,half=track*.5}
end
local function step(dt)
    elapsed=elapsed+dt
    if overlay or not (dt>0 and dt<=.15) then
        local s=snapshot
        local proof
        if not overlay and enabled and s and owned and prev and
           s.vehicle==owned.id and s.vehicle==prev.id and lastReady==owned.id and
           requested=='street' and not activeRig and dt>.15 and dt<.35 then
            proof={previousStamp=previousStamp,id=s.vehicle,stamp=s.stamp,tick=s.tick,generation=losses+1,
                   dt=dt,health=prev.hp,at=os.clock()}
        end
        reset()
        resetProof=proof
        return
    end
    local frameTime=dt
    dt=math.min(dt,.075)
    local sys=Game.GetSystemRequestsHandler()
    if sys:IsPreGame() or sys:IsGamePaused() then return reset() end
    local player=Game.GetPlayer()
    if not player then return reset() end
    local car=GetMountedVehicle(player)
    if PlayerPuppet.GetSceneTier(player)==1 then garage(dt,player,car) end
    if not car or not car:IsPlayerDriver() then return reset(car) end
    local id=tostring(car:GetEntityID().hash)
    if owned and (owned.id~=id or owned.record~=car:GetRecordID()) then reset(car) end
    if not owned and not profiles[identify(car)] then return reset(car) end
    if car:IsAutoDriveModeEnabled() or car:IsInAir()
        or car:IsInQuestOrScenePhysicsState() or player:IsInCombat() or player:PSIsInDriverCombat()
        or car:IsVehicleForceBrakesQuickhackActive() or car:IsVehicleAccelerateQuickhackActive() then return reset(car) end
    defs=defs or (GetAllBlackboardDefs or Game.GetAllBlackboardDefs)()
    local bb=Game.GetBlackboardSystem()
    if bb:Get(defs.UI_System):GetBool(defs.UI_System.IsInMenu)
        or bb:Get(defs.PhotoMode):GetBool(defs.PhotoMode.IsActive) then return reset(car) end
    local p,f,v=car:GetWorldPosition(),car:GetWorldForward(),car:GetLinearVelocity()
    local hp=Game.GetStatPoolsSystem():GetStatPoolValue(car:GetEntityID(),gamedataStatPoolType.Health,true)
    local m,q=owned and owned.mass or car:GetTotalMass(),car:GetWorldOrientation()
    if not hp or not (hp>=20) or q.i*q.i+q.j*q.j>.055 or math.abs(f.z)>.25 then return reset(car) end
    local old=prev
    prev={id=id,x=f.x,y=f.y,hp=hp,px=p.x,py=p.y}
    if audit and elapsed>=checkAt and v.x*v.x+v.y*v.y<.05 then
        checkAt=elapsed+.25
        local cmd=readOne('model') or initial
        if cmd~=requested and (cmd=='rig' or agility[cmd] or cmd=='neutral' or cmd=='stock') then
            reset(car)
            requested=cmd
            lastReady=nil
            report('mode',cmd)
            return
        end
    end
    if requested=='stock' then return end
    if resetProof and (resetProof.id~=id or hp<resetProof.health-.01 or
        os.clock()>=resetProof.stamp+.50) then resetProof=nil end
    if not old or old.id~=id then
        -- The first post-reset update only seeds the pose. Keep the
        -- proof across this known initialization, never another expiry.
        local seed=not old and resetProof or nil
        expire()
        resetProof=seed
        return
    end
    if hp<old.hp-.01 then return reset(car) end
    -- The radial menu can stop body updates while CET still receives dt,
    -- velocity and input. Do not accumulate impulses against a frozen frame.
    local speed2=v.x*v.x+v.y*v.y
    local travel2=(p.x-old.px)^2+(p.y-old.py)^2
    if speed2>.25 and travel2<.0025*speed2*dt*dt then
        expire()
        if owned then car:SilverhandDynamics(release,zero);owned=nil end
        if audit and not old.frozen then report('guard','held '..elapsed) end
        prev.frozen=true
        return
    end
    if audit and old.frozen then report('guard','resumed '..elapsed) end
    -- A writer can appear after initialisation or standalone ownership.
    local other=conflict()
    if other then enabled=false;reset(car);report('status','Conflict '..other);return end
    if not owned or owned.id~=id then
        local name=identify(car)
        if not profiles[name] then return reset(car) end
        setup(car,name,m,id)
        if not owned or owned.id~=id then return end
    end
    local u=f.x*v.x+f.y*v.y+f.z*v.z
    local side=f.x*v.y-f.y*v.x
    local observed=(old.x*f.y-old.y*f.x)/frameTime
    local angular=car:SilverhandDynamics(rotation,zero)
    local yaw=angular.w>0 and angular.x or observed
    local buttons=car:SilverhandDynamics(zero,zero)
    if buttons.w<0 then return reset(car) end
    if activeRig then patch(car,p,f) end
    if requested=='neutral' then buttons.x=0 end
    local a=car:SilverhandDynamics(Vector4.new(u,side,yaw,dt),buttons)
    local rig=activeRig and car:SilverhandDynamics(command[11],zero)
    local real=rig and rig.w==1
    if real then
        for i=1,4 do tires[i]=car:SilverhandDynamics(command[12],index[i]) end
        a=Vector4.new(tires[1].x+tires[2].x,tires[1].y+tires[2].y,tires[3].x+tires[4].x,tires[3].y+tires[4].y)
    end
    if lastReady~=id or audit then
        local d=car:SilverhandDynamics(diag,zero)
        if lastReady~=id and d.x>0 and d.y>0 then
            report('status','active '..owned.name)
            lastReady=id
        end
        if audit then
            local b=car:SilverhandDynamics(inputs,zero)
            local e=car:SilverhandDynamics(extras,zero)
            local info=car:SilverhandDynamics(command[8],zero)
            local cpu=car:SilverhandDynamics(command[9],zero)
            report('timing',table.concat({elapsed,frameTime,activeRig and 'rig' or requested,info.x,info.y,info.z,info.w,cpu.x,cpu.y,cpu.z,cpu.w},','))
            if rig then
                local line={elapsed,rig.x,rig.y,rig.z,rig.w}
                for i=1,4 do
                    local t=real and tires[i] or zero
                    local omega=car:SilverhandDynamics(command[13],index[i])
                    for _,value in ipairs({patches[i],t.x,t.y,t.z,t.w,omega.x}) do line[#line+1]=value end
                end
                report('wheels',table.concat(line,','))
            end
            report('yaw',table.concat({elapsed,dt,yaw,observed,angular.w},','))
            report('samples',table.concat({elapsed,dt,owned.name,u,side,yaw,buttons.x,buttons.y,buttons.z,buttons.w,
                b.x,b.y,b.z,b.w,d.z,d.w,e.x,e.y,rawTurn,rawBrake,car.acceleration,car.deceleration,
                a.x,a.y,a.z,a.w,hp,p.x,p.y,p.z,f.x,f.y,v.z,d.x,d.y},','))
        end
    end
    local function event(arm,x,y,left)
        left=left or 0
        local e=PhysicalImpulseEvent.new()
        e.radius=.5
        e.worldPosition=Vector3.new(p.x+arm*f.x-left*f.y,p.y+arm*f.y+left*f.x,p.z+.42+arm*f.z)
        e.worldImpulse=Vector3.new((x*f.x-y*f.y)*m*dt,(x*f.y+y*f.x)*m*dt,0)
        return e
    end
    if real then
        for i=1,4 do
            local t=tires[i]
            if t.x*t.x+t.y*t.y>.000001 then
                car:QueueEvent(event(i<=2 and owned.front or owned.rear,t.x,t.y,i%2==1 and owned.half or -owned.half))
            end
        end
    elseif a.x*a.x+a.y*a.y+a.z*a.z+a.w*a.w>.0001 then
        car:QueueEvent(event(owned.front,a.x,a.y))
        car:QueueEvent(event(owned.rear,a.z,a.w))
    end
    if requested~='street' or activeRig or lastReady~=id then
        expire()
        return
    end
    local info=car:SilverhandDynamics(command[8],zero)
    local now=os.clock()
    if lastDrive and info.x>lastDrive then driveTime=now end
    if lastMask and info.y>lastMask then maskTime=now end
    lastDrive,lastMask=info.x,info.y
    if resetProof and (info.z~=1 or info.x<1 or info.y<1) then resetProof=nil end
    if not driveTime or not maskTime then return end
    if info.z~=1 or info.x<1 or info.y<1 or now-driveTime>=.15 or now-maskTime>=.15 then
        expire()
        return
    end
    local effective=car:SilverhandDynamics(inputs,zero)
    local motor=car:SilverhandDynamics(extras,zero)
    previousStamp=snapshot and snapshot.vehicle==id and snapshot.losses==losses
        and snapshot.tick==lastTick and now>snapshot.stamp and now-snapshot.stamp<.085
        and info.x>snapshot.drive and info.y>snapshot.mask and snapshot.stamp or nil
    lastTick=lastTick+1
    snapshot={vehicle=id,profile='street',implementation='jolt-hybrid',stamp=now,
        tick=lastTick,losses=losses,drive=info.x,mask=info.y,leased=true,
        turn=buttons.x,gas=buttons.y,brake=buttons.z,hand=buttons.w,
        rack=effective.x,throttle=effective.y,service=effective.z,torque=effective.w,
        rpm=motor.x,slip=motor.y,u=u,v=side,yaw=yaw,health=hp,
        fx=a.x,fy=a.y,rx=a.z,ry=a.w}
end
registerForEvent('onUpdate',function(dt)
    if enabled then
        local ok,err=pcall(step,dt)
        if not ok then enabled=false;reset();report('status',tostring(err)) end
    end
end)
registerForEvent('onShutdown',function() enabled=false;reset() end)
return api
