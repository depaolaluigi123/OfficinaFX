-- 14 pedals (two Rotary) in 16 places; the floating window is opened; its size must survive the track state
while reaper.CountTracks(0)>0 do reaper.DeleteTrack(reaper.GetTrack(0,0)) end
reaper.InsertTrackAtIndex(0,false) local a=reaper.GetTrack(0,0) local f=reaper.TrackFX_AddByName(a,"VST3:Officina Rig Chain",false,-1)
local ty={3,5,44,6,64,11,12,13,16,17,18,8,60,4}
for i,t in ipairs(ty) do for k=0,reaper.TrackFX_GetNumParams(a,f)-1 do local _,n=reaper.TrackFX_GetParamName(a,f,k,"") if n=="Pre "..i.." Type" then reaper.TrackFX_SetParamNormalized(a,f,k,t/64) break end end end
reaper.TrackFX_Show(a,f,3)
