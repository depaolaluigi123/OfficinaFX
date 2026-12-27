dofile(CMD_DIR.."rend_lib.lua")
while reaper.CountTracks(0)>0 do reaper.DeleteTrack(reaper.GetTrack(0,0)) end
reaper.InsertTrackAtIndex(0,false) local a=reaper.GetTrack(0,0)
local i2=reaper.AddMediaItemToTrack(a) local t2=reaper.AddTakeToMediaItem(i2)
reaper.SetMediaItemTake_Source(t2,reaper.PCM_Source_CreateFromFile(CMD_DIR.."out/plucks.wav")) reaper.SetMediaItemInfo_Value(i2,"D_LENGTH",4)
reaper.TrackFX_AddByName(a,"Officina Audio to MIDI",false,-1) reaper.TrackFX_AddByName(a,"JS:mclick",false,-1)
local o=io.open(CMD_DIR.."lat3.txt","w")
for _,m in ipairs{-1,0,1,2,3,4} do
 local _,c=reaper.GetTrackStateChunk(a,"",false)
 if m>=0 then c=c:gsub("\nPDC_OPTIONS %d+","") c=c:gsub("\nDOCKED %d+","%0\nPDC_OPTIONS "..m,1) reaper.SetTrackStateChunk(a,c,false) _,c=reaper.GetTrackStateChunk(a,"",false) end
 local _,p=reaper.TrackFX_GetNamedConfigParm(a,0,"pdc")
 o:write(m," ",tostring(c:match("PDC_OPTIONS[^\n]*"))," pdc ",tostring(p),"\n") render("lat3_"..m) end
o:close()
