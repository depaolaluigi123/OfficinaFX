-- after win.lua and a change of the window size: the track state is loaded into a new track, which must open at that size
local a=reaper.GetTrack(0,0) reaper.TrackFX_Show(a,0,2) local _,c=reaper.GetTrackStateChunk(a,"",false)
reaper.DeleteTrack(a) reaper.InsertTrackAtIndex(0,false) a=reaper.GetTrack(0,0) reaper.SetTrackStateChunk(a,c,false) reaper.TrackFX_Show(a,0,3)
