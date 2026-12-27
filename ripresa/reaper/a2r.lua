dofile(CMD_DIR.."rend_lib.lua")
while reaper.CountTracks(0)>0 do reaper.DeleteTrack(reaper.GetTrack(0,0)) end
reaper.InsertTrackAtIndex(0,false) local a=reaper.GetTrack(0,0)
local it=reaper.AddMediaItemToTrack(a) local tk=reaper.AddTakeToMediaItem(it)
reaper.SetMediaItemTake_Source(tk,reaper.PCM_Source_CreateFromFile(CMD_DIR.."out/plucks.wav")) reaper.SetMediaItemInfo_Value(it,"D_LENGTH",14)
for r=0,1 do reaper.TrackFX_AddByName(a,"Officina Audio to MIDI",false,-1) reaper.TrackFX_AddByName(a,"JS:mclick",false,-1)
 for i=0,28 do local _,q=reaper.TrackFX_GetParamName(a,0,i,"") if q=="Response" then reaper.TrackFX_SetParamNormalized(a,0,i,r) end end
 for k=1,3 do render("a2r"..r..k) end reaper.TrackFX_Delete(a,1) reaper.TrackFX_Delete(a,0) end
