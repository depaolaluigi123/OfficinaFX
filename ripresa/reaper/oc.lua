dofile(CMD_DIR.."rend_lib.lua") dofile(CMD_DIR.."par.lua")
while reaper.CountTracks(0)>0 do reaper.DeleteTrack(reaper.GetTrack(0,0)) end
reaper.InsertTrackAtIndex(0,false) local a=reaper.GetTrack(0,0)
local it=reaper.AddMediaItemToTrack(a) local tk=reaper.AddTakeToMediaItem(it)
local function src(f,l) reaper.SetMediaItemTake_Source(tk,reaper.PCM_Source_CreateFromFile(CMD_DIR.."out/"..f..".wav")) reaper.SetMediaItemInfo_Value(it,"D_LENGTH",l) end
reaper.TrackFX_AddByName(a,"VST3:Officina Rig Chain",false,-1) local m=P(a) local T=64 local o=io.open(CMD_DIR.."oc.txt","w")
local t for i=1,T do S(a,m,"Pre 1 Type",i/T) local _,s=reaper.TrackFX_GetFormattedParamValue(a,0,m["Pre 1 Type"],"") if s=="Octaver" then t=i break end end o:write("octaver ",tostring(t),"\n")
local function go(n,k) for i,v in pairs(k) do S(a,m,"Pre 1 Knob "..i,v) end render("oc_"..n) end
src("user_clip",7) go("down_mono",{1,0,0,0,0,0}) go("down_poly",{1,0,0,0,0,1}) go("up1",{0,0,0,1,0,1}) go("up2",{0,0,0,0,1,1}) go("both",{.5,0,.5,.5,0,1})
for r=2,2 do go("down_poly2",{1,0,0,0,0,1}) end
reaper.TrackFX_Delete(a,0) src("plucks",14) reaper.TrackFX_AddByName(a,"VST3:Officina Pitch Shifter",false,-1)
for i=0,20 do local _,n=reaper.TrackFX_GetParamName(a,0,i,"") if n=="Semitones" then reaper.TrackFX_SetParamNormalized(a,0,i,(4+24)/48) end end render("ps_scale") o:close()
