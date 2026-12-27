dofile(CMD_DIR.."rend_lib.lua")
while reaper.CountTracks(0)>0 do reaper.DeleteTrack(reaper.GetTrack(0,0)) end
reaper.GetSetProjectInfo(0,"PROJECT_SRATE",48000,true) reaper.GetSetProjectInfo(0,"PROJECT_SRATE_USE",1,true)
reaper.SetCurrentBPM(0,120,false)
reaper.InsertTrackAtIndex(0,false) reaper.InsertTrackAtIndex(1,false)
local a,b=reaper.GetTrack(0,0),reaper.GetTrack(0,1)
local it=reaper.AddMediaItemToTrack(a) local tk=reaper.AddTakeToMediaItem(it)
reaper.SetMediaItemTake_Source(tk,reaper.PCM_Source_CreateFromFile(CMD_DIR.."out/user_clip.wav")) reaper.SetMediaItemInfo_Value(it,"D_LENGTH",14)
local f1=reaper.TrackFX_AddByName(a,"VST3:Officina Audio to MIDI",false,-1) local f2=reaper.TrackFX_AddByName(b,"VST3i:Officina Synth",false,-1)
if f2<0 then f2=reaper.TrackFX_AddByName(b,"Officina Synth",false,-1) end
local log=io.open(CMD_DIR.."a2s.txt","w") log:write("fx ",f1," ",f2,"\n")
local s=reaper.CreateTrackSend(a,b) reaper.SetTrackSendInfo_Value(a,0,s,"I_SRCCHAN",-1) reaper.SetTrackSendInfo_Value(a,0,s,"I_MIDIFLAGS",0)
local function names(t,max) for i=0,math.min(max,reaper.TrackFX_GetNumParams(t,0))-1 do local _,n=reaper.TrackFX_GetParamName(t,0,i,"") local _,v=reaper.TrackFX_GetFormattedParamValue(t,0,i,"") log:write(i," ",n," = ",v,"\n") end end
names(a,60) names(b,12) 
local ok,p=reaper.TrackFX_GetNamedConfigParm(a,0,"pdc") log:write("pdc ",tostring(p),"\n") log:close()
reaper.SetMediaTrackInfo_Value(a,"B_MAINSEND",0)
local lg=io.open(CMD_DIR.."a2f.txt","w")
local function set(n,v) for i=0,reaper.TrackFX_GetNumParams(a,0)-1 do local _,q=reaper.TrackFX_GetParamName(a,0,i,"") if q==n then reaper.TrackFX_SetParamNormalized(a,0,i,v) local _,t=reaper.TrackFX_GetFormattedParamValue(a,0,i,"") lg:write(q,"=",t," ") return end end lg:write("MISSING ",n," ") end
for _,f in ipairs{"user_clip","plucks"} do reaper.SetMediaItemTake_Source(tk,reaper.PCM_Source_CreateFromFile(CMD_DIR.."out/"..f..".wav"))
 for r=0,1 do set("Response",r) render("a2f_"..f..r) local _,p=reaper.TrackFX_GetNamedConfigParm(a,0,"pdc") lg:write(f," pdc ",tostring(p),"\n") end end
set("Mode",0) for r=0,1 do set("Response",r) render("a2f_mono"..r) end lg:close()
