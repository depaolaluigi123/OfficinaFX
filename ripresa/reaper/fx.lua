dofile(CMD_DIR.."rend_lib.lua")
while reaper.CountTracks(0)>0 do reaper.DeleteTrack(reaper.GetTrack(0,0)) end
reaper.GetSetProjectInfo(0,"PROJECT_SRATE",48000,true) reaper.GetSetProjectInfo(0,"PROJECT_SRATE_USE",1,true) reaper.SetCurrentBPM(0,120,false)
reaper.InsertTrackAtIndex(0,false) local a=reaper.GetTrack(0,0)
local it=reaper.AddMediaItemToTrack(a) local tk=reaper.AddTakeToMediaItem(it)
reaper.SetMediaItemTake_Source(tk,reaper.PCM_Source_CreateFromFile(CMD_DIR.."out/user_clip.wav")) reaper.SetMediaItemInfo_Value(it,"D_LENGTH",14)
local o=io.open(CMD_DIR.."fx.txt","w") render("fx_dry")
local function set(f,n,v) for i=0,reaper.TrackFX_GetNumParams(a,f)-1 do local _,q=reaper.TrackFX_GetParamName(a,f,i,"") if q:lower()==n:lower() then reaper.TrackFX_SetParamNormalized(a,f,i,v) local _,t=reaper.TrackFX_GetFormattedParamValue(a,f,i,"") o:write("  ",q,"=",t,"\n") return end end o:write("  MISSING ",n,"\n") end
for _,e in ipairs{{"Rotary Speaker"},{"Octaver"},{"Shimmer"},{"Vibe"},{"Swell"},{"Slicer"},{"Feedback"},{"Pitch Shifter"},{"Delay",{Reverse=1}},{"Phaser"}} do
 local t0=reaper.time_precise() local f=reaper.TrackFX_AddByName(a,"VST3:Officina "..e[1],false,-1) local _,p=reaper.TrackFX_GetNamedConfigParm(a,f,"pdc") local _,nm=reaper.TrackFX_GetFXName(a,f,"")
 o:write(e[1]," | ",nm," | pdc ",tostring(p)," params ",reaper.TrackFX_GetNumParams(a,f),"\n") for n,v in pairs(e[2] or {}) do set(f,n,v) end
 render("fx_"..e[1]:gsub(" ","")) o:write("  ",string.format("%.1f s",reaper.time_precise()-t0),"\n") reaper.TrackFX_Delete(a,f) end
o:close()
