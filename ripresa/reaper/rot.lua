-- Rig Chain: Rotary (speeds, Doppler) and Sustain Fuzz versions; the Rotary Speaker plugin; Phaser and Pitch Shifter defaults
dofile(CMD_DIR.."rend_lib.lua")
while reaper.CountTracks(0)>0 do reaper.DeleteTrack(reaper.GetTrack(0,0)) end
reaper.GetSetProjectInfo(0,"PROJECT_SRATE",48000,true) reaper.GetSetProjectInfo(0,"PROJECT_SRATE_USE",1,true)
reaper.InsertTrackAtIndex(0,false) local a=reaper.GetTrack(0,0)
local it=reaper.AddMediaItemToTrack(a) local tk=reaper.AddTakeToMediaItem(it)
reaper.SetMediaItemTake_Source(tk,reaper.PCM_Source_CreateFromFile(CMD_DIR.."out/user_clip.wav")) reaper.SetMediaItemInfo_Value(it,"D_LENGTH",7)
local o=io.open(CMD_DIR.."rot.txt","w") render("rot_dry")
local function par(f,n,v) for i=0,reaper.TrackFX_GetNumParams(a,f)-1 do local _,q=reaper.TrackFX_GetParamName(a,f,i,"") if q:lower()==n:lower() then if v then reaper.TrackFX_SetParamNormalized(a,f,i,v) end local _,t=reaper.TrackFX_GetFormattedParamValue(a,f,i,"") return t end end return "MISSING" end
local f=reaper.TrackFX_AddByName(a,"VST3:Officina Rig Chain",false,-1)
local function pedal(name,ty,k) o:write(name," | ",par(f,"Pre 1 Type",ty/64)) for i,v in pairs(k) do o:write(" k",i,"=",par(f,"Pre 1 Knob "..i,v)) end o:write("\n") render("rot_"..name) end
local base={.5,.602,.667,.389,.389,.5,.2,.5,.3,1}
for s=0,2 do base[1]=s/2 pedal("pedal"..s,44,base) end
base[1]=1 base[6]=0 pedal("nodoppler",44,base)
for s=0,3 do pedal("sustain"..s,60,{.6,.5,.5,s/3}) end
-- 16 places filled for the window trial, state kept through a chunk
for i=1,14 do par(f,"Pre "..i.." Type",(i==3 or i==5) and 44/64 or 60/64) par(f,"Pre "..i.." Knob 1",.5) end
o:write("rig params ",reaper.TrackFX_GetNumParams(a,f),"\n") reaper.TrackFX_Delete(a,f)
f=reaper.TrackFX_AddByName(a,"VST3:Officina Rotary Speaker",false,-1)
for s=0,2 do o:write("Rotary Speaker ",s,"=",par(f,"Speed",s/2),"\n") render("rot_plugin"..s) end reaper.TrackFX_Delete(a,f)
for _,e in ipairs{{"Phaser","Structure"},{"Pitch Shifter","Follow scale"}} do f=reaper.TrackFX_AddByName(a,"VST3:Officina "..e[1],false,-1) o:write(e[1]," ",e[2],"=",par(f,e[2]),"\n") reaper.TrackFX_Delete(a,f) end
o:close()
