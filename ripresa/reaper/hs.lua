dofile(CMD_DIR.."rend_lib.lua")
while reaper.CountTracks(0)>0 do reaper.DeleteTrack(reaper.GetTrack(0,0)) end
reaper.InsertTrackAtIndex(0,false) local a=reaper.GetTrack(0,0)
local it=reaper.AddMediaItemToTrack(a) local tk=reaper.AddTakeToMediaItem(it)
reaper.SetMediaItemTake_Source(tk,reaper.PCM_Source_CreateFromFile(CMD_DIR.."out/plucks.wav")) reaper.SetMediaItemInfo_Value(it,"D_LENGTH",14)
reaper.TrackFX_AddByName(a,"VST3:Officina Pitch Shifter",false,-1) local o=io.open(CMD_DIR.."hs.txt","w")
for i=0,reaper.TrackFX_GetNumParams(a,0)-1 do local _,n=reaper.TrackFX_GetParamName(a,0,i,"") local _,t=reaper.TrackFX_GetFormattedParamValue(a,0,i,"")
 if n=="Semitones" then reaper.TrackFX_SetParamNormalized(a,0,i,(4+24)/48) _,t=reaper.TrackFX_GetFormattedParamValue(a,0,i,"") end o:write(i," ",n,"=",t,"\n") end o:close() render("ps_scale")
